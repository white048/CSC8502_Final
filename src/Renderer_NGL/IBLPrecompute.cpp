#include "IBLPrecompute.h"
#include "Shader.h"
#include "UnitCube.h"
#include <iostream>
#include <chrono>
#include <cmath>

IBLPrecompute::IBLPrecompute()
    : captureFBO(0)
    , captureRBO(0)
    , irradianceCube(0)
    , prefilterCube(0)
    , brdfLUT(0)
    , shIrradiance(nullptr)
    , shPrefilter(nullptr)
    , shBRDF(nullptr)
    , unitCube(nullptr)
    , initialized(false)
    , iblReady(false)
    , currentBoundFBO(0)
{
}

IBLPrecompute::~IBLPrecompute() {
    Shutdown();
}

void IBLPrecompute::Init() {
    if (initialized) {
        std::cout << "[IBL_INIT][WARN] Already initialized\n";
        return;
    }

    std::cout << "[IBL_INIT] Started\n";

    // Create unit cube for rendering
    unitCube = new UnitCube();

    // Setup capture FBO
    CreateCaptureFBO();

    // Setup capture view matrices
    SetupCaptureViews();

    // Load IBL shaders
    shIrradiance = new Shader("ibl_convolve_irradiance.vert", "ibl_convolve_irradiance.frag");
    if (!shIrradiance->LoadSuccess()) {
        std::cerr << "[IBL_INIT][ERROR] Failed to load irradiance shader\n";
        return;
    }

    shPrefilter = new Shader("ibl_prefilter_env.vert", "ibl_prefilter_env.frag");
    if (!shPrefilter->LoadSuccess()) {
        std::cerr << "[IBL_INIT][ERROR] Failed to load prefilter shader\n";
        return;
    }

    shBRDF = new Shader("ibl_brdf_lut.vert", "ibl_brdf_lut.frag");
    if (!shBRDF->LoadSuccess()) {
        std::cerr << "[IBL_INIT][ERROR] Failed to load BRDF LUT shader\n";
        return;
    }

    initialized = true;
    std::cout << "[IBL_INIT] Initialization complete\n";
}

void IBLPrecompute::Shutdown() {
    if (!initialized) return;

    delete unitCube;
    delete shIrradiance;
    delete shPrefilter;
    delete shBRDF;

    if (irradianceCube) glDeleteTextures(1, &irradianceCube);
    if (prefilterCube) glDeleteTextures(1, &prefilterCube);
    if (brdfLUT) glDeleteTextures(1, &brdfLUT);
    if (captureFBO) glDeleteFramebuffers(1, &captureFBO);
    if (captureRBO) glDeleteRenderbuffers(1, &captureRBO);

    initialized = false;
    iblReady = false;
}

void IBLPrecompute::PrecomputeFromCubemap(GLuint sourceCubemap) {
    if (!initialized) {
        std::cerr << "[IBL_INIT][ERROR] Not initialized, call Init() first\n";
        return;
    }

    if (sourceCubemap == 0) {
        std::cerr << "[IBL_INIT][ERROR] Invalid source cubemap\n";
        return;
    }

    auto start = std::chrono::high_resolution_clock::now();

    std::cout << "[IBL_INIT] Source=cubemap (six-face)\n";

    // Generate irradiance map
    GenerateIrradianceMap(sourceCubemap);

    // Generate prefiltered specular map
    GeneratePrefilterMap(sourceCubemap);

    // Generate BRDF LUT (independent of environment)
    GenerateBRDFLUT();

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);

    iblReady = true;

    std::cout << "[IBL_INIT] Completed (time=" << duration.count() << "ms)\n";
}

void IBLPrecompute::BindFBO(GLenum target, GLuint fbo) {
    if (currentBoundFBO != fbo) {
        glBindFramebuffer(target, fbo);
        currentBoundFBO = fbo;
    }
}

void IBLPrecompute::CreateCaptureFBO() {
    glGenFramebuffers(1, &captureFBO);
    glGenRenderbuffers(1, &captureRBO);

    BindFBO(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 512, 512);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, captureRBO);
}

void IBLPrecompute::SetupCaptureViews() {
    // 90-degree FOV, 1:1 aspect ratio, near=0.1, far=10
    captureProj = Matrix4::Perspective(0.1f, 10.0f, 1.0f, 90.0f);

    // Six face view matrices
    captureViews[0] = Matrix4::BuildViewMatrix(Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(0, -1, 0));   // +X
    captureViews[1] = Matrix4::BuildViewMatrix(Vector3(0, 0, 0), Vector3(-1, 0, 0), Vector3(0, -1, 0));  // -X
    captureViews[2] = Matrix4::BuildViewMatrix(Vector3(0, 0, 0), Vector3(0, 1, 0), Vector3(0, 0, 1));    // +Y
    captureViews[3] = Matrix4::BuildViewMatrix(Vector3(0, 0, 0), Vector3(0, -1, 0), Vector3(0, 0, -1));  // -Y
    captureViews[4] = Matrix4::BuildViewMatrix(Vector3(0, 0, 0), Vector3(0, 0, 1), Vector3(0, -1, 0));   // +Z
    captureViews[5] = Matrix4::BuildViewMatrix(Vector3(0, 0, 0), Vector3(0, 0, -1), Vector3(0, -1, 0));  // -Z
}

void IBLPrecompute::GenerateIrradianceMap(GLuint sourceCubemap) {
    const int IRRADIANCE_SIZE = 32;

    // Create irradiance cubemap
    glGenTextures(1, &irradianceCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceCube);

    // Try RGBA16F first, fallback to RGBA8 if not supported
    GLenum internalFormat = GL_RGBA16F;
    for (int i = 0; i < 6; ++i) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, internalFormat,
                     IRRADIANCE_SIZE, IRRADIANCE_SIZE, 0, GL_RGBA, GL_FLOAT, nullptr);
    }

    // Check if format is supported
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        std::cout << "[IBL_INIT][WARN] RGBA16F not supported, using RGBA8 for irradiance\n";
        internalFormat = GL_RGBA8;
        for (int i = 0; i < 6; ++i) {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, internalFormat,
                         IRRADIANCE_SIZE, IRRADIANCE_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Render to each face
    BindFBO(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, IRRADIANCE_SIZE, IRRADIANCE_SIZE);

    glUseProgram(shIrradiance->GetProgram());
    glUniform1i(glGetUniformLocation(shIrradiance->GetProgram(), "uEnvMap"), 0);
    glUniformMatrix4fv(glGetUniformLocation(shIrradiance->GetProgram(), "projMatrix"), 1, false, (float*)&captureProj);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, sourceCubemap);

    glViewport(0, 0, IRRADIANCE_SIZE, IRRADIANCE_SIZE);
    BindFBO(GL_FRAMEBUFFER, captureFBO);

    for (int i = 0; i < 6; ++i) {
        glUniformMatrix4fv(glGetUniformLocation(shIrradiance->GetProgram(), "viewMatrix"), 1, false, (float*)&captureViews[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, irradianceCube, 0);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        unitCube->Draw();
    }

    std::cout << "[IBL_INIT] Irradiance done (size=" << IRRADIANCE_SIZE << ")\n";
}

void IBLPrecompute::GeneratePrefilterMap(GLuint sourceCubemap) {
    const int PREFILTER_SIZE = 128;
    const int MAX_MIP_LEVELS = 5;

    // Create prefiltered cubemap with mipmaps
    glGenTextures(1, &prefilterCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterCube);

    GLenum internalFormat = GL_RGBA16F;
    for (int i = 0; i < 6; ++i) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, internalFormat,
                     PREFILTER_SIZE, PREFILTER_SIZE, 0, GL_RGBA, GL_FLOAT, nullptr);
    }

    // Check if format is supported
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        std::cout << "[IBL_INIT][WARN] RGBA16F not supported, using RGBA8 for prefilter\n";
        internalFormat = GL_RGBA8;
        for (int i = 0; i < 6; ++i) {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, internalFormat,
                         PREFILTER_SIZE, PREFILTER_SIZE, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        }
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Generate mipmaps
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    // Render to each mip level
    glUseProgram(shPrefilter->GetProgram());
    glUniform1i(glGetUniformLocation(shPrefilter->GetProgram(), "uEnvMap"), 0);
    glUniformMatrix4fv(glGetUniformLocation(shPrefilter->GetProgram(), "projMatrix"), 1, false, (float*)&captureProj);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, sourceCubemap);

    BindFBO(GL_FRAMEBUFFER, captureFBO);

    for (int mip = 0; mip < MAX_MIP_LEVELS; ++mip) {
        // Calculate mip dimensions and roughness
        int mipSize = static_cast<int>(PREFILTER_SIZE * std::pow(0.5, mip));
        float roughness = static_cast<float>(mip) / static_cast<float>(MAX_MIP_LEVELS - 1);

        glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mipSize, mipSize);
        glViewport(0, 0, mipSize, mipSize);

        glUniform1f(glGetUniformLocation(shPrefilter->GetProgram(), "uRoughness"), roughness);

        for (int i = 0; i < 6; ++i) {
            glUniformMatrix4fv(glGetUniformLocation(shPrefilter->GetProgram(), "viewMatrix"), 1, false, (float*)&captureViews[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, prefilterCube, mip);

            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            unitCube->Draw();
        }
    }

    std::cout << "[IBL_INIT] Prefilter done (mips=" << MAX_MIP_LEVELS << ")\n";
}

void IBLPrecompute::GenerateBRDFLUT() {
    const int LUT_SIZE = 512;

    // Create BRDF LUT texture
    glGenTextures(1, &brdfLUT);
    glBindTexture(GL_TEXTURE_2D, brdfLUT);

    GLenum internalFormat = GL_RG16F;
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, LUT_SIZE, LUT_SIZE, 0, GL_RG, GL_FLOAT, nullptr);

    // Check if format is supported
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        std::cout << "[IBL_INIT][WARN] RG16F not supported, using RG8 for BRDF LUT\n";
        internalFormat = GL_RG8;
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, LUT_SIZE, LUT_SIZE, 0, GL_RG, GL_UNSIGNED_BYTE, nullptr);
    }

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Render full-screen quad
    BindFBO(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, LUT_SIZE, LUT_SIZE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, brdfLUT, 0);

    glViewport(0, 0, LUT_SIZE, LUT_SIZE);
    glUseProgram(shBRDF->GetProgram());
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Render full-screen quad (use unitCube as a makeshift quad renderer)
    // Alternatively, we could create a proper quad mesh, but unitCube works for this purpose
    unitCube->Draw();

    std::cout << "[IBL_INIT] BRDF LUT done\n";
}
