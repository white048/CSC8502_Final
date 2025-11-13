
// ============================================================================
// [STAGE-J] DAY/NIGHT TIME SYSTEM
// ============================================================================

void NclglRenderer::UpdateTimeOfDay(float dt) {
    if (autoTimeTransition) {
        timeOfDay += dt * dayNightSpeed;
        if (timeOfDay > 1.0f) {
            timeOfDay -= 1.0f; // loop 0..1
        }
    }

    // Update celestial body positions based on timeOfDay
    const float PI = 3.14159265359f;
    float sunAngle = timeOfDay * 2.0f * PI;

    // Diagonal orbit calculation
    // Combination of vertical (Y) and diagonal XZ direction
    Vector3 up = Vector3(0, 1, 0);
    Vector3 diag = Vector3(1, 0, 1);
    diag.Normalise();

    // Lambda for orbit position calculation
    auto OrbitPos = [&](float angle, float radius) -> Vector3 {
        Vector3 dir = up * cosf(angle) + diag * sinf(angle);
        dir.Normalise();
        return dir * radius;
    };

    // Sun and moon are on opposite sides of the orbit
    sunWorldPos = OrbitPos(sunAngle, sunBody.orbitRadius);
    moonWorldPos = OrbitPos(sunAngle + PI, moonBody.orbitRadius);
}

// ============================================================================
// [STAGE-J] CELESTIAL BODIES RENDERING (SUN & MOON)
// ============================================================================

void NclglRenderer::DrawCelestialBodies() {
    if (!celestialShader || !celestialShader->LoadSuccess()) return;
    if (!sunBody.mesh || !moonBody.mesh) return;

    glUseProgram(celestialShader->GetProgram());

    // Set view and projection matrices
    GLint locView = glGetUniformLocation(celestialShader->GetProgram(), "uView");
    GLint locProj = glGetUniformLocation(celestialShader->GetProgram(), "uProj");
    GLint locModel = glGetUniformLocation(celestialShader->GetProgram(), "uModel");
    GLint locBaseColor = glGetUniformLocation(celestialShader->GetProgram(), "uBaseColor");
    GLint locLightDir = glGetUniformLocation(celestialShader->GetProgram(), "uLightDir");
    GLint locViewPos = glGetUniformLocation(celestialShader->GetProgram(), "uViewPos");

    if (locView >= 0) glUniformMatrix4fv(locView, 1, GL_FALSE, viewMatrix.values);
    if (locProj >= 0) glUniformMatrix4fv(locProj, 1, GL_FALSE, projMatrix.values);

    Vector3 camPos = camera->GetPosition();
    if (locViewPos >= 0) glUniform3f(locViewPos, camPos.x, camPos.y, camPos.z);

    // Light direction (from sun to origin)
    Vector3 lightDir = sunWorldPos;
    lightDir.Normalise();
    lightDir = lightDir * -1.0f;
    if (locLightDir >= 0) glUniform3f(locLightDir, lightDir.x, lightDir.y, lightDir.z);

    // Draw SUN
    {
        Matrix4 model = Matrix4::Translation(sunWorldPos) *
                       Matrix4::Scale(Vector3(sunBody.scale, sunBody.scale, sunBody.scale));

        if (locModel >= 0) glUniformMatrix4fv(locModel, 1, GL_FALSE, model.values);
        if (locBaseColor >= 0) glUniform3f(locBaseColor, sunBody.color.x, sunBody.color.y, sunBody.color.z);

        sunBody.mesh->Draw();
    }

    // Draw MOON
    {
        Matrix4 model = Matrix4::Translation(moonWorldPos) *
                       Matrix4::Scale(Vector3(moonBody.scale, moonBody.scale, moonBody.scale));

        if (locModel >= 0) glUniformMatrix4fv(locModel, 1, GL_FALSE, model.values);
        if (locBaseColor >= 0) glUniform3f(locBaseColor, moonBody.color.x, moonBody.color.y, moonBody.color.z);

        moonBody.mesh->Draw();
    }

    glUseProgram(0);
}

// ============================================================================
// [STAGE-J] CUBEMAP FROM VERTICAL CROSS PNG
// ============================================================================

GLuint NclglRenderer::CreateCubeMapFromVerticalCross(const std::string& filename) {
    int width, height, channels;
    unsigned char* data = stbi_load(filename.c_str(), &width, &height, &channels, 4);
    if (!data) {
        std::cout << "[CUBEMAP] Failed to load cross image: " << filename << std::endl;
        return 0;
    }

    int faceSize = width / 4; // should be 512
    std::cout << "[CUBEMAP] Loaded cross image: " << filename
              << " (" << width << "x" << height << "), faceSize=" << faceSize << std::endl;

    // Extract face helper function
    auto ExtractFace = [&](int tileX, int tileY) -> std::vector<unsigned char> {
        std::vector<unsigned char> face(faceSize * faceSize * 4);
        for (int y = 0; y < faceSize; ++y) {
            int srcY = tileY * faceSize + y;
            for (int x = 0; x < faceSize; ++x) {
                int srcX = tileX * faceSize + x;

                int srcIndex = (srcY * width + srcX) * 4;
                int dstIndex = (y * faceSize + x) * 4;
                memcpy(&face[dstIndex], &data[srcIndex], 4);
            }
        }
        return face;
    };

    std::vector<unsigned char> px = ExtractFace(2, 1); // +X
    std::vector<unsigned char> nx = ExtractFace(0, 1); // -X
    std::vector<unsigned char> py = ExtractFace(1, 0); // +Y
    std::vector<unsigned char> ny = ExtractFace(1, 2); // -Y
    std::vector<unsigned char> pz = ExtractFace(1, 1); // +Z
    std::vector<unsigned char> nz = ExtractFace(3, 1); // -Z

    GLuint texID;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texID);

    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_RGBA8, faceSize, faceSize, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glTexImage2D(GL_TEXTURE_CUBE_MAP_NEGATIVE_X, 0, GL_RGBA8, faceSize, faceSize, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, nx.data());
    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_Y, 0, GL_RGBA8, faceSize, faceSize, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, py.data());
    glTexImage2D(GL_TEXTURE_CUBE_MAP_NEGATIVE_Y, 0, GL_RGBA8, faceSize, faceSize, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, ny.data());
    glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_Z, 0, GL_RGBA8, faceSize, faceSize, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, pz.data());
    glTexImage2D(GL_TEXTURE_CUBE_MAP_NEGATIVE_Z, 0, GL_RGBA8, faceSize, faceSize, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, nz.data());

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    stbi_image_free(data);

    std::cout << "[CUBEMAP] Created cubemap from cross: " << filename
              << ", id = " << texID << std::endl;

    return texID;
}
