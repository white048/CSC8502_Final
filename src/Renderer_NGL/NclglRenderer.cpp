#include "NclglRenderer.h"
#include "UnitCube.h"
#include "WaterRenderer.h"
#include "Buoyancy.h"

#include <stdexcept>
#include <algorithm>
#include <array>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <string>
#include <vector>
#include <cmath>
#include <chrono>
#include <limits>
#include <glad.h>
#include <SOIL.h>

// Ensure Vector types are visible
#include "Vector2.h"
#include "Vector3.h"
#include "Vector4.h"
// Vector4i is defined in Mesh.h

// stb_image for HDR loading (implementation is in nclgl.lib/OGLTexture.cpp)
// Do NOT define STB_IMAGE_IMPLEMENTATION here to avoid LNK2005 duplicate symbol errors
#include "../../external/CSC8502 GLTF/nclgl/Extra/stb/stb_image.h"

// GLTF loader for DamagedHelmet model
#include "../../external/CSC8502 GLTF/nclgl/Extra/GLTFLoader.h"

// 说明：按你这套 nclgl 的真实接口：
// - Mesh: MeshFromVectors(...) / LoadFromMeshFile(...)
// - Shader: LoadSuccess(), GetProgram()
// - Window::GetScreenSize() -> 用 .x/.y 直接取宽高
// - Matrix4: 默认构造是单位矩阵
// - 统一 uniform: projMatrix / viewMatrix / modelMatrix
// - PI 常量由 common.h 提供

// ----------------------------------------------------------------------
// Local clamp helper (no dependency on <algorithm> or C++17 std::clamp)
// ----------------------------------------------------------------------
template<typename T>
static inline T ClampValue(const T& v, const T& lo, const T& hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// Windows Virtual Key Codes for bracket keys (not in NCLGL enum)
#ifndef VK_OEM_4
#define VK_OEM_4 0xDB  // '[' key
#endif
#ifndef VK_OEM_6
#define VK_OEM_6 0xDD  // ']' key
#endif

// [STAGE-K] Helper function for smooth interpolation
static inline float smoothstep(float edge0, float edge1, float x) {
    float t = std::max(0.0f, std::min(1.0f, (x - edge0) / (edge1 - edge0)));
    return t * t * (3.0f - 2.0f * t);
}

static inline float RadiansToDegrees(float r) {
    return r * 180.0f / 3.14159265359f;
}

NclglRenderer::NclglRenderer(Window& parent)
    : OGLRenderer(parent)
    , window(parent)
    , camera(nullptr)
    , splitScreenEnabled(false)
    , secondaryCamera(nullptr)
    , splitScreenToggleKey(KEYBOARD_9)
    , shader(nullptr)
    , lightingShader(nullptr)
    , texturedShader(nullptr)
    , postProcessShader(nullptr)
    , pbrShader(nullptr)
    , normalDebugShader(nullptr)
    , mesh(nullptr)
    , sphereMesh(nullptr)
    , screenQuad(nullptr)
    , projMatrix()
    , viewMatrix()
    , modelMatrix()
    , rotation(0.0f)
    , useMinimalPipeline(false)   // Default: use full 3D pipeline (not minimal triangle)
    , minimalPipelineReady(false)
    , pendingPostInit(true)
    , minimalProgram(0)
    , minimalVAO(0)
    , minimalVBO(0)
    , wireframeMode(false)
    , depthTestEnabled(true)
    , cullFaceMode(1)  // Start with backface culling
    , showFpsInTitle(true)
    , fpsAccumulator(0.0f)
    , fpsFrameCount(0)
    , lastFPS(0.0f)
    , camPos(0, 0, 10)          // Start 10 units back from origin
    , camYaw(0.0f)              // Facing forward
    , camPitch(0.0f)            // Level view
    , moveSpeed(6.0f)           // Base speed
    , moveSpeedFast(12.0f)      // Shift speed
    , moveSpeedSlow(2.0f)       // Ctrl speed
    , mouseSensitivity(0.12f)   // Mouse sensitivity
    , axesVAO(0)
    , axesVBO(0)
    , axesShader(nullptr)
    , axesReady(false)
    , currentShadingMode(ShadingMode::VertexColor)
    , lightingEnabled(true)
    , shininess(32.0f)
    , lightPosition(2, 3, 2)    // Closer for PBR visibility
    , lightColor(1, 1, 1)
    , lightIntensity(12.0f)     // Default light intensity
    , proceduralTexture(0)
    , useTexture(true)
    , textureFilterMode(1)  // LINEAR
    , textureWrapMode(0)    // REPEAT
    , postProcessEnabled(false)
    , postProcessFBOReady(false)
    , postProcessMode(0)
    , postProcessFBO(0)
    , postProcessTexture(0)
    , postProcessDepthRBO(0)
    , usePBR(true)               // Default: PBR shading
    , useNormalMap(true)         // Default: normal mapping ON
    , useGammaCorrection(true)   // Default: gamma correction ON
    , renderSphere(false)        // Default: show helmet (not sphere/cube)
    , exposure(1.8f)             // Default exposure
    , toneMappingMode(1)         // Default: ACES
    , ambientStrength(0.10f)     // Default ambient strength
    , useManualGamma(false)      // Default: use FRAMEBUFFER_SRGB
    , invertNormalGreen(false)   // Default: OpenGL convention
    , useSRGBFramebuffer(true)   // Default: enable sRGB framebuffer
    , pbrAlbedoTex(0)
    , pbrNormalTex(0)
    , pbrMetalTex(0)
    , pbrRoughTex(0)
    , useIBL(true)               // Default: IBL enabled
    , showSkybox(true)           // Default: show skybox
    , skyUseSixFace(true)        // Default: use six-face cubemap
    , skyboxCube6(0)
    , envEquirectTex(0)
    , envCubeMap(0)
    , irradianceCube(0)
    , prefilterCube(0)
    , brdfLUT(0)
    , captureFBO(0)
    , captureRBO(0)
    , shEquirect2Cube(nullptr)
    , shIrradiance(nullptr)
    , shPrefilter(nullptr)
    , shBRDF(nullptr)
    , skyboxShader(nullptr)
    , cubeMesh(nullptr)
    , unitCube(nullptr)
    , renderHelmet(true)         // Default: show helmet (not sphere)
    , helmetMesh(nullptr)
    , helmetScene(nullptr)
    , helmetAlbedoTex(0)
    , helmetNormalTex(0)
    , helmetMetalRoughTex(0)
    , helmetAOTex(0)
    , helmetEmissiveTex(0)
    , prevKeyStateF5(false)
    , prevKeyStateF6(false)
    , prevKeyStateF7(false)
    , prevKeyStateF8(false)
    , prevKeyStateF9(false)
    , prevKeyState4(false)
    , prevKeyState5(false)
    , keyDebounceTimer(0.0f)
    , currentBoundFBO(0)
    , geomMode(GeometryMode::WaterSphere)  // Default: water sphere as primary model
    , waterRenderer(nullptr)
    , buoyancy(nullptr)
    , showWater(true)
    , waterWireframe(false)
    , waterDebugFlat(false)
    , waterSphereNoCull(true)    // [STAGE-I] default: no culling for water sphere
    , waterSphereCenter(0.0f, 0.0f, 0.0f)
    , season(SeasonMode::Spring)  // Default: spring season
    , islandColormapTex(0)
    , islandAssetsLoaded(false)
    , currentIslandParts(nullptr)
    , islandScale(0.20f)           // ✅ 减小到 1/4，让小岛占水球直径约 1/8
    , islandBaseLift(0.20f)        // ✅ 进一步降低基础抬升（从0.30→0.20）
    , islandSubmergeDepth(0.08f)   // ✅ 让岛底轻微插入球体表面
    , islandContactTweak(-0.20f)   // ✅ 增大下压量，从 -0.075 改为 -0.20（彻底消除缝隙）
    , islandBobAmp(0.02f)          // ✅ 降低振幅：2% 半径，极其轻微的起伏
    , islandBobHz(0.04f)           // ✅ 降低频率：约 25 秒一周期，非常缓慢
    , islandTiltDeg(1.2f)          // ✅ 轻微倾斜（会在DrawIsland分解为X/Z）
    , islandTiltHz(0.08f)          // ✅ 与bob同步
    , islandYawDegPerSec(0.5f)     // ✅ 非常慢的自转
    , islandYawAccumulator(0.0f)
    , islandGlobalTime(0.0f)
    , islandWobbleTime(0.0f)
    , showNormals(false)           // ✅ 默认不显示法线
    , showAxes(false)              // ✅ 默认不显示坐标轴
    , snowflakeTex(0)
    , snowShader(nullptr)
    , snowDebugShader(nullptr)
    , snowParticleShader(nullptr)    // [STAGE-I]
    , snowQuadMesh(nullptr)
    , snowVAO(0)                     // [STAGE-I]
    , snowVBO(0)                     // [STAGE-I]
    , snowInited(false)
    , debugSnowOnlyMode(false)     // DEBUG: Off by default, toggle with F9
    , debugFreezeIslandBob(false)  // DEBUG: Will enable later for camera testing
    , showSnowDebugQuad(false)     // [STAGE-I] Hide magenta debug quad by default
    // [STAGE-J] Day/Night Time System
    , timeOfDay(0.0f)              // Start at day (0.0 = full day, 1.0 = full night)
    , dayNightSpeed(0.05f)         // 20 second full cycle by default
    , autoTimeTransition(true)     // Auto-advance time enabled by default
    // [STAGE-J] Day/Night Skybox
    , skyboxMode(SkyboxMode::DayNightBlend)  // Default to new day/night blended mode
    , cubeMapDay(0)
    , cubeMapNight(0)
    , skyboxDayNightShader(nullptr)
    // [STAGE-J] Celestial Bodies
    , celestialShader(nullptr)
    // [STAGE-K] Day/Night Switch
    , isDay(true)                  // Start in day mode
    , prevIsDay(true)
    , currentCubeMap(0)            // Will be set to cubeMapDay in LoadAssets
    // [STAGE-K] Auto Camera Track
    , useAutoCamera(true)          // Start in auto-track mode
    , camTrackT(0.0f)
    , autoCamAngle(0.0f)
    , autoCamOrbitRadius(0.0f)
    , autoCamHeightOffset(0.0f)
    , autoCamAngularSpeed(2.0f * 3.14159265359f / 22.0f) // full orbit ~22s
    , islandRootPosition(0.0f, 0.0f, 0.0f)
    , islandRootMatrix()
    , islandTopHeight(1.0f)
{
    std::cout << "[STATE] Default geometry mode = WaterSphere\n";
    std::cout << "[STATE] Default season mode = Spring\n";
    std::cout << "[CAMERA] BoatOrbit camera enabled (radius=2.0*R, heightOffset=0.3*R, period=20s)\n";
}

NclglRenderer::~NclglRenderer(void) {
    DestroyMinimalTrianglePipeline();
    DestroyCoordinateAxes();
    ShutdownWaterSystem();
    ShutdownIslandSystem();

    // Delete meshes
    delete mesh;
    delete sphereMesh;
    delete screenQuad;
    delete cubeMesh;
    delete helmetScene;  // This will clean up helmetMesh
    delete unitCube;

    // Delete shaders
    delete shader;
    delete lightingShader;
    delete texturedShader;
    delete postProcessShader;
    delete pbrShader;
    delete normalDebugShader;
    // Note: axesShader points to 'shader', don't delete it separately
    delete shEquirect2Cube;
    delete shIrradiance;
    delete shPrefilter;
    delete shBRDF;
    delete skyboxShader;

    // Cameras
    delete camera;
    if (secondaryCamera) {
        delete secondaryCamera;
        secondaryCamera = nullptr;
    }

    // Delete textures
    if (proceduralTexture) {
        glDeleteTextures(1, &proceduralTexture);
    }

    // Delete PBR textures
    if (pbrAlbedoTex) glDeleteTextures(1, &pbrAlbedoTex);
    if (pbrNormalTex) glDeleteTextures(1, &pbrNormalTex);
    if (pbrMetalTex) glDeleteTextures(1, &pbrMetalTex);
    if (pbrRoughTex) glDeleteTextures(1, &pbrRoughTex);

    // Delete IBL textures
    if (skyboxCube6) glDeleteTextures(1, &skyboxCube6);
    if (envEquirectTex) glDeleteTextures(1, &envEquirectTex);
    if (envCubeMap) glDeleteTextures(1, &envCubeMap);
    if (irradianceCube) glDeleteTextures(1, &irradianceCube);
    if (prefilterCube) glDeleteTextures(1, &prefilterCube);
    if (brdfLUT) glDeleteTextures(1, &brdfLUT);

    // Delete helmet textures
    if (helmetAlbedoTex) glDeleteTextures(1, &helmetAlbedoTex);
    if (helmetNormalTex) glDeleteTextures(1, &helmetNormalTex);
    if (helmetMetalRoughTex) glDeleteTextures(1, &helmetMetalRoughTex);
    if (helmetAOTex) glDeleteTextures(1, &helmetAOTex);
    if (helmetEmissiveTex) glDeleteTextures(1, &helmetEmissiveTex);

    // Delete FBO
    if (postProcessFBO) {
        glDeleteFramebuffers(1, &postProcessFBO);
    }
    if (postProcessTexture) {
        glDeleteTextures(1, &postProcessTexture);
    }
    if (postProcessDepthRBO) {
        glDeleteRenderbuffers(1, &postProcessDepthRBO);
    }

    // Delete IBL FBO
    if (captureFBO) {
        glDeleteFramebuffers(1, &captureFBO);
    }
    if (captureRBO) {
        glDeleteRenderbuffers(1, &captureRBO);
    }

    mesh = nullptr;
    sphereMesh = nullptr;
    screenQuad = nullptr;
    shader = nullptr;
    lightingShader = nullptr;
    texturedShader = nullptr;
    postProcessShader = nullptr;
    pbrShader = nullptr;
    camera = nullptr;
}

//void NclglRenderer::InitGL() {
//    glEnable(GL_DEPTH_TEST);
//    glDepthFunc(GL_LESS);
//
//    glEnable(GL_CULL_FACE);
//    glCullFace(GL_BACK);
//
//    glClearColor(0.20f, 0.25f, 0.30f, 1.0f);
//}

namespace {

void LabelGLObject(GLenum type, GLuint name, const std::string& label) {
    if (glObjectLabel) {
        glObjectLabel(type, name, static_cast<GLsizei>(label.size()), label.c_str());
    }
}

GLuint CompileInlineShader(GLenum stage, const char* source, const std::string& label) {
    GLuint shader = glCreateShader(stage);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint status = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status != GL_TRUE) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
        std::string info(std::max(logLength, 1), '\0');
        if (logLength > 0) {
            glGetShaderInfoLog(shader, logLength, nullptr, &info[0]);
        }
        std::stringstream ss;
        ss << "[MinimalShader] Compile failure in '" << label << "'\n" << info;
        std::cerr << ss.str() << std::endl;
        glDeleteShader(shader);
        throw std::runtime_error(ss.str());
    }

    LabelGLObject(GL_SHADER, shader, label);
    return shader;
}

GLuint LinkInlineProgram(GLuint vs, GLuint fs, const std::string& label) {
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint status = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (status != GL_TRUE) {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
        std::string info(std::max(logLength, 1), '\0');
        if (logLength > 0) {
            glGetProgramInfoLog(program, logLength, nullptr, &info[0]);
        }
        std::stringstream ss;
        ss << "[MinimalShader] Link failure for program '" << label << "'\n" << info;
        std::cerr << ss.str() << std::endl;
        glDeleteProgram(program);
        throw std::runtime_error(ss.str());
    }

    LabelGLObject(GL_PROGRAM, program, label);
    return program;
}

}

// 使用 Mesh::MeshFromVectors 构建一个立方体（带UV和法线）
static Mesh* BuildCubeWithMeshFromVectors() {
    // 为每个面创建独立的顶点（24个顶点 = 6面 x 4顶点/面）
    // 这样每个面可以有正确的法线和UV坐标
    std::vector<Vector3> positions;
    std::vector<Vector4> colours;
    std::vector<Vector2> texCoords;
    std::vector<Vector3> normals;
    std::vector<unsigned int> indices;

    // 前面 (Z+)
    positions.push_back(Vector3(-1, -1,  1)); colours.push_back(Vector4(0, 0, 1, 1)); texCoords.push_back(Vector2(0, 0)); normals.push_back(Vector3(0, 0, 1));
    positions.push_back(Vector3( 1, -1,  1)); colours.push_back(Vector4(0, 1, 1, 1)); texCoords.push_back(Vector2(1, 0)); normals.push_back(Vector3(0, 0, 1));
    positions.push_back(Vector3( 1,  1,  1)); colours.push_back(Vector4(1, 1, 1, 1)); texCoords.push_back(Vector2(1, 1)); normals.push_back(Vector3(0, 0, 1));
    positions.push_back(Vector3(-1,  1,  1)); colours.push_back(Vector4(0, 1, 0, 1)); texCoords.push_back(Vector2(0, 1)); normals.push_back(Vector3(0, 0, 1));
    indices.insert(indices.end(), {0, 1, 2, 2, 3, 0});

    // 右面 (X+)
    positions.push_back(Vector3( 1, -1,  1)); colours.push_back(Vector4(1, 0, 0, 1)); texCoords.push_back(Vector2(0, 0)); normals.push_back(Vector3(1, 0, 0));
    positions.push_back(Vector3( 1, -1, -1)); colours.push_back(Vector4(1, 0, 1, 1)); texCoords.push_back(Vector2(1, 0)); normals.push_back(Vector3(1, 0, 0));
    positions.push_back(Vector3( 1,  1, -1)); colours.push_back(Vector4(1, 1, 0, 1)); texCoords.push_back(Vector2(1, 1)); normals.push_back(Vector3(1, 0, 0));
    positions.push_back(Vector3( 1,  1,  1)); colours.push_back(Vector4(1, 1, 1, 1)); texCoords.push_back(Vector2(0, 1)); normals.push_back(Vector3(1, 0, 0));
    indices.insert(indices.end(), {4, 5, 6, 6, 7, 4});

    // 后面 (Z-)
    positions.push_back(Vector3( 1, -1, -1)); colours.push_back(Vector4(1, 0, 0, 1)); texCoords.push_back(Vector2(0, 0)); normals.push_back(Vector3(0, 0, -1));
    positions.push_back(Vector3(-1, -1, -1)); colours.push_back(Vector4(1, 1, 0, 1)); texCoords.push_back(Vector2(1, 0)); normals.push_back(Vector3(0, 0, -1));
    positions.push_back(Vector3(-1,  1, -1)); colours.push_back(Vector4(0, 1, 0, 1)); texCoords.push_back(Vector2(1, 1)); normals.push_back(Vector3(0, 0, -1));
    positions.push_back(Vector3( 1,  1, -1)); colours.push_back(Vector4(1, 1, 1, 1)); texCoords.push_back(Vector2(0, 1)); normals.push_back(Vector3(0, 0, -1));
    indices.insert(indices.end(), {8, 9, 10, 10, 11, 8});

    // 左面 (X-)
    positions.push_back(Vector3(-1, -1, -1)); colours.push_back(Vector4(0, 0, 1, 1)); texCoords.push_back(Vector2(0, 0)); normals.push_back(Vector3(-1, 0, 0));
    positions.push_back(Vector3(-1, -1,  1)); colours.push_back(Vector4(0, 1, 1, 1)); texCoords.push_back(Vector2(1, 0)); normals.push_back(Vector3(-1, 0, 0));
    positions.push_back(Vector3(-1,  1,  1)); colours.push_back(Vector4(1, 0, 1, 1)); texCoords.push_back(Vector2(1, 1)); normals.push_back(Vector3(-1, 0, 0));
    positions.push_back(Vector3(-1,  1, -1)); colours.push_back(Vector4(1, 1, 0, 1)); texCoords.push_back(Vector2(0, 1)); normals.push_back(Vector3(-1, 0, 0));
    indices.insert(indices.end(), {12, 13, 14, 14, 15, 12});

    // 上面 (Y+)
    positions.push_back(Vector3(-1,  1,  1)); colours.push_back(Vector4(0, 1, 0, 1)); texCoords.push_back(Vector2(0, 0)); normals.push_back(Vector3(0, 1, 0));
    positions.push_back(Vector3( 1,  1,  1)); colours.push_back(Vector4(1, 1, 0, 1)); texCoords.push_back(Vector2(1, 0)); normals.push_back(Vector3(0, 1, 0));
    positions.push_back(Vector3( 1,  1, -1)); colours.push_back(Vector4(1, 1, 1, 1)); texCoords.push_back(Vector2(1, 1)); normals.push_back(Vector3(0, 1, 0));
    positions.push_back(Vector3(-1,  1, -1)); colours.push_back(Vector4(0, 1, 1, 1)); texCoords.push_back(Vector2(0, 1)); normals.push_back(Vector3(0, 1, 0));
    indices.insert(indices.end(), {16, 17, 18, 18, 19, 16});

    // 下面 (Y-)
    positions.push_back(Vector3(-1, -1, -1)); colours.push_back(Vector4(0, 0, 1, 1)); texCoords.push_back(Vector2(0, 0)); normals.push_back(Vector3(0, -1, 0));
    positions.push_back(Vector3( 1, -1, -1)); colours.push_back(Vector4(1, 0, 1, 1)); texCoords.push_back(Vector2(1, 0)); normals.push_back(Vector3(0, -1, 0));
    positions.push_back(Vector3( 1, -1,  1)); colours.push_back(Vector4(1, 0, 0, 1)); texCoords.push_back(Vector2(1, 1)); normals.push_back(Vector3(0, -1, 0));
    positions.push_back(Vector3(-1, -1,  1)); colours.push_back(Vector4(0, 0, 0, 1)); texCoords.push_back(Vector2(0, 1)); normals.push_back(Vector3(0, -1, 0));
    indices.insert(indices.end(), {20, 21, 22, 22, 23, 20});

    // 空的切线和蒙皮数据
    std::vector<Vector4> tangents;
    std::vector<Vector4> skinWeights;
    std::vector<Vector4i> skinIndices;

    // 一个子网格，绘制所有索引
    Mesh::SubMesh sm;
    sm.start = 0;
    sm.count = (int)indices.size();
    sm.base = 0;
    std::vector<Mesh::SubMesh> layers = { sm };

    // 构建 Mesh
    return Mesh::MeshFromVectors(
        positions, colours, texCoords, normals, tangents, skinWeights, skinIndices,
        indices, layers
    );
}

// ============================================================================
// UV SPHERE GENERATION (lat x lon tessellation)
// ============================================================================
static Mesh* BuildUVSphere(int latitudes, int longitudes, float radius = 1.0f) {
    std::vector<Vector3> positions;
    std::vector<Vector4> colours;
    std::vector<Vector2> texCoords;
    std::vector<Vector3> normals;
    std::vector<Vector4> tangents;
    std::vector<unsigned int> indices;

    // Generate vertices
    for (int lat = 0; lat <= latitudes; ++lat) {
        float theta = lat * PI / latitudes;  // 0 to PI
        float sinTheta = sinf(theta);
        float cosTheta = cosf(theta);

        for (int lon = 0; lon <= longitudes; ++lon) {
            float phi = lon * 2.0f * PI / longitudes;  // 0 to 2PI
            float sinPhi = sinf(phi);
            float cosPhi = cosf(phi);

            // Position (spherical coordinates)
            float x = cosPhi * sinTheta;
            float y = cosTheta;
            float z = sinPhi * sinTheta;

            positions.push_back(Vector3(x * radius, y * radius, z * radius));

            // Normal (same as normalized position for unit sphere)
            normals.push_back(Vector3(x, y, z));

            // UV coordinates
            float u = (float)lon / longitudes;
            float v = (float)lat / latitudes;
            texCoords.push_back(Vector2(u, v));

            // Tangent (direction of increasing longitude)
            // T = d(position)/d(phi) = (-sin(phi), 0, cos(phi)) * sin(theta)
            float tx = -sinPhi * sinTheta;
            float ty = 0.0f;
            float tz = cosPhi * sinTheta;
            float tLen = sqrtf(tx*tx + ty*ty + tz*tz);
            if (tLen > 0.0001f) {
                tx /= tLen;
                ty /= tLen;
                tz /= tLen;
            }
            // w = 1.0 for right-handed TBN (bitangent = cross(N, T))
            tangents.push_back(Vector4(tx, ty, tz, 1.0f));

            // Color (gradient based on height for visual interest)
            float colorVal = (y + 1.0f) * 0.5f; // 0 to 1
            colours.push_back(Vector4(colorVal, 0.7f, 1.0f - colorVal, 1.0f));
        }
    }

    // Generate indices (two triangles per quad)
    for (int lat = 0; lat < latitudes; ++lat) {
        for (int lon = 0; lon < longitudes; ++lon) {
            int first = (lat * (longitudes + 1)) + lon;
            int second = first + longitudes + 1;

            // Triangle 1
            indices.push_back(first);
            indices.push_back(second);
            indices.push_back(first + 1);

            // Triangle 2
            indices.push_back(second);
            indices.push_back(second + 1);
            indices.push_back(first + 1);
        }
    }

    // Empty skin data
    std::vector<Vector4> skinWeights;
    std::vector<Vector4i> skinIndices;

    // Single submesh
    Mesh::SubMesh sm;
    sm.start = 0;
    sm.count = (int)indices.size();
    sm.base = 0;
    std::vector<Mesh::SubMesh> layers = { sm };

    return Mesh::MeshFromVectors(
        positions, colours, texCoords, normals, tangents,
        skinWeights, skinIndices, indices, layers
    );
}

// Create a screen-space quad for post-processing
static Mesh* BuildScreenQuad() {
    std::vector<Vector3> positions = {
        Vector3(-1, -1, 0), Vector3(1, -1, 0),
        Vector3(1, 1, 0), Vector3(-1, 1, 0)
    };
    std::vector<Vector4> colours(4, Vector4(1, 1, 1, 1));
    std::vector<Vector2> texCoords = {
        Vector2(0, 0), Vector2(1, 0),
        Vector2(1, 1), Vector2(0, 1)
    };
    std::vector<Vector3> normals;
    std::vector<Vector4> tangents;
    std::vector<Vector4> skinWeights;
    std::vector<Vector4i> skinIndices;
    std::vector<unsigned int> indices = {0, 1, 2, 2, 3, 0};

    Mesh::SubMesh sm;
    sm.start = 0; sm.count = 6; sm.base = 0;
    std::vector<Mesh::SubMesh> layers = { sm };

    return Mesh::MeshFromVectors(
        positions, colours, texCoords, normals, tangents,
        skinWeights, skinIndices, indices, layers
    );
}

void NclglRenderer::CreateProceduralTexture() {
    // Generate checkerboard texture
    const int texWidth = 64;
    const int texHeight = 64;
    const int checkerSize = 8;
    std::vector<unsigned char> data(texWidth * texHeight * 3);

    for (int y = 0; y < texHeight; ++y) {
        for (int x = 0; x < texWidth; ++x) {
            bool isWhite = ((x / checkerSize) + (y / checkerSize)) % 2 == 0;
            unsigned char color = isWhite ? 255 : 64;
            int idx = (y * texWidth + x) * 3;
            data[idx] = color;
            data[idx + 1] = color;
            data[idx + 2] = color;
        }
    }

    glGenTextures(1, &proceduralTexture);
    glBindTexture(GL_TEXTURE_2D, proceduralTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, texWidth, texHeight, 0,
                 GL_RGB, GL_UNSIGNED_BYTE, data.data());

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glBindTexture(GL_TEXTURE_2D, 0);

    std::cout << "[Texture] Procedural checkerboard created (64x64)\n";
}

// ============================================================================
// TEXTURE LOADING HELPER (with proper format handling for single-channel textures)
// ============================================================================

static GLuint LoadTextureFromFile(const std::string& path, bool useSRGB = false) {
    GLuint texID = 0;
    int width, height, channels;

    // Load image data with STB (auto-detect channels)
    unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 0);

    if (!data) {
        std::cerr << "  [FAIL] " << path << " - " << stbi_failure_reason() << "\n";
        return 0;
    }

    // Set pixel unpack alignment to 1 for safe handling of single-channel/non-aligned textures
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    // Select format and sized internal format based on channel count
    GLenum format = GL_RGB;
    GLenum internalFormat = useSRGB ? GL_SRGB8 : GL_RGB8;

    switch (channels) {
        case 1:
            format = GL_RED;
            internalFormat = GL_R8;
            break;
        case 2:
            format = GL_RG;
            internalFormat = GL_RG8;
            break;
        case 3:
            format = GL_RGB;
            internalFormat = useSRGB ? GL_SRGB8 : GL_RGB8;
            break;
        case 4:
            format = GL_RGBA;
            internalFormat = useSRGB ? GL_SRGB8_ALPHA8 : GL_RGBA8;
            break;
        default:
            // Fallback to RGB
            format = GL_RGB;
            internalFormat = useSRGB ? GL_SRGB8 : GL_RGB8;
            std::cerr << "  [WARN] Unexpected channel count: " << channels << ", using RGB\n";
            break;
    }

    // Create and bind texture
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_2D, texID);

    // Upload texture data
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0,
                 format, GL_UNSIGNED_BYTE, data);

    NclglRenderer::CheckGLError(__FILE__, __LINE__, "glTexImage2D");

    // Set texture swizzle for single/dual channel textures to ensure .rgb sampling works
    if (channels == 1) {
        // Single channel: map R to RGB, A=1
        GLint swizzleMask[] = { GL_RED, GL_RED, GL_RED, GL_ONE };
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzleMask);
    }
    if (channels == 2) {
        // Dual channel: R,G to RG, B=0, A=1
        GLint swizzleMask[] = { GL_RED, GL_GREEN, GL_ZERO, GL_ONE };
        glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzleMask);
    }

    // Set texture parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    // Generate mipmaps
    glGenerateMipmap(GL_TEXTURE_2D);

    glBindTexture(GL_TEXTURE_2D, 0);

    // Reset alignment to default
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    // Free STB data
    stbi_image_free(data);

    // Debug output
    std::cout << "  [OK] " << path << " (w=" << width << ", h=" << height
              << ", ch=" << channels << ") format=0x" << std::hex << format
              << " internal=0x" << internalFormat << std::dec << "\n";

    return texID;
}

// Load six-face cubemap from folder
// dir: path to folder ending with /, e.g., "assets/textures/envmap_interstellar/"
// Files must be named: *_rt.tga, *_lf.tga, *_up.tga, *_dn.tga, *_bk.tga, *_ft.tga
GLuint LoadCubemapFromFolder(const std::string& dir) {
    std::cout << "[SKY] Loading six-face cubemap from: " << dir << "\n";

    // Define face names and their corresponding OpenGL targets
    struct CubeFace {
        std::string suffix;
        GLenum target;
        const char* name;
    };

    CubeFace faces[6] = {
        {"rt.tga", GL_TEXTURE_CUBE_MAP_POSITIVE_X, "POSITIVE_X (right)"},
        {"lf.tga", GL_TEXTURE_CUBE_MAP_NEGATIVE_X, "NEGATIVE_X (left)"},
        {"up.tga", GL_TEXTURE_CUBE_MAP_POSITIVE_Y, "POSITIVE_Y (up)"},
        {"dn.tga", GL_TEXTURE_CUBE_MAP_NEGATIVE_Y, "NEGATIVE_Y (down)"},
        {"bk.tga", GL_TEXTURE_CUBE_MAP_POSITIVE_Z, "POSITIVE_Z (back)"},
        {"ft.tga", GL_TEXTURE_CUBE_MAP_NEGATIVE_Z, "NEGATIVE_Z (front)"}
    };

    // Generate cubemap texture
    GLuint texID = 0;
    glGenTextures(1, &texID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texID);

    bool allLoaded = true;

    // Load each face
    for (int i = 0; i < 6; ++i) {
        // Construct path: find the prefix before the suffix
        // First, look for any file matching *_suffix pattern
        std::string pattern = dir + "*_" + faces[i].suffix;

        // For interstellar, construct the full path
        std::string baseName = "interstellar";
        std::string fullPath = dir + baseName + "_" + faces[i].suffix;

        int width, height, channels;
        unsigned char* data = stbi_load(fullPath.c_str(), &width, &height, &channels, 4); // Force RGBA

        if (data) {
            std::cout << "[SKY] Loaded " << baseName << "_" << faces[i].suffix
                      << " (" << width << "x" << height << ") -> " << faces[i].name << "\n";

            // Use GL_SRGB8_ALPHA8 for automatic gamma correction
            glTexImage2D(faces[i].target, 0, GL_SRGB8_ALPHA8, width, height, 0,
                         GL_RGBA, GL_UNSIGNED_BYTE, data);

            stbi_image_free(data);
        } else {
            std::cerr << "[SKY] FAILED to load: " << fullPath << "\n";
            std::cerr << "[STB] Error: " << stbi_failure_reason() << "\n";
            allLoaded = false;
        }
    }

    if (!allLoaded) {
        std::cerr << "[SKY] Failed to load one or more cubemap faces, cleaning up\n";
        glDeleteTextures(1, &texID);
        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
        return 0;
    }

    // Set texture parameters
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

    std::cout << "[SKY] Six-face cubemap created successfully (texID=" << texID << ")\n";
    return texID;
}

void NclglRenderer::LoadPBRTextures() {
    std::cout << "[PBR] Loading Metal053B textures...\n";

    // Load PBR textures (relative to executable/working directory)
    // Albedo uses sRGB (true), all others use linear (false)
    pbrAlbedoTex = LoadTextureFromFile("assets/textures/Metal053B_2K-JPG/Metal053B_2K-JPG_Color.jpg", true);
    pbrNormalTex = LoadTextureFromFile("assets/textures/Metal053B_2K-JPG/Metal053B_2K-JPG_NormalGL.jpg", false);
    pbrMetalTex = LoadTextureFromFile("assets/textures/Metal053B_2K-JPG/Metal053B_2K-JPG_Metalness.jpg", false);
    pbrRoughTex = LoadTextureFromFile("assets/textures/Metal053B_2K-JPG/Metal053B_2K-JPG_Roughness.jpg", false);

    // Fallback: create white 1x1 textures if loading failed
    if (!pbrAlbedoTex || !pbrNormalTex || !pbrMetalTex || !pbrRoughTex) {
        std::cout << "[PBR] Some textures failed, creating fallback constants\n";

        auto CreateFallback = [](const std::vector<unsigned char>& data, GLuint& tex) {
            if (!tex) {
                glGenTextures(1, &tex);
                glBindTexture(GL_TEXTURE_2D, tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, data.data());
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glBindTexture(GL_TEXTURE_2D, 0);
            }
        };

        CreateFallback({179, 179, 179}, pbrAlbedoTex);    // Gray albedo (0.7 linear ≈ 179 sRGB)
        CreateFallback({128, 128, 255}, pbrNormalTex);    // Flat normal (0.5, 0.5, 1.0) in tangent space
        CreateFallback({255, 255, 255}, pbrMetalTex);     // Full metal
        CreateFallback({51, 51, 51}, pbrRoughTex);        // Roughness 0.2
    }

    std::cout << "[PBR] Texture loading complete\n";
}

void NclglRenderer::PrintActiveUniforms(GLuint program) {
    GLint numUniforms = 0;
    glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &numUniforms);

    std::cout << "[Shader] Active uniforms (" << numUniforms << "):\n";

    for (GLint i = 0; i < numUniforms; ++i) {
        char name[256];
        GLsizei length;
        GLint size;
        GLenum type;
        glGetActiveUniform(program, i, sizeof(name), &length, &size, &type, name);
        GLint location = glGetUniformLocation(program, name);
        std::cout << "  [" << i << "] " << name << " (location=" << location << ")\n";
    }
}

void NclglRenderer::LoadAssets() {
    std::cout << "[LoadAssets] Starting asset loading...\n";
    std::cout << "[STAGE-F] Unity camera active (Camera::UpdateCamera disabled)\n";
    std::cout << "[STAGE-F] WaterRenderer restored, minimal snow enabled\n";
    std::cout << "\n";
    std::cout << "========================================\n";
    std::cout << "Camera Controls (Unity Free Fly Style):\n";
    std::cout << "========================================\n";
    std::cout << "  WASD        - Move forward/left/backward/right\n";
    std::cout << "  X           - Move up\n";       // [STAGE-H] Changed from Space to X
    std::cout << "  C           - Move down\n";
    std::cout << "  Shift       - Move faster (12 units/s)\n";
    std::cout << "  Ctrl        - Move slower (2 units/s)\n";
    std::cout << "  Mouse       - Look around (pitch/yaw)\n";
    std::cout << "  Arrow Keys  - Rotate camera (keyboard alternative)\n";
    std::cout << "  R           - Reset camera to origin\n";
    std::cout << "========================================\n";
    std::cout << "Other Controls:\n";
    std::cout << "========================================\n";
    std::cout << "  4           - Cycle geometry mode (WaterSphere/Helmet/TestSphere/Cube)\n";
    std::cout << "  5           - Toggle season (Spring/Winter)\n";
    std::cout << "  0           - Toggle coordinate axes\n";
    std::cout << "  9           - Toggle split-screen dual view (two cameras)\n";
    std::cout << "  N           - Toggle normal visualization\n";
    std::cout << "  F5          - Toggle IBL\n";
    std::cout << "  F6          - Toggle skybox\n";
    std::cout << "  F7          - Toggle skybox source\n";
    std::cout << "========================================\n";
    std::cout << "\n";

    // 1) Camera
    camera = new Camera(0.0f, 0.0f, Vector3(0, 0, 8));
    std::cout << "[LoadAssets] Camera created\n";

    // Split-screen secondary camera (top-down / orbit view)
    splitScreenEnabled = false;
    secondaryCamera = new Camera();
    splitScreenToggleKey = KEYBOARD_9;

    std::cout << "[DISPLAY] Split-screen toggle key initialised (prefers 9, fallback 8)\n";
    std::cout << "[DISPLAY] Split-screen toggle key assigned to: "
              << (splitScreenToggleKey == KEYBOARD_9 ? "9" : "8") << std::endl;

    // Initial secondary camera placement: above water sphere center, looking downwards
    secondaryCamera->SetPosition(waterSphereCenter + Vector3(0.0f, 15.0f, 20.0f));
    secondaryCamera->SetPitch(-30.0f);
    secondaryCamera->SetYaw(180.0f);

    // 2) Load all shaders
    shader = new Shader("VertexColorVert.glsl", "VertexColorFrag.glsl");
    if (!shader->LoadSuccess()) {
        throw std::runtime_error("VertexColor shader failed to load!");
    }
    std::cout << "[LoadAssets] VertexColor shader loaded\n";
    PrintActiveUniforms(shader->GetProgram());

    lightingShader = new Shader("LightingVert.glsl", "LightingFrag.glsl");
    if (!lightingShader->LoadSuccess()) {
        throw std::runtime_error("Lighting shader failed to load!");
    }
    std::cout << "[LoadAssets] Lighting shader loaded\n";
    PrintActiveUniforms(lightingShader->GetProgram());

    texturedShader = new Shader("TexturedVert.glsl", "TexturedFrag.glsl");
    if (!texturedShader->LoadSuccess()) {
        throw std::runtime_error("Textured shader failed to load!");
    }
    std::cout << "[LoadAssets] Textured shader loaded\n";
    PrintActiveUniforms(texturedShader->GetProgram());

    postProcessShader = new Shader("PostProcessVert.glsl", "PostProcessFrag.glsl");
    if (!postProcessShader->LoadSuccess()) {
        throw std::runtime_error("PostProcess shader failed to load!");
    }
    std::cout << "[LoadAssets] PostProcess shader loaded\n";

    pbrShader = new Shader("PBR_Vert.glsl", "PBR_Frag.glsl");
    if (!pbrShader->LoadSuccess()) {
        throw std::runtime_error("PBR shader failed to load!");
    }
    std::cout << "[LoadAssets] PBR shader loaded\n";
    PrintActiveUniforms(pbrShader->GetProgram());

    // Normal debug shader (for Shift+N visualization)
    normalDebugShader = new Shader("NormalDebugVert.glsl", "NormalDebugFrag.glsl");
    if (!normalDebugShader->LoadSuccess()) {
        throw std::runtime_error("Normal debug shader failed to load!");
    }
    std::cout << "[LoadAssets] Normal debug shader loaded\n";

    // 3) Mesh: use cube with UV and normals + UV Sphere
    mesh = BuildCubeWithMeshFromVectors();
    sphereMesh = BuildUVSphere(32, 64, 1.0f);  // lat=32, lon=64, radius=1
    screenQuad = BuildScreenQuad();
    unitCube = new UnitCube();  // Unit cube for skybox and IBL capture
    std::cout << "[LoadAssets] Cube, sphere (32x64), screen quad, and unit cube created\n";

    // 4) Create procedural texture
    CreateProceduralTexture();

    // 5) Load PBR textures
    LoadPBRTextures();

    // 6) Setup projection matrix
    const int w = (int)window.GetScreenSize().x;
    const int h = std::max(1, (int)window.GetScreenSize().y);
    const float aspect = w / float(h);

    projMatrix = Matrix4::Perspective(0.1f, 1000.0f, aspect, 45.0f);
    viewMatrix = camera->BuildViewMatrix();
    modelMatrix = Matrix4::Scale(Vector3(1.5f, 1.5f, 1.5f));  // Scale for better visibility
    rotation = 0.0f;

    std::cout << "[LoadAssets] Projection matrix created (" << w << "x" << h << ")\n";

    // 7) Setup OpenGL state
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);

    // [新增] 启用无缝立方体贴图采样，消除天空盒接缝
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glClearColor(0.12f, 0.12f, 0.12f, 1.0f);

    // Enable sRGB framebuffer for automatic gamma correction
    if (useSRGBFramebuffer) {
        glEnable(GL_FRAMEBUFFER_SRGB);
        std::cout << "[Gamma] GL_FRAMEBUFFER_SRGB enabled\n";
    }

    std::cout << "[LoadAssets] Asset loading complete!\n";
    std::cout << "=========================================\n";
    std::cout << "[Controls] 4=Geo M=Shade N=Normal G=Gamma IJKL/UO=Light ,/.=LightInt\n";
    std::cout << "           NumPad7/8=Amb -/+=Expo NumPad9=Tone Shift+N=InvertNormal\n";
    std::cout << "=========================================\n";

    // Print initial state
    std::cout << "[State] geom=" << (renderSphere ? "Sphere" : "Cube")
              << ", shading=" << (usePBR ? "PBR" : "Phong")
              << ", sRGB=" << (useSRGBFramebuffer ? "ON" : "OFF")
              << ", manualGamma=" << (useManualGamma ? "ON" : "OFF") << "\n";
    std::cout << "        exposure=" << exposure
              << ", tone=" << (toneMappingMode == 0 ? "Reinhard" : "ACES")
              << ", ambient=" << ambientStrength
              << ", lightIntensity=" << lightIntensity << "\n";
    std::cout << "[Light] pos=(" << lightPosition.x << "," << lightPosition.y << "," << lightPosition.z << ")"
              << ", color=(" << lightColor.x << "," << lightColor.y << "," << lightColor.z << ")\n";

    // Load skybox shader
    skyboxShader = new Shader("Skybox_Vert.glsl", "Skybox_Frag.glsl");
    if (!skyboxShader->LoadSuccess()) {
        std::cout << "[WARN] Skybox shader failed to load\n";
        delete skyboxShader;
        skyboxShader = nullptr;
        showSkybox = false;
    } else {
        std::cout << "[Skybox] Shader loaded successfully\n";
    }

    // Load six-face cubemap for skybox
    skyboxCube6 = LoadCubemapFromFolder("assets/textures/envmap_interstellar/");
    std::cout << "[SKY] Six-face cubemap texture ID=" << skyboxCube6 << "\n";

    // Perform IBL precomputation
    IBL_Precompute();

    // Load DamagedHelmet model (since renderHelmet defaults to true)
    if (renderHelmet && !helmetMesh) {
        LoadDamagedHelmet();
    }

    // Update state output to include IBL and geometry mode
    std::cout << "\n[STATE] useIBL=" << (useIBL ? "ON" : "OFF")
              << ", skybox=" << (showSkybox ? "ON" : "OFF")
              << ", shading=PBR, geom=" << GetGeometryModeName()
              << ", exposure=" << exposure
              << ", tone=" << (toneMappingMode == 0 ? "Reinhard" : "ACES") << "\n";

    // ========================================================================
    // [STAGE-J] Load Sun & Moon Models and Shaders
    // ========================================================================
    std::cout << "\n[STAGE-J] Loading celestial bodies and day/night system...\n";

    // Load celestial shader
    celestialShader = new Shader("CelestialToon.vert", "CelestialToon.frag");
    if (!celestialShader->LoadSuccess()) {
        std::cout << "[WARN] Celestial shader failed to load\n";
        delete celestialShader;
        celestialShader = nullptr;
    } else {
        std::cout << "[STAGE-J] Celestial toon shader loaded\n";
    }

    // Load sun and moon OBJ meshes
    sunBody.mesh = Mesh::LoadFromMeshFile("Sun_Cartoon_Lowpoly.obj");
    if (!sunBody.mesh) {
        std::cout << "[WARN] Sun OBJ failed to load, trying alternate path...\n";
        sunBody.mesh = LoadIslandOBJ("assets/models/sun/Sun_Cartoon_Lowpoly.obj");
    }
    if (sunBody.mesh) {
        std::cout << "[STAGE-J] Sun model loaded\n";
    } else {
        std::cout << "[ERROR] Failed to load sun model\n";
    }

    moonBody.mesh = Mesh::LoadFromMeshFile("half moon.obj");
    if (!moonBody.mesh) {
        std::cout << "[WARN] Moon OBJ failed to load, trying alternate path...\n";
        moonBody.mesh = LoadIslandOBJ("assets/models/moon/half moon.obj");
    }
    if (moonBody.mesh) {
        std::cout << "[STAGE-J] Moon model loaded\n";
    } else {
        std::cout << "[ERROR] Failed to load moon model\n";
    }

    // Set sun/moon properties
    sunBody.color = Vector3(1.0f, 0.92f, 0.45f); // warm yellow
    sunBody.orbitRadius = 4.0f;
    sunBody.scale = 0.35f;

    moonBody.color = Vector3(0.7f, 0.8f, 1.0f); // pale blue
    moonBody.orbitRadius = 4.0f;
    moonBody.scale = 0.28f;

    std::cout << "[STAGE-J] Sun/Moon properties: orbitRadius=" << sunBody.orbitRadius
              << ", sunScale=" << sunBody.scale << ", moonScale=" << moonBody.scale << "\n";

    // Load day/night skybox shader
    skyboxDayNightShader = new Shader("SkyboxDayNight.vert", "SkyboxDayNight.frag");
    if (!skyboxDayNightShader->LoadSuccess()) {
        std::cout << "[WARN] Day/Night skybox shader failed to load\n";
        delete skyboxDayNightShader;
        skyboxDayNightShader = nullptr;
    } else {
        std::cout << "[STAGE-J] Day/Night skybox shader loaded\n";
    }

    // Load day and night cubemaps from cross PNG
    cubeMapDay = CreateCubeMapFromVerticalCross("assets/textures/cubemap/Cubemap_Sky_sun-512x512.png");
    cubeMapNight = CreateCubeMapFromVerticalCross("assets/textures/cubemap/Cubemap_Sky_moon-512x512.png");

    if (cubeMapDay && cubeMapNight) {
        std::cout << "[STAGE-J] Day/Night cubemaps loaded successfully\n";
        std::cout << "[STAGE-J] Day cubemap ID=" << cubeMapDay << ", Night cubemap ID=" << cubeMapNight << "\n";

        // [STAGE-K] Initialize currentCubeMap to day (since isDay=true at start)
        currentCubeMap = cubeMapDay;
    } else {
        std::cout << "[ERROR] Failed to load day/night cubemaps\n";
    }

    std::cout << "[STAGE-J] Day/Night system initialized\n";
    std::cout << "  T  - Toggle auto time-of-day transition (currently "
              << (autoTimeTransition ? "ON" : "OFF") << ")\n";
    std::cout << "  N  - Instant flip between day and night\n";
    std::cout << "  F6 - Toggle skybox mode (DayNightBlend <-> LegacySingle)\n";
    std::cout << "========================================\n";

    CHECK_GL_ERROR("LoadAssets");
}


void NclglRenderer::UpdateScene(float msec) {
    if (!camera) {
        return;
    }

    Keyboard* kb = Window::GetKeyboard();

    // Handle all keyboard input (F1-F4, WASD, R, etc.)
    HandleKeyboardInput(msec);

    // Update FPS display
    UpdateFPSDisplay(msec);

    // Convert to seconds for physics/animation
    float deltaTime = msec * 0.001f;

    // ===== Split-screen toggle (numeric 9 preferred, 8 as fallback) =====
    if (kb) {
        static bool prevToggleKeyDown = false;
        bool currentToggleKeyDown = false;

        if (splitScreenToggleKey == KEYBOARD_9) {
            currentToggleKeyDown = kb->KeyDown(KEYBOARD_9);
        } else if (splitScreenToggleKey == KEYBOARD_8) {
            currentToggleKeyDown = kb->KeyDown(KEYBOARD_8);
        }

        if (currentToggleKeyDown && !prevToggleKeyDown) {
            splitScreenEnabled = !splitScreenEnabled;
            std::cout << "[DISPLAY] Split-screen "
                      << (splitScreenEnabled ? "ENABLED" : "DISABLED")
                      << " (toggle key=" << (splitScreenToggleKey == KEYBOARD_9 ? "9" : "8")
                      << ")" << std::endl;
        }

        prevToggleKeyDown = currentToggleKeyDown;
    }

    // ========== DEBUG: Snow-Only Mode (no early return, just freeze camera) ==========
    if (debugSnowOnlyMode) {
        // Freeze camera at fixed position for snow debugging
        camera->SetPosition(Vector3(0, 0, 10));
        camera->SetYaw(0.0f);
        camera->SetPitch(0.0f);
        viewMatrix = camera->BuildViewMatrix();

        // Update snow only
        UpdateSnow(deltaTime);

        static bool loggedOnce = false;
        if (!loggedOnce) {
            std::cout << "[DEBUG-SNOW] Snow-only mode: camera frozen, snow updating\n";
            loggedOnce = true;
        }
        // Don't return - let scene update continue for other systems
    } else {
        // Unity-style camera handled entirely by HandleCameraMovement
        // Camera::UpdateCamera is disabled to prevent dual camera updates
        viewMatrix = camera->BuildViewMatrix();
    }
    // ========== END DEBUG ==========

    // Rotate model animation
    rotation += msec * 0.01f;

    if (renderSphere) {
        // Sphere: gentle rotation + scale for better visibility
        modelMatrix = Matrix4::Scale(Vector3(1.5f, 1.5f, 1.5f)) *
                      Matrix4::Rotation(rotation * 0.5f, Vector3(0, 1, 0));
    } else {
        // Cube: multi-axis rotation
        modelMatrix = Matrix4::Rotation(rotation, Vector3(0, 1, 0)) *
                      Matrix4::Rotation(rotation * 0.7f, Vector3(1, 0, 0));
    }

    // ===== Secondary camera auto orbit around scene center (optional) =====
    if (secondaryCamera) {
        static float secondaryAngle = 0.0f;
        secondaryAngle += deltaTime * 0.1f; // Rotation speed (radians per second)

        const float radius = 20.0f;
        const float height = 15.0f;

        Vector3 center = waterSphereCenter;
        Vector3 pos = center + Vector3(
            radius * sin(secondaryAngle),
            height,
            radius * cos(secondaryAngle)
        );
        secondaryCamera->SetPosition(pos);
        secondaryCamera->SetPitch(-25.0f);
    }

    // [STAGE-J] Update time-of-day system
    UpdateTimeOfDay(deltaTime);

    // Update water system
    if (waterRenderer) {
        waterRenderer->Update(deltaTime);
    }
    if (buoyancy) {
        buoyancy->Update(deltaTime, waterRenderer ? waterRenderer->GetSettings().time : 0.0f);
    }

    // Update snow particles - in debug mode already updated above, in normal mode update here
    if (!debugSnowOnlyMode && geomMode == GeometryMode::WaterSphere && season == SeasonMode::Winter) {
        UpdateSnow(deltaTime);
    }

    // [STAGE-K] Simple orbit camera around island
    UpdateBoatOrbitCamera(deltaTime);

    // Build view matrix from updated camera
    viewMatrix = camera->BuildViewMatrix();
}

void NclglRenderer::RenderCubeWithCurrentShader() {
    Shader* activeShader = nullptr;

    // Select shader based on current mode
    switch (currentShadingMode) {
        case ShadingMode::VertexColor:
            activeShader = shader;
            break;
        case ShadingMode::Textured:
            activeShader = texturedShader;
            break;
        case ShadingMode::Lighting:
            activeShader = lightingShader;
            break;
    }

    if (!activeShader || !activeShader->LoadSuccess()) {
        return;
    }

    GLuint prog = activeShader->GetProgram();
    glUseProgram(prog);

    // Set common uniforms
    GLint locP = glGetUniformLocation(prog, "projMatrix");
    GLint locV = glGetUniformLocation(prog, "viewMatrix");
    GLint locM = glGetUniformLocation(prog, "modelMatrix");

    if (locP >= 0) glUniformMatrix4fv(locP, 1, GL_FALSE, (float*)&projMatrix);
    if (locV >= 0) glUniformMatrix4fv(locV, 1, GL_FALSE, (float*)&viewMatrix);
    if (locM >= 0) glUniformMatrix4fv(locM, 1, GL_FALSE, (float*)&modelMatrix);

    // Set mode-specific uniforms
    if (currentShadingMode == ShadingMode::Textured) {
        GLint locTex = glGetUniformLocation(prog, "u_Texture");
        GLint locUseTex = glGetUniformLocation(prog, "u_UseTexture");

        if (locTex >= 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, proceduralTexture);
            glUniform1i(locTex, 0);
        }
        if (locUseTex >= 0) {
            glUniform1i(locUseTex, useTexture ? 1 : 0);
        }
    }
    else if (currentShadingMode == ShadingMode::Lighting) {
        GLint locLightPos = glGetUniformLocation(prog, "u_LightPos");
        GLint locLightCol = glGetUniformLocation(prog, "u_LightColor");
        GLint locViewPos = glGetUniformLocation(prog, "u_ViewPos");
        GLint locShininess = glGetUniformLocation(prog, "u_Shininess");
        GLint locLightingEnabled = glGetUniformLocation(prog, "u_LightingEnabled");

        if (locLightPos >= 0) {
            glUniform3f(locLightPos, lightPosition.x, lightPosition.y, lightPosition.z);
        }
        if (locLightCol >= 0) {
            glUniform3f(locLightCol, lightColor.x, lightColor.y, lightColor.z);
        }
        if (locViewPos >= 0) {
            Vector3 camPos = camera->GetPosition();
            glUniform3f(locViewPos, camPos.x, camPos.y, camPos.z);
        }
        if (locShininess >= 0) {
            glUniform1f(locShininess, shininess);
        }
        if (locLightingEnabled >= 0) {
            glUniform1i(locLightingEnabled, lightingEnabled ? 1 : 0);
        }
    }

    // Draw the cube
    mesh->Draw();

    // Unbind texture if used
    if (currentShadingMode == ShadingMode::Textured) {
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    glUseProgram(0);
}

void NclglRenderer::RenderSphere() {
    if (!sphereMesh || !pbrShader || !pbrShader->LoadSuccess()) {
        return;
    }

    GLuint prog = pbrShader->GetProgram();
    glUseProgram(prog);

    // [FIX] Debug: ALWAYS print to verify shader is active (required for F5/F8 testing)
    GLint locUseIBL = glGetUniformLocation(prog, "uUseIBL");
    GLint locInvertGreen = glGetUniformLocation(prog, "uInvertGreen");
    std::cout << "[DBG] PBR prog=" << prog
              << " loc(uUseIBL)=" << locUseIBL
              << " loc(uInvertGreen)=" << locInvertGreen << "\n";

    // Set MVP uniforms
    GLint locP = glGetUniformLocation(prog, "projMatrix");
    GLint locV = glGetUniformLocation(prog, "viewMatrix");
    GLint locM = glGetUniformLocation(prog, "modelMatrix");

    if (locP >= 0) glUniformMatrix4fv(locP, 1, GL_FALSE, (float*)&projMatrix);
    if (locV >= 0) glUniformMatrix4fv(locV, 1, GL_FALSE, (float*)&viewMatrix);
    if (locM >= 0) glUniformMatrix4fv(locM, 1, GL_FALSE, (float*)&modelMatrix);

    // Set PBR textures
    GLint locAlbedo = glGetUniformLocation(prog, "uAlbedoTex");
    GLint locNormal = glGetUniformLocation(prog, "uNormalTex");
    GLint locMetal = glGetUniformLocation(prog, "uMetalTex");
    GLint locRough = glGetUniformLocation(prog, "uRoughTex");

    if (locAlbedo >= 0) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, pbrAlbedoTex);
        glUniform1i(locAlbedo, 0);
    }
    if (locNormal >= 0) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, pbrNormalTex);
        glUniform1i(locNormal, 1);
    }
    if (locMetal >= 0) {
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, pbrMetalTex);
        glUniform1i(locMetal, 2);
    }
    if (locRough >= 0) {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, pbrRoughTex);
        glUniform1i(locRough, 3);
    }

    // Set lighting uniforms
    GLint locCamPos = glGetUniformLocation(prog, "uCamPos");
    GLint locLightPos = glGetUniformLocation(prog, "uLightPos");
    GLint locLightColor = glGetUniformLocation(prog, "uLightColor");

    if (locCamPos >= 0) {
        Vector3 camPos = camera->GetPosition();
        glUniform3f(locCamPos, camPos.x, camPos.y, camPos.z);
    }
    if (locLightPos >= 0) {
        glUniform3f(locLightPos, lightPosition.x, lightPosition.y, lightPosition.z);
    }
    if (locLightColor >= 0) {
        glUniform3f(locLightColor, lightColor.x, lightColor.y, lightColor.z);
    }

    // Set toggle uniforms
    GLint locUseNormalMap = glGetUniformLocation(prog, "uUseNormalMap");
    GLint locUseGamma = glGetUniformLocation(prog, "uUseGamma");
    GLint locLightingEnabled = glGetUniformLocation(prog, "uLightingEnabled");

    if (locUseNormalMap >= 0) glUniform1i(locUseNormalMap, useNormalMap ? 1 : 0);
    if (locUseGamma >= 0) glUniform1i(locUseGamma, useGammaCorrection ? 1 : 0);
    if (locLightingEnabled >= 0) glUniform1i(locLightingEnabled, lightingEnabled ? 1 : 0);

    // Set PBR rendering parameters
    GLint locExposure = glGetUniformLocation(prog, "uExposure");
    GLint locToneMode = glGetUniformLocation(prog, "uToneMappingMode");
    GLint locAmbient = glGetUniformLocation(prog, "uAmbientStrength");
    GLint locLightIntensity = glGetUniformLocation(prog, "uLightIntensity");
    GLint locManualGamma = glGetUniformLocation(prog, "uManualGamma");

    if (locExposure >= 0) glUniform1f(locExposure, exposure);
    if (locToneMode >= 0) glUniform1i(locToneMode, toneMappingMode);
    if (locAmbient >= 0) glUniform1f(locAmbient, ambientStrength);
    if (locLightIntensity >= 0) glUniform1f(locLightIntensity, lightIntensity);
    if (locManualGamma >= 0) glUniform1i(locManualGamma, useManualGamma ? 1 : 0);

    // [FIX] Set uInvertGreen (int) - F8 toggle
    if (locInvertGreen >= 0) {
        glUniform1i(locInvertGreen, invertNormalGreen ? 1 : 0);
        std::cout << "[DBG] Set uInvertGreen = " << (invertNormalGreen ? 1 : 0) << "\n";
    }

    // [FIX] Set uUseIBL (int) - F5 toggle
    if (locUseIBL >= 0) {
        glUniform1i(locUseIBL, useIBL ? 1 : 0);
        std::cout << "[DBG] Set uUseIBL = " << (useIBL ? 1 : 0) << "\n";
    }

    // [FIX] ALWAYS bind IBL textures (units 10, 11, 12) to prevent driver optimization
    GLint locIrradiance = glGetUniformLocation(prog, "uIrradianceMap");
    GLint locPrefilter = glGetUniformLocation(prog, "uPrefilterMap");
    GLint locBRDF = glGetUniformLocation(prog, "uBRDFLUT");

    if (locIrradiance >= 0 && irradianceCube) {
        glActiveTexture(GL_TEXTURE10);
        glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceCube);
        glUniform1i(locIrradiance, 10);
    }
    if (locPrefilter >= 0 && prefilterCube) {
        glActiveTexture(GL_TEXTURE11);
        glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterCube);
        glUniform1i(locPrefilter, 11);
    }
    if (locBRDF >= 0 && brdfLUT) {
        glActiveTexture(GL_TEXTURE12);
        glBindTexture(GL_TEXTURE_2D, brdfLUT);
        glUniform1i(locBRDF, 12);
    }

    // Draw sphere
    sphereMesh->Draw();

    // Unbind textures
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, 0);

    glUseProgram(0);
}

// ============================================================================
// PBR UNIFORM SYNC - Call every frame to ensure shader state consistency
// ============================================================================

void NclglRenderer::SyncPBRUniforms() {
    if (!pbrShader || !pbrShader->LoadSuccess()) {
        return;
    }

    GLuint prog = pbrShader->GetProgram();
    glUseProgram(prog);

    // Sync IBL toggle
    GLint locUseIBL = glGetUniformLocation(prog, "uUseIBL");
    if (locUseIBL >= 0) {
        glUniform1i(locUseIBL, useIBL ? 1 : 0);
    }

    // Sync invert green toggle
    GLint locInvertGreen = glGetUniformLocation(prog, "uInvertGreen");
    if (locInvertGreen >= 0) {
        glUniform1i(locInvertGreen, invertNormalGreen ? 1 : 0);
    }

    // Bind IBL textures to fixed slots if IBL is enabled
    if (useIBL && irradianceCube && prefilterCube && brdfLUT) {
        GLint locIrradiance = glGetUniformLocation(prog, "uIrradianceMap");
        GLint locPrefilter = glGetUniformLocation(prog, "uPrefilterMap");
        GLint locBRDF = glGetUniformLocation(prog, "uBRDFLUT");

        if (locIrradiance >= 0) {
            glActiveTexture(GL_TEXTURE10);
            glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceCube);
            glUniform1i(locIrradiance, 10);
        }
        if (locPrefilter >= 0) {
            glActiveTexture(GL_TEXTURE11);
            glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterCube);
            glUniform1i(locPrefilter, 11);
        }
        if (locBRDF >= 0) {
            glActiveTexture(GL_TEXTURE12);
            glBindTexture(GL_TEXTURE_2D, brdfLUT);
            glUniform1i(locBRDF, 12);
        }
    }
}

void NclglRenderer::RenderScene() {
    // ========================================================================
    // STRICT 3-STAGE RENDERING PIPELINE
    // ========================================================================

    // Stage 0: Sync PBR uniforms every frame (ensures F5/F8 changes propagate)
    SyncPBRUniforms();

    // Stage 0b: Validate PBR textures (auto-fallback to Phong if missing)
    if (usePBR && renderSphere) {
        bool texturesValid = glIsTexture(pbrAlbedoTex) && glIsTexture(pbrNormalTex) &&
                             glIsTexture(pbrMetalTex) && glIsTexture(pbrRoughTex);
        if (!texturesValid) {
            std::cerr << "[PBR] Missing textures, falling back to Phong\n";
            usePBR = false;
        }
    }

    // Determine if post-processing is active (disabled in split-screen mode)
    const bool doPostProcess = !splitScreenEnabled && postProcessEnabled && postProcessFBOReady;

    // Query current framebuffer size
    const int fbWidth  = static_cast<int>(window.GetScreenSize().x);
    const int fbHeight = std::max(1, static_cast<int>(window.GetScreenSize().y));

    // Stage 1: BEGIN FRAME
    if (doPostProcess) {
        // Render to FBO (use BindFBO to avoid redundant binding)
        BindFBO(postProcessFBO);
    } else {
        // Render to default framebuffer
        BindFBO(0);
    }

    glViewport(0, 0, fbWidth, fbHeight);
    glClearColor(0.12f, 0.12f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Stage 2: RENDER 3D SCENE (NEVER render minimal triangle here)
    const bool fullPipelineReady = !useMinimalPipeline && shader && mesh;

    // ========== DEBUG: Snow-Only Mode (render snow without other geometry) ==========
    if (debugSnowOnlyMode) {
        // In debug mode: only render snow (no skybox, water, or island)
        InitSnowSystem();
        RenderSnow();

        static bool loggedOnce = false;
        if (!loggedOnce) {
            std::cout << "[DEBUG-SNOW] Rendering ONLY snow (no skybox, water, or island)\n";
            loggedOnce = true;
        }

        // Skip to end (no early return, but don't render normal scene)
        SwapBuffers();
        return;
    }
    // ========== END DEBUG (normal rendering continues below) ==========

    if (fullPipelineReady) {
        if (!splitScreenEnabled) {
            // ---------- Single-view path (original behaviour) ----------
            std::cout << "[RENDER_STAGE] Skybox\n";
            RenderSkybox();

            DrawCelestialBodies();

            std::cout << "[RENDER_STAGE] Scene (mode=" << GetGeometryModeName() << ")\n";
            switch (geomMode) {
                case GeometryMode::WaterSphere:
                    std::cout << "[RENDER_STAGE] Water (mode=WaterSphere)\n";
                    RenderWater();
                    InitIslandAssets();
                    DrawIslandOnWaterSphere(0.016f);
                    if (season == SeasonMode::Winter) {
                        InitSnowSystem();
                        RenderSnow();
                        DrawWinterSnow();
                    }
                    break;
                case GeometryMode::Helmet:
                    if (helmetMesh) {
                        RenderHelmet();
                    } else {
                        std::cerr << "[WARN] Helmet mesh not loaded, falling back to cube\n";
                        RenderCubeWithCurrentShader();
                    }
                    break;
                case GeometryMode::TestSphere:
                    RenderSphere();
                    break;
                case GeometryMode::Cube:
                default:
                    RenderCubeWithCurrentShader();
                    break;
            }

            if (showAxes) {
                RenderCoordinateAxes();
            }

            static bool reportPrinted = false;
            if (!reportPrinted && waterRenderer && islandAssetsLoaded) {
                std::cout << "=========================================\n";
                std::cout << "[REPORT] Island Boat + Water + TimeOfDay\n";
                std::cout << "=========================================\n";

                std::cout << "Section A: Camera (BoatOrbit)\n";
                std::cout << "  File: src/Renderer_NGL/NclglRenderer.cpp\n";
                std::cout << "  Functions: UpdateBoatOrbitCamera (auto orbit)\n";
                std::cout << "  Orbit radius/height derived from islandTopHeight (lazy init)\n";
                std::cout << "  Modes: Free-fly (manual WASD) vs BoatOrbit (useAutoCamera, key 3 toggle)\n\n";

                std::cout << "Section B: Island Layout\n";
                std::cout << "  File: src/Renderer_NGL/NclglRenderer.cpp\n";
                std::cout << "  Functions: InitIslandAssets, BuildIslandSceneGraph, DrawIslandOnWaterSphere\n";
                std::cout << "  Parts (Spring/Winter) = " << islandSpringParts.size() << " / " << islandWinterParts.size() << "\n";
                std::cout << "  All parts use fixed local transforms relative to islandRootMatrix; no per-part drift.\n";
                std::cout << "  Root bobbing amplitude = islandBobAmp, frequency = islandBobHz; tiltDeg = " << islandTiltDeg << "\n\n";

                std::cout << "Section C: Water / Foam\n";
                std::cout << "  Files: src/Renderer_NGL/WaterRenderer.cpp, assets/shaders/water_sphere.frag\n";
                std::cout << "  Uniforms: uBoatWorldPos (islandRootPosition), uFoamRadius, uFoamWidth, uFoamIntensity, uFoamDebug\n";
                std::cout << "  Defaults: foamRadius ~= 0.15 * waterRadius, foamWidth ~= 0.05 * waterRadius, foamIntensity ~= 0.7\n\n";

                std::cout << "Section D: Day/Night Cycle\n";
                std::cout << "  File: src/Renderer_NGL/NclglRenderer.cpp\n";
                std::cout << "  timeOfDay in [0,1): 0=sunrise (east), 0.25=noon, 0.5=sunset (west), 0.75=midnight\n";
                std::cout << "  SunDir = normalize(east * cos(theta) + up * sin(theta)), theta = 2*pi*timeOfDay\n";
                std::cout << "  lightHeight = SunDir.y, dayFactor = clamp(lightHeight*0.5+0.5, 0, 1), dayMask = smoothstep(0.1,0.6,dayFactor)\n";
                std::cout << "  sunIntensity ~ dayMask, moonIntensity ~ (1-dayMask)*0.7 for water and island lighting.\n\n";

                std::cout << "Section E: Quick Tuning Guide\n";
                std::cout << "  Camera: orbit radius (2.0*R), heightOffset (0.3*R), period (20s) in TrackPosition.\n";
                std::cout << "  Island: bob amplitude/frequency in islandBobAmp / islandBobHz; tilt in islandTiltDeg / islandTiltHz.\n";
                std::cout << "  Foam: radius/width/intensity via SetBoatFoamParams and shader uniforms uFoamRadius/uFoamWidth/uFoamIntensity.\n";
                std::cout << "  TimeOfDay: dayNightSpeed controls day length; smoothstep thresholds (0.1,0.6) control transition softness.\n\n";

                reportPrinted = true;
            }
        } else {
            // ---------- Split-screen path: no post-process, two cameras ----------
            const int halfWidth = fbWidth / 2;

            // Cache primary camera state
            Vector3 primaryPos   = camera->GetPosition();
            float   primaryYaw   = camera->GetYaw();
            float   primaryPitch = camera->GetPitch();

            // Left viewport: main camera
            glViewport(0, 0, halfWidth, fbHeight);
            std::cout << "[RENDER_STAGE] Split LEFT (main camera)\n";

            // Ensure camera/view matrix reflect primary camera state
            camera->SetPosition(primaryPos);
            camera->SetYaw(primaryYaw);
            camera->SetPitch(primaryPitch);
            viewMatrix = camera->BuildViewMatrix();

            RenderSkybox();
            DrawCelestialBodies();

            switch (geomMode) {
                case GeometryMode::WaterSphere:
                    RenderWater();
                    InitIslandAssets();
                    DrawIslandOnWaterSphere(0.016f);
                    if (season == SeasonMode::Winter) {
                        InitSnowSystem();
                        RenderSnow();
                        DrawWinterSnow();
                    }
                    break;
                case GeometryMode::Helmet:
                    if (helmetMesh) RenderHelmet();
                    else RenderCubeWithCurrentShader();
                    break;
                case GeometryMode::TestSphere:
                    RenderSphere();
                    break;
                case GeometryMode::Cube:
                default:
                    RenderCubeWithCurrentShader();
                    break;
            }

            if (showAxes) {
                RenderCoordinateAxes();
            }

            // Right viewport: secondary camera
            if (secondaryCamera) {
                glViewport(halfWidth, 0, fbWidth - halfWidth, fbHeight);
                std::cout << "[RENDER_STAGE] Split RIGHT (secondary camera)\n";

                // Temporarily drive main camera from secondary camera pose
                Vector3 secondaryPos   = secondaryCamera->GetPosition();
                float   secondaryYaw   = secondaryCamera->GetYaw();
                float   secondaryPitch = secondaryCamera->GetPitch();
                camera->SetPosition(secondaryPos);
                camera->SetYaw(secondaryYaw);
                camera->SetPitch(secondaryPitch);
                viewMatrix = camera->BuildViewMatrix();

                RenderSkybox();
                DrawCelestialBodies();

                switch (geomMode) {
                    case GeometryMode::WaterSphere:
                        RenderWater();
                        InitIslandAssets();
                        DrawIslandOnWaterSphere(0.016f);
                        if (season == SeasonMode::Winter) {
                            InitSnowSystem();
                            RenderSnow();
                            DrawWinterSnow();
                        }
                        break;
                    case GeometryMode::Helmet:
                        if (helmetMesh) RenderHelmet();
                        else RenderCubeWithCurrentShader();
                        break;
                    case GeometryMode::TestSphere:
                        RenderSphere();
                        break;
                    case GeometryMode::Cube:
                    default:
                        RenderCubeWithCurrentShader();
                        break;
                }

                if (showAxes) {
                    RenderCoordinateAxes();
                }

                // Restore primary camera state for subsequent operations
                camera->SetPosition(primaryPos);
                camera->SetYaw(primaryYaw);
                camera->SetPitch(primaryPitch);
                viewMatrix = camera->BuildViewMatrix();
            }

            // Restore full viewport before post-process / buffer swap
            glViewport(0, 0, fbWidth, fbHeight);
        }
    } else {
        std::cerr << "[WARN] Full pipeline not ready, falling back to minimal triangle\n";
        useMinimalPipeline = true;
        RenderMinimalTriangle();
    }

    // Stage 3: POST-PROCESSING (single-view only)
    if (!splitScreenEnabled && doPostProcess) {
        BindFBO(0);
        glViewport(0, 0, fbWidth, fbHeight);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // TODO: Fullscreen quad post-process
    }

    SwapBuffers();

    CHECK_GL_ERROR("RenderScene");
}

void NclglRenderer::InitMinimalTrianglePipeline() {
    if (!glGenVertexArrays || !glCreateProgram) {
        throw std::runtime_error("OpenGL function pointers not initialised for minimal pipeline.");
    }
    static const char* kMinimalVS = R"(#version 330 core
layout(location = 0) in vec2 inPos;
layout(location = 1) in vec3 inColor;
out vec3 vColor;
void main() {
    gl_Position = vec4(inPos, 0.0, 1.0);
    vColor = inColor;
}
)";
    static const char* kMinimalFS = R"(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(vColor, 1.0);
}
)";

    GLuint vs = CompileInlineShader(GL_VERTEX_SHADER, kMinimalVS, "MinimalTriangleVS");
    GLuint fs = CompileInlineShader(GL_FRAGMENT_SHADER, kMinimalFS, "MinimalTriangleFS");
    minimalProgram = LinkInlineProgram(vs, fs, "MinimalTriangleProgram");
    glDeleteShader(vs);
    glDeleteShader(fs);

    glGenVertexArrays(1, &minimalVAO);
    glGenBuffers(1, &minimalVBO);

    const std::array<float, 15> vertices = {
        -0.6f, -0.6f, 1.0f, 0.0f, 0.0f,
         0.6f, -0.6f, 0.0f, 1.0f, 0.0f,
         0.0f,  0.6f, 0.0f, 0.0f, 1.0f
    };

    glBindVertexArray(minimalVAO);
    glBindBuffer(GL_ARRAY_BUFFER, minimalVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);

    LabelGLObject(GL_VERTEX_ARRAY, minimalVAO, "MinimalTriangleVAO");
    LabelGLObject(GL_BUFFER, minimalVBO, "MinimalTriangleVBO");

    minimalPipelineReady = true;
    OGLRenderer::CheckAndLogGLErrors("NclglRenderer::InitMinimalTrianglePipeline");
}

void NclglRenderer::DestroyMinimalTrianglePipeline() {
    if (minimalVBO) {
        glDeleteBuffers(1, &minimalVBO);
        minimalVBO = 0;
    }
    if (minimalVAO) {
        glDeleteVertexArrays(1, &minimalVAO);
        minimalVAO = 0;
    }
    if (minimalProgram) {
        glDeleteProgram(minimalProgram);
        minimalProgram = 0;
    }
    minimalPipelineReady = false;
}

void NclglRenderer::RenderMinimalTriangle() {
    if (!minimalPipelineReady) {
        std::cerr << "[Renderer] Minimal pipeline requested but not initialised." << "\n";
        return;
    }
    glUseProgram(minimalProgram);
    glBindVertexArray(minimalVAO);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glUseProgram(0);
}

void NclglRenderer::PerformRenderSelfCheck() {
    std::cout << "[Renderer::SelfCheck] ------------------------------" << std::endl;
    const GLubyte* version = glGetString(GL_VERSION);
    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* vendor = glGetString(GL_VENDOR);
    const GLubyte* glsl = glGetString(GL_SHADING_LANGUAGE_VERSION);
    if (version) {
        std::cout << "[Renderer::SelfCheck] GL_VERSION            : " << version << std::endl;
    }
    if (renderer) {
        std::cout << "[Renderer::SelfCheck] GL_RENDERER           : " << renderer << std::endl;
    }
    if (vendor) {
        std::cout << "[Renderer::SelfCheck] GL_VENDOR             : " << vendor << std::endl;
    }
    if (glsl) {
        std::cout << "[Renderer::SelfCheck] GLSL_VERSION          : " << glsl << std::endl;
    }

    GLint major = 0, minor = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &major);
    glGetIntegerv(GL_MINOR_VERSION, &minor);
    std::cout << "[Renderer::SelfCheck] GL_VERSION_MAJOR/MINOR : " << major << "." << minor << std::endl;

    GLint numExtensions = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &numExtensions);
    std::cout << "[Renderer::SelfCheck] GL_NUM_EXTENSIONS      : " << numExtensions << std::endl;

    const bool hasIsProgram = glIsProgram != nullptr;
    const bool hasIsVertexArray = glIsVertexArray != nullptr;
    const bool hasIsBuffer = glIsBuffer != nullptr;

    std::cout << "[Renderer::SelfCheck] Minimal pipeline ready : " << (minimalPipelineReady ? "YES" : "NO")
              << ", program=" << minimalProgram << ", isProgram=" << (minimalProgram && hasIsProgram ? glIsProgram(minimalProgram) : 0) << std::endl;
    std::cout << "[Renderer::SelfCheck] Minimal VAO/ VBO       : "
              << (minimalVAO && hasIsVertexArray ? glIsVertexArray(minimalVAO) : 0) << " / "
              << (minimalVBO && hasIsBuffer ? glIsBuffer(minimalVBO) : 0) << std::endl;

    if (shader) {
        const GLuint prog = shader->GetProgram();
        const bool programValid = hasIsProgram ? (glIsProgram(prog) == GL_TRUE) : false;
        std::cout << "[Renderer::SelfCheck] Main shader program    : " << prog
                  << ", LoadSuccess=" << shader->LoadSuccess()
                  << ", glIsProgram=" << programValid << std::endl;
        if (programValid) {
            const GLint locProj = glGetUniformLocation(prog, "projMatrix");
            const GLint locView = glGetUniformLocation(prog, "viewMatrix");
            const GLint locModel = glGetUniformLocation(prog, "modelMatrix");
            std::cout << "[Renderer::SelfCheck] Uniform locations    : proj=" << locProj
                      << ", view=" << locView << ", model=" << locModel << std::endl;
        }
    }
    else {
        std::cout << "[Renderer::SelfCheck] Main shader program    : (null)" << std::endl;
    }

    if (mesh) {
        std::cout << "[Renderer::SelfCheck] Mesh pointer          : valid" << std::endl;
    }
    else {
        std::cout << "[Renderer::SelfCheck] Mesh pointer          : null" << std::endl;
    }

    GLint drawFBO = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
    std::cout << "[Renderer::SelfCheck] Draw framebuffer       : " << drawFBO << std::endl;

    GLint viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    std::cout << "[Renderer::SelfCheck] Viewport               : "
              << viewport[0] << ", " << viewport[1] << " -> " << viewport[2] << "x" << viewport[3] << std::endl;

    GLfloat clearColor[4] = {};
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
    std::cout << "[Renderer::SelfCheck] ClearColor             : "
              << clearColor[0] << ", " << clearColor[1] << ", " << clearColor[2] << ", " << clearColor[3] << std::endl;

    const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean cullFace = glIsEnabled(GL_CULL_FACE);
    std::cout << "[Renderer::SelfCheck] DepthTest/CullFace     : "
              << (depthTest ? "ON" : "OFF") << " / " << (cullFace ? "ON" : "OFF") << std::endl;

    OGLRenderer::CheckAndLogGLErrors("NclglRenderer::PerformRenderSelfCheck");
}


void NclglRenderer::InitializeAssets() {
    CompletePostContextInit();
}

void NclglRenderer::CompletePostContextInit() {
    std::cout << "[Renderer] Starting post-context initialization...\n";

    if (!pendingPostInit) {
        std::cout << "[Renderer] Already initialized, skipping.\n";
        return;
    }

    // 初始化备用渲染管线（最小三角形）
    if (!minimalPipelineReady) {
        try {
            std::cout << "[Renderer] Initializing minimal triangle pipeline...\n";
            if (!glGenVertexArrays || !glCreateProgram) {
                throw std::runtime_error("OpenGL function pointers not initialised for minimal pipeline.");
            }
            InitMinimalTrianglePipeline();
            std::cout << "[Renderer] Minimal triangle pipeline ready.\n";
        }
        catch (const std::exception& e) {
            std::cerr << "[Renderer] Minimal triangle pipeline creation failed: " << e.what() << "\n";
            minimalPipelineReady = false;
            useMinimalPipeline = true;
            pendingPostInit = false;  // 标记为已完成，即使失败
            return;
        }
    }

    // 加载主要资源（着色器、网格、相机等）
    try {
        std::cout << "[Renderer] Loading assets (shader, mesh, camera)...\n";
        LoadAssets();
        useMinimalPipeline = false;
        std::cout << "[Renderer] Assets loaded successfully.\n";
    }
    catch (const std::exception& e) {
        std::cerr << "[Renderer] LoadAssets() failed: " << e.what() << "\n";
        std::cerr << "[Renderer] Falling back to minimal triangle pipeline.\n";
        useMinimalPipeline = true;
    }

    pendingPostInit = false;

    // Initialize coordinate axes for visualization
    InitCoordinateAxes();

    // Create post-process FBO (optional, only if needed)
    CreatePostProcessFBO();

    // Initialize water system
    InitWaterSystem();

    std::cout << "[Renderer] Post-context initialization complete.\n";
    PerformRenderSelfCheck();
}

// ============================================================================
// POST-PROCESS FBO CREATION
// ============================================================================

void NclglRenderer::CreatePostProcessFBO() {
    std::cout << "[Post] Creating post-process FBO...\n";

    // Generate FBO and attachments
    glGenFramebuffers(1, &postProcessFBO);
    glGenTextures(1, &postProcessTexture);
    glGenRenderbuffers(1, &postProcessDepthRBO);

    // Bind FBO (use BindFBO)
    BindFBO(postProcessFBO);

    // Create color texture attachment
    glBindTexture(GL_TEXTURE_2D, postProcessTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, postProcessTexture, 0);

    // Create depth renderbuffer attachment
    glBindRenderbuffer(GL_RENDERBUFFER, postProcessDepthRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, postProcessDepthRBO);

    // Check FBO completeness
    GLenum fboStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (fboStatus == GL_FRAMEBUFFER_COMPLETE) {
        postProcessFBOReady = true;
        std::cout << "[Post] FBO created successfully (" << width << "x" << height << ")\n";
    } else {
        postProcessFBOReady = false;
        postProcessEnabled = false;  // Force disable post-processing
        std::cerr << "[Post] FBO incomplete (status=0x" << std::hex << fboStatus << std::dec
                  << "), disabling postprocess\n";
    }

    // Unbind FBO
    BindFBO(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    CHECK_GL_ERROR("CreatePostProcessFBO");
}

// ============================================================================
// ERROR CHECKING
// ============================================================================

void NclglRenderer::CheckGLError(const char* file, int line, const char* stage) {
    GLenum err;
    bool hasError = false;
    while ((err = glGetError()) != GL_NO_ERROR) {
        hasError = true;
        const char* errorStr = "UNKNOWN";
        switch (err) {
            case GL_INVALID_ENUM:                  errorStr = "INVALID_ENUM"; break;
            case GL_INVALID_VALUE:                 errorStr = "INVALID_VALUE"; break;
            case GL_INVALID_OPERATION:             errorStr = "INVALID_OPERATION"; break;
            case GL_STACK_OVERFLOW:                errorStr = "STACK_OVERFLOW"; break;
            case GL_STACK_UNDERFLOW:               errorStr = "STACK_UNDERFLOW"; break;
            case GL_OUT_OF_MEMORY:                 errorStr = "OUT_OF_MEMORY"; break;
            case GL_INVALID_FRAMEBUFFER_OPERATION: errorStr = "INVALID_FRAMEBUFFER_OPERATION"; break;
        }
        std::cerr << "[GL_ERROR] " << errorStr << " (0x" << std::hex << err << std::dec
                  << ") at " << file << ":" << line << " in " << stage << std::endl;
    }
}

// ============================================================================
// FBO BINDING DEDUPLICATION - Eliminate redundant FBO bindings
// ============================================================================

void NclglRenderer::BindFBO(GLuint fbo) {
    if (currentBoundFBO != fbo) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        currentBoundFBO = fbo;
    }
}

// [FIX] Overload to support explicit target parameter (for READ_FRAMEBUFFER, etc.)
void NclglRenderer::BindFBO(GLenum target, GLuint fbo) {
    static GLuint lastDraw = UINT_MAX;
    static GLuint lastRead = UINT_MAX;

    if (target == GL_FRAMEBUFFER || target == GL_DRAW_FRAMEBUFFER) {
        if (lastDraw != fbo) {
            glBindFramebuffer(target, fbo);
            lastDraw = fbo;
            currentBoundFBO = fbo;
            if (fbo == 0) lastRead = 0;
        }
    } else if (target == GL_READ_FRAMEBUFFER) {
        if (lastRead != fbo) {
            glBindFramebuffer(target, fbo);
            lastRead = fbo;
            if (fbo == 0) lastDraw = 0;
        }
    } else {
        glBindFramebuffer(target, fbo);
    }
}

// ============================================================================
// FPS DISPLAY
// ============================================================================

void NclglRenderer::UpdateFPSDisplay(float deltaTime) {
    fpsAccumulator += deltaTime;
    fpsFrameCount++;

    // Update FPS every 0.5 seconds
    if (fpsAccumulator >= 500.0f) {
        lastFPS = (fpsFrameCount * 1000.0f) / fpsAccumulator;

        if (showFpsInTitle) {
            std::ostringstream titleStream;
            titleStream << "CSC8502 | geom=" << GetGeometryModeName();
            if (geomMode == GeometryMode::WaterSphere) {
                titleStream << ", season=" << GetSeasonModeName();
            }
            titleStream << " | FPS: " << std::fixed << std::setprecision(1) << lastFPS
                       << " | Frame: " << std::setprecision(2) << (fpsAccumulator / fpsFrameCount) << "ms"
                       << " | [4]Geom [5]Season [F1]Wire [R]Reset";
            window.SetTitle(titleStream.str());
        }

        fpsAccumulator = 0.0f;
        fpsFrameCount = 0;
    }
}

// ============================================================================
// KEYBOARD INPUT HANDLING
// ============================================================================

void NclglRenderer::HandleKeyboardInput(float msec) {
    Keyboard* kb = Window::GetKeyboard();
    if (!kb) return;

    // F11: Toggle borderless fullscreen
    if (kb->KeyTriggered(KEYBOARD_F11)) {
        window.ToggleFullScreen();
    }

    // F1: Toggle wireframe mode
    if (kb->KeyTriggered(KEYBOARD_F1)) {
        wireframeMode = !wireframeMode;
        glPolygonMode(GL_FRONT_AND_BACK, wireframeMode ? GL_LINE : GL_FILL);
        std::cout << "[Input] Wireframe mode: " << (wireframeMode ? "ON" : "OFF") << std::endl;
        CHECK_GL_ERROR("Toggle wireframe");
    }

    // F2: Toggle depth test
    if (kb->KeyTriggered(KEYBOARD_F2)) {
        depthTestEnabled = !depthTestEnabled;
        if (depthTestEnabled) {
            glEnable(GL_DEPTH_TEST);
        } else {
            glDisable(GL_DEPTH_TEST);
            // When depth test is off, disable culling to see all faces
            glDisable(GL_CULL_FACE);
        }
        std::cout << "[Input] Depth test: " << (depthTestEnabled ? "ON" : "OFF");
        if (!depthTestEnabled) {
            std::cout << " (culling also disabled for visibility)";
        }
        std::cout << std::endl;
        CHECK_GL_ERROR("Toggle depth test");
    }

    // F3: Cycle cull face mode (off -> back -> front -> off)
    if (kb->KeyTriggered(KEYBOARD_F3)) {
        cullFaceMode = (cullFaceMode + 1) % 3;

        switch (cullFaceMode) {
            case 0:  // Off
                glDisable(GL_CULL_FACE);
                std::cout << "[Input] Face culling: OFF" << std::endl;
                break;
            case 1:  // Back face culling (normal)
                glEnable(GL_CULL_FACE);
                glCullFace(GL_BACK);
                glFrontFace(GL_CCW);  // Counter-clockwise is front
                std::cout << "[Input] Face culling: BACK (CCW=front)" << std::endl;
                break;
            case 2:  // Front face culling
                glEnable(GL_CULL_FACE);
                glCullFace(GL_FRONT);
                glFrontFace(GL_CCW);
                std::cout << "[Input] Face culling: FRONT (CCW=front, showing back faces)" << std::endl;
                break;
        }
        CHECK_GL_ERROR("Toggle cull face");
    }

    // F4: Toggle FPS display in title
    if (kb->KeyTriggered(KEYBOARD_F4)) {
        showFpsInTitle = !showFpsInTitle;
        if (!showFpsInTitle) {
            window.SetTitle("CSC8502 Blue Cube");
        }
        std::cout << "[Input] FPS overlay in title: " << (showFpsInTitle ? "ON" : "OFF") << std::endl;
    }

    // ============================================================================
    // EDGE-TRIGGERED INPUT WITH DEBOUNCING FOR F5/F6/F7/F8
    // ============================================================================

    // Update debounce timer
    if (keyDebounceTimer > 0.0f) {
        keyDebounceTimer -= msec * 0.001f;  // Convert msec to seconds
    }

    // Only process key changes if debounce timer expired
    if (keyDebounceTimer <= 0.0f) {
        // F5: Toggle IBL (edge-triggered)
        bool currentF5 = kb->KeyDown(KEYBOARD_F5);
        if (currentF5 && !prevKeyStateF5) {
            useIBL = !useIBL;
            std::cout << "[KEY] F5 useIBL=" << (useIBL ? "ON" : "OFF") << "\n";
            keyDebounceTimer = KEY_DEBOUNCE_TIME;
        }
        prevKeyStateF5 = currentF5;

        // [STAGE-J] F6: Toggle Skybox Mode (edge-triggered)
        bool currentF6 = kb->KeyDown(KEYBOARD_F6);
        if (currentF6 && !prevKeyStateF6) {
            if (skyboxMode == SkyboxMode::LegacySingle) {
                skyboxMode = SkyboxMode::DayNightBlend;
                std::cout << "[SKY] SkyboxMode = DayNightBlend (new day/night)" << std::endl;
            } else {
                skyboxMode = SkyboxMode::LegacySingle;
                std::cout << "[SKY] SkyboxMode = LegacySingle" << std::endl;
            }
            keyDebounceTimer = KEY_DEBOUNCE_TIME;
        }
        prevKeyStateF6 = currentF6;

        // F7: Toggle Skybox Source (edge-triggered)
        bool currentF7 = kb->KeyDown(KEYBOARD_F7);
        if (currentF7 && !prevKeyStateF7) {
            skyUseSixFace = !skyUseSixFace;
            std::cout << "[KEY] F7 skyUseSixFace=" << (skyUseSixFace ? "ON (six-face)" : "OFF (IBL envCubeMap)") << "\n";
            keyDebounceTimer = KEY_DEBOUNCE_TIME;
        }
        prevKeyStateF7 = currentF7;

        // F8: Toggle Normal Green Invert (edge-triggered) - replaces Shift+N
        bool currentF8 = kb->KeyDown(KEYBOARD_F8);
        if (currentF8 && !prevKeyStateF8) {
            invertNormalGreen = !invertNormalGreen;
            std::cout << "[KEY] F8 invertGreen=" << (invertNormalGreen ? "ON (DX mode)" : "OFF (OpenGL mode)") << "\n";
            keyDebounceTimer = KEY_DEBOUNCE_TIME;
        }
        prevKeyStateF8 = currentF8;

        // [STAGE-I] F9: Toggle magenta snow debug quad
        bool currentF9 = kb->KeyDown(KEYBOARD_F9);
        if (currentF9 && !prevKeyStateF9) {
            showSnowDebugQuad = !showSnowDebugQuad;
            std::cout << "[SNOW] showSnowDebugQuad = "
                      << (showSnowDebugQuad ? "ON" : "OFF") << std::endl;
            keyDebounceTimer = KEY_DEBOUNCE_TIME;
        }
        prevKeyStateF9 = currentF9;

        // [STAGE-I] F10: Toggle water sphere no-cull mode
        if (kb->KeyTriggered(KEYBOARD_F10)) {
            waterSphereNoCull = !waterSphereNoCull;
            std::cout << "[WATER] waterSphereNoCull = "
                      << (waterSphereNoCull ? "ON (no culling)" : "OFF (use global culling)")
                      << std::endl;
        }

        // 4: Cycle Geometry Mode (edge-triggered)
        bool current4 = kb->KeyDown(KEYBOARD_4);
        if (current4 && !prevKeyState4) {
            // Cycle to next mode
            geomMode = static_cast<GeometryMode>((static_cast<int>(geomMode) + 1) % static_cast<int>(GeometryMode::Count));
            std::cout << "[STATE] geomMode switched to " << GetGeometryModeName() << "\n";
            keyDebounceTimer = KEY_DEBOUNCE_TIME;
        }
        prevKeyState4 = current4;

        // 5: Toggle Season Mode (edge-triggered, WaterSphere only)
        bool current5 = kb->KeyDown(KEYBOARD_5);
        if (current5 && !prevKeyState5) {
            // Toggle between Spring and Winter
            season = (season == SeasonMode::Spring) ? SeasonMode::Winter : SeasonMode::Spring;
            std::cout << "[STATE] season switched to " << GetSeasonModeName() << "\n";
            // Rebuild island scene graph to use new season's meshes
            if (geomMode == GeometryMode::WaterSphere && islandAssetsLoaded) {
                BuildIslandSceneGraph();
            }
            keyDebounceTimer = KEY_DEBOUNCE_TIME;
        }
        prevKeyState5 = current5;
    }

    // R: Reset camera
    if (kb->KeyTriggered(KEYBOARD_R)) {
        ResetCamera();
        std::cout << "[Input] Camera reset to default position" << std::endl;
    }

    // 0: Toggle coordinate axes display
    if (kb->KeyTriggered(KEYBOARD_0)) {
        showAxes = !showAxes;
        std::cout << "[STATE] showAxes = " << (showAxes ? "ON" : "OFF") << std::endl;
    }

    // 1/2/3: Switch shading mode
    if (kb->KeyTriggered(KEYBOARD_1)) {
        currentShadingMode = ShadingMode::VertexColor;
        std::cout << "[Shading] Mode: VERTEX COLOR\n";
    }
    if (kb->KeyTriggered(KEYBOARD_2)) {
        currentShadingMode = ShadingMode::Textured;
        std::cout << "[Shading] Mode: TEXTURED\n";
    }
    // [STAGE-K] 3: Toggle Auto Camera (repurposed from shading mode)
    if (kb->KeyTriggered(KEYBOARD_3)) {
        useAutoCamera = !useAutoCamera;

        if (!useAutoCamera) {
            // SWITCH TO MANUAL: current auto camera state is already in camera
            std::cout << "[CAMERA] Switched to MANUAL mode (WASD to control)\n";
        } else {
            std::cout << "[CAMERA] Switched to AUTO ORBIT mode\n";
        }
        std::cout << "[CAMERA] Auto = " << (useAutoCamera ? "ON" : "OFF") << std::endl;
    }

    // L: Toggle lighting on/off
    if (kb->KeyTriggered(KEYBOARD_L)) {
        lightingEnabled = !lightingEnabled;
        std::cout << "[Lighting] Enabled: " << (lightingEnabled ? "ON" : "OFF") << "\n";
    }

    // [ and ]: Adjust shininess (using VK codes since NCLGL doesn't define bracket keys)
    if (kb->KeyHeld((KeyboardKeys)VK_OEM_4)) {  // '[' key
        shininess = std::max(1.0f, shininess - msec * 0.05f);
        std::cout << "[Lighting] Shininess: " << shininess << "\n";
    }
    if (kb->KeyHeld((KeyboardKeys)VK_OEM_6)) {  // ']' key
        shininess = std::min(256.0f, shininess + msec * 0.05f);
        std::cout << "[Lighting] Shininess: " << shininess << "\n";
    }

    // [STAGE-J] T: Toggle auto time-of-day transition
    if (kb->KeyTriggered(KEYBOARD_T)) {
        autoTimeTransition = !autoTimeTransition;
        std::cout << "[TIME] autoTimeTransition = "
                  << (autoTimeTransition ? "ON" : "OFF") << std::endl;
    }

    // Y: Toggle texture wrap mode
    if (kb->KeyTriggered(KEYBOARD_Y)) {
        textureWrapMode = (textureWrapMode + 1) % 2;
        GLenum wrapMode = (textureWrapMode == 0) ? GL_REPEAT : GL_CLAMP_TO_EDGE;

        glBindTexture(GL_TEXTURE_2D, proceduralTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
        glBindTexture(GL_TEXTURE_2D, 0);

        std::cout << "[Texture] Wrap: " << (textureWrapMode == 0 ? "REPEAT" : "CLAMP") << "\n";
    }

    // P: Toggle post-processing
    if (kb->KeyTriggered(KEYBOARD_P)) {
        postProcessEnabled = !postProcessEnabled;
        std::cout << "[PostProcess] Enabled: " << (postProcessEnabled ? "ON" : "OFF") << "\n";
        if (postProcessEnabled) {
            postProcessMode = (postProcessMode + 1) % 3;
            const char* modes[] = {"NONE", "GRAYSCALE", "INVERT"};
            std::cout << "[PostProcess] Mode: " << modes[postProcessMode] << "\n";
        }
    }

    // 4: Toggle Cube/Sphere
    if (kb->KeyTriggered(KEYBOARD_4)) {
        renderSphere = !renderSphere;
        renderHelmet = false;  // Ensure helmet is off when switching to sphere/cube
        std::cout << "[Geometry] Mode: " << (renderSphere ? "SPHERE" : "CUBE") << "\n";
    }

    // 5: Toggle DamagedHelmet
    if (kb->KeyTriggered(KEYBOARD_5)) {
        renderHelmet = !renderHelmet;
        if (renderHelmet) {
            if (!helmetMesh) {
                LoadDamagedHelmet();
            }
            std::cout << "[Geometry] Mode: DAMAGED HELMET\n";
        } else {
            std::cout << "[Geometry] Mode: " << (renderSphere ? "SPHERE" : "CUBE") << "\n";
        }
    }

    // M: Toggle Phong/PBR
    if (kb->KeyTriggered(KEYBOARD_M)) {
        usePBR = !usePBR;
        std::cout << "[Shading] Mode: " << (usePBR ? "PBR" : "PHONG") << "\n";
    }

    // N: Instant day/night flip (Stage J) or toggle normal mapping (Ctrl+N)
    // Shift+N: Toggle normal visualization (debug)
    if (kb->KeyTriggered(KEYBOARD_N)) {
        if (kb->KeyDown(KEYBOARD_SHIFT)) {
            // Shift+N: Toggle normal visualization
            showNormals = !showNormals;
            std::cout << "[STATE] showNormals = " << (showNormals ? "ON" : "OFF") << std::endl;
        } else if (kb->KeyDown(KEYBOARD_CONTROL)) {
            // Ctrl+N: Toggle normal mapping
            useNormalMap = !useNormalMap;
            std::cout << "[NormalMap] " << (useNormalMap ? "ENABLED" : "DISABLED") << "\n";
        } else {
            // [STAGE-J] N only: Instant flip between day and night
            timeOfDay = (timeOfDay < 0.5f) ? 1.0f : 0.0f;
            std::cout << "[TIME] timeOfDay set to "
                      << (timeOfDay < 0.5f ? "DAY" : "NIGHT") << std::endl;
        }
    }

    // G: Toggle gamma correction
    if (kb->KeyTriggered(KEYBOARD_G)) {
        useGammaCorrection = !useGammaCorrection;
        std::cout << "[Gamma] " << (useGammaCorrection ? "ENABLED" : "DISABLED") << "\n";
    }

    // ========================================================================
    // PBR LIGHTING & EXPOSURE CONTROLS
    // ========================================================================

    // I/J/K/L: Move light in XZ plane
    float lightSpeed = msec * 0.002f;
    if (kb->KeyDown(KEYBOARD_I)) {
        lightPosition.z -= lightSpeed;
        std::cout << "[Light] pos=(" << lightPosition.x << "," << lightPosition.y << "," << lightPosition.z << ")\n";
    }
    if (kb->KeyDown(KEYBOARD_K)) {
        lightPosition.z += lightSpeed;
        std::cout << "[Light] pos=(" << lightPosition.x << "," << lightPosition.y << "," << lightPosition.z << ")\n";
    }
    if (kb->KeyDown(KEYBOARD_J)) {
        lightPosition.x -= lightSpeed;
        std::cout << "[Light] pos=(" << lightPosition.x << "," << lightPosition.y << "," << lightPosition.z << ")\n";
    }
    if (kb->KeyDown(KEYBOARD_L)) {
        lightPosition.x += lightSpeed;
        std::cout << "[Light] pos=(" << lightPosition.x << "," << lightPosition.y << "," << lightPosition.z << ")\n";
    }

    // U/O: Move light up/down
    if (kb->KeyDown(KEYBOARD_U)) {
        lightPosition.y += lightSpeed;
        std::cout << "[Light] pos=(" << lightPosition.x << "," << lightPosition.y << "," << lightPosition.z << ")\n";
    }
    if (kb->KeyDown(KEYBOARD_O)) {
        lightPosition.y -= lightSpeed;
        std::cout << "[Light] pos=(" << lightPosition.x << "," << lightPosition.y << "," << lightPosition.z << ")\n";
    }

    // ,/. : Adjust light intensity
    if (kb->KeyTriggered(KEYBOARD_COMMA)) {
        lightIntensity = std::max(1.0f, lightIntensity - 1.0f);
        std::cout << "[Light] intensity=" << lightIntensity << "\n";
    }
    if (kb->KeyTriggered(KEYBOARD_PERIOD)) {
        lightIntensity = std::min(50.0f, lightIntensity + 1.0f);
        std::cout << "[Light] intensity=" << lightIntensity << "\n";
    }

    // Numpad 7/8 : Adjust ambient strength
    if (kb->KeyTriggered(KEYBOARD_NUMPAD7)) {
        ambientStrength = std::max(0.0f, ambientStrength - 0.02f);
        std::cout << "[Ambient] strength=" << ambientStrength << "\n";
    }
    if (kb->KeyTriggered(KEYBOARD_NUMPAD8)) {
        ambientStrength = std::min(0.5f, ambientStrength + 0.02f);
        std::cout << "[Ambient] strength=" << ambientStrength << "\n";
    }

    // -/+ : Adjust exposure
    if (kb->KeyTriggered(KEYBOARD_MINUS)) {
        exposure = std::max(0.1f, exposure - 0.2f);
        std::cout << "[Tone] exposure=" << exposure << "\n";
    }
    if (kb->KeyTriggered(KEYBOARD_PLUS)) {
        exposure = std::min(5.0f, exposure + 0.2f);
        std::cout << "[Tone] exposure=" << exposure << "\n";
    }

    // Numpad 9 : Toggle tone mapping mode
    if (kb->KeyTriggered(KEYBOARD_NUMPAD9)) {
        toneMappingMode = (toneMappingMode + 1) % 2;
        std::cout << "[Tone] mode=" << (toneMappingMode == 0 ? "Reinhard" : "ACES") << "\n";
    }

    // Shift+N: Toggle normal green channel inversion
    if (kb->KeyTriggered(KEYBOARD_N) && kb->KeyDown(KEYBOARD_SHIFT)) {
        invertNormalGreen = !invertNormalGreen;
        std::cout << "[Normal] invertGreen=" << (invertNormalGreen ? "ON (DX mode)" : "OFF (OpenGL mode)") << "\n";
    }

    // ========================================================================
    // WATER SYSTEM CONTROLS
    // ========================================================================

    // H: Toggle water wireframe mode
    if (kb->KeyTriggered(KEYBOARD_H)) {
        waterWireframe = !waterWireframe;
        std::cout << "[WATER] Wireframe: " << (waterWireframe ? "ON" : "OFF") << "\n";
    }

    // Shift+H: Toggle water debug flat shading
    if (kb->KeyTriggered(KEYBOARD_H) && kb->KeyDown(KEYBOARD_SHIFT)) {
        waterDebugFlat = !waterDebugFlat;
        std::cout << "[WATER] Debug flat shading: " << (waterDebugFlat ? "ON" : "OFF") << "\n";
    }

    // Shift+W: Toggle water rendering
    if (kb->KeyTriggered(KEYBOARD_W) && kb->KeyDown(KEYBOARD_SHIFT)) {
        showWater = !showWater;
        std::cout << "[WATER] Rendering: " << (showWater ? "ON" : "OFF") << "\n";
    }

    // U/O: Adjust water wave amplitude
    if (waterRenderer && buoyancy) {
        if (kb->KeyTriggered(KEYBOARD_U)) {
            buoyancy->GetWave1().amplitude = std::max(0.0f, buoyancy->GetWave1().amplitude - 0.005f);
            std::cout << "[BUOY] Wave1 amplitude=" << buoyancy->GetWave1().amplitude << "\n";
        }
        if (kb->KeyTriggered(KEYBOARD_O)) {
            buoyancy->GetWave1().amplitude = std::min(0.1f, buoyancy->GetWave1().amplitude + 0.005f);
            std::cout << "[BUOY] Wave1 amplitude=" << buoyancy->GetWave1().amplitude << "\n";
        }
    }

    // Handle camera movement
    HandleCameraMovement(msec);
}

// ============================================================================
// CAMERA CONTROL
// ============================================================================

void NclglRenderer::HandleCameraMovement(float msec) {
    if (!camera) return;

    // In auto camera mode, manual camera controls are disabled.
    // The camera is driven exclusively by UpdateBoatOrbitCamera.
    if (useAutoCamera) {
        return;
    }

    Keyboard* kb = Window::GetKeyboard();
    Mouse* mouse = Window::GetMouse();
    if (!kb) return;

    // Convert to seconds
    float dt = msec * 0.001f;
    if (dt <= 0.0f || dt > 0.1f) return;  // Sanity check: reject invalid or huge dt

    // ========== Mouse Rotation (Unity-style) ==========
    if (mouse) {
        Vector2 mouseDelta = mouse->GetRelativePosition();
        camYaw   -= mouseDelta.x * mouseSensitivity;
        camPitch -= mouseDelta.y * mouseSensitivity;

        // Clamp pitch to [-89, 89] degrees
        if (camPitch > 89.0f) camPitch = 89.0f;
        if (camPitch < -89.0f) camPitch = -89.0f;
    }

    // ========== Calculate Direction Vectors (World Space) ==========
    const float PI = 3.14159265359f;
    float yawRad   = camYaw * PI / 180.0f;
    float pitchRad = camPitch * PI / 180.0f;

    // Forward vector (OpenGL: -Z is forward, but we adjust for yaw/pitch)
    Vector3 forward(
        cosf(pitchRad) * sinf(yawRad),   // X
        sinf(pitchRad),                   // Y
        cosf(pitchRad) * cosf(yawRad)    // Z
    );
    forward.Normalise();

    // Right vector (perpendicular to forward on XZ plane)
    Vector3 right(
        sinf(yawRad - PI / 2.0f),  // X
        0.0f,                       // Y (stay on horizontal plane)
        cosf(yawRad - PI / 2.0f)   // Z
    );
    right.Normalise();

    // World up vector
    Vector3 up(0, 1, 0);

    // ========== Keyboard Movement (Unity-style) ==========
    // Determine speed based on modifiers
    float speed = moveSpeed;
    if (kb->KeyDown(KEYBOARD_SHIFT)) {
        speed = moveSpeedFast;
    }
    else if (kb->KeyDown(KEYBOARD_CONTROL)) {
        speed = moveSpeedSlow;
    }

    // Accumulate movement direction
    Vector3 moveDir(0, 0, 0);

    if (kb->KeyDown(KEYBOARD_W)) moveDir = moveDir + forward;
    if (kb->KeyDown(KEYBOARD_S)) moveDir = moveDir - forward;
    if (kb->KeyDown(KEYBOARD_D)) moveDir = moveDir + right;
    if (kb->KeyDown(KEYBOARD_A)) moveDir = moveDir - right;
    // [STAGE-H] Move up with X instead of Space
    if (kb->KeyDown(KEYBOARD_X)) moveDir = moveDir + up;      // X for up
    if (kb->KeyDown(KEYBOARD_C)) moveDir = moveDir - up;      // C for down

    // If there's any movement, normalize and apply
    if (moveDir.Length() > 0.0f) {
        moveDir.Normalise();
        camPos = camPos + (moveDir * speed * dt);
    }

    // ========== Arrow Keys for Rotation (Optional) ==========
    const float keyRotateSpeed = 60.0f;  // Degrees per second
    if (kb->KeyDown(KEYBOARD_LEFT)) {
        camYaw += keyRotateSpeed * dt;
    }
    if (kb->KeyDown(KEYBOARD_RIGHT)) {
        camYaw -= keyRotateSpeed * dt;
    }
    if (kb->KeyDown(KEYBOARD_UP)) {
        camPitch += keyRotateSpeed * dt;
        if (camPitch > 89.0f) camPitch = 89.0f;
    }
    if (kb->KeyDown(KEYBOARD_DOWN)) {
        camPitch -= keyRotateSpeed * dt;
        if (camPitch < -89.0f) camPitch = -89.0f;
    }

    // ========== Update Camera (Single Source of Truth) ==========
    camera->SetPosition(camPos);
    camera->SetYaw(camYaw);
    camera->SetPitch(camPitch);

    // Debug logging (optional, can be disabled)
    static int camFrame = 0;
    camFrame++;
    if (camFrame % 240 == 0) {  // Every 240 frames (~4 seconds at 60fps)
        Vector3 p = camera->GetPosition();
        std::cout << "[CAM] frame=" << camFrame
                  << " pos=(" << p.x << "," << p.y << "," << p.z << ")"
                  << " yaw=" << camera->GetYaw()
                  << " pitch=" << camera->GetPitch()
                  << std::endl;
    }
}

void NclglRenderer::ResetCamera() {
    camPos = Vector3(0, 0, 10);
    camYaw = 0.0f;
    camPitch = 0.0f;

    if (camera) {
        camera->SetPosition(camPos);
        camera->SetYaw(camYaw);
        camera->SetPitch(camPitch);
    }

    std::cout << "[INFO] Camera reset to default position\n";
}

// ============================================================================
// COORDINATE AXES RENDERING
// ============================================================================

void NclglRenderer::InitCoordinateAxes() {
    if (axesReady) return;

    std::cout << "[Axes] Initializing coordinate axes...\n";

    // Vertex data: position (3 floats) + color (4 floats RGBA) for each vertex
    // X-axis: Red, Y-axis: Green, Z-axis: Blue
    float axesData[] = {
        // X-axis (red)
        0.0f, 0.0f, 0.0f,  1.0f, 0.0f, 0.0f, 1.0f,
        5.0f, 0.0f, 0.0f,  1.0f, 0.0f, 0.0f, 1.0f,
        // Y-axis (green)
        0.0f, 0.0f, 0.0f,  0.0f, 1.0f, 0.0f, 1.0f,
        0.0f, 5.0f, 0.0f,  0.0f, 1.0f, 0.0f, 1.0f,
        // Z-axis (blue)
        0.0f, 0.0f, 0.0f,  0.0f, 0.0f, 1.0f, 1.0f,
        0.0f, 0.0f, 5.0f,  0.0f, 0.0f, 1.0f, 1.0f,
    };

    glGenVertexArrays(1, &axesVAO);
    glGenBuffers(1, &axesVBO);

    glBindVertexArray(axesVAO);
    glBindBuffer(GL_ARRAY_BUFFER, axesVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(axesData), axesData, GL_STATIC_DRAW);

    // Position attribute (vec3)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // Color attribute (vec4 RGBA to match BasicShader)
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);  // Unbind buffer as well

    // Reuse the existing VertexColor shader (already loaded in LoadAssets)
    // The axes VAO uses location 0 for position (vec3) and location 1 for color (vec4),
    // which matches VertexColorVert.glsl layout
    axesShader = shader;  // Point to existing VertexColor shader, don't allocate new one

    if (!axesShader || !axesShader->LoadSuccess()) {
        std::cout << "[Axes] Error: VertexColor shader not available for axes\n";
        axesReady = false;
        glDeleteVertexArrays(1, &axesVAO);
        glDeleteBuffers(1, &axesVBO);
        axesVAO = 0;
        axesVBO = 0;
        axesShader = nullptr;
        return;
    }

    axesReady = true;
    std::cout << "[Axes] Coordinate axes initialized successfully (using VertexColor shader)\n";
    CHECK_GL_ERROR("Init coordinate axes");
}

void NclglRenderer::DestroyCoordinateAxes() {
    if (axesVAO) {
        glDeleteVertexArrays(1, &axesVAO);
        axesVAO = 0;
    }
    if (axesVBO) {
        glDeleteBuffers(1, &axesVBO);
        axesVBO = 0;
    }
    axesReady = false;
}

void NclglRenderer::RenderCoordinateAxes() {
    if (!axesReady || !axesShader || axesVAO == 0) return;

    // Save current state
    GLint oldProgram;
    glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);

    // OpenGL Core 3.3+ only guarantees line width of 1.0
    // Don't call glLineWidth to avoid GL_INVALID_VALUE on restrictive drivers
    // Lines will render at default width (1.0)

    // Use shader and set uniforms
    BindShader(axesShader);
    glUniformMatrix4fv(glGetUniformLocation(axesShader->GetProgram(), "projMatrix"), 1, false, (float*)&projMatrix);
    glUniformMatrix4fv(glGetUniformLocation(axesShader->GetProgram(), "viewMatrix"), 1, false, (float*)&viewMatrix);

    Matrix4 axesModel;  // Identity matrix at origin
    glUniformMatrix4fv(glGetUniformLocation(axesShader->GetProgram(), "modelMatrix"), 1, false, (float*)&axesModel);

    // Draw axes
    glBindVertexArray(axesVAO);
    glDrawArrays(GL_LINES, 0, 6);  // 3 axes * 2 vertices each
    glBindVertexArray(0);

    // Restore previous program (if we want to be extra safe)
    if (oldProgram) {
        glUseProgram(oldProgram);
    }

    CHECK_GL_ERROR("Render coordinate axes");
}

// ============================================================================
// IBL SYSTEM IMPLEMENTATION
// ============================================================================

void NclglRenderer::LoadHDRToTexture2D(const std::string& path) {
    std::cout << "[IBL] Loading HDR: " << path << "\n";

    stbi_set_flip_vertically_on_load(true);
    int width, height, nrComponents;
    float* data = stbi_loadf(path.c_str(), &width, &height, &nrComponents, 0);

    if (!data) {
        // [修改] 添加 stbi_failure_reason() 详细日志
        std::cerr << "[CRITICAL_ERROR] HDR Load Failed: " << path << "\n";
        std::cerr << "  STB Failure Reason: " << (stbi_failure_reason() ? stbi_failure_reason() : "Reason not available") << "\n";

        std::cout << "[WARN] HDR not found (see critical error above), using ambient only\n";
        useIBL = false;
        showSkybox = false;
        return;
    }

    std::cout << "[IBL] HDR loaded: " << width << "x" << height << " (" << nrComponents << " channels)\n";

    glGenTextures(1, &envEquirectTex);
    glBindTexture(GL_TEXTURE_2D, envEquirectTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, width, height, 0, GL_RGB, GL_FLOAT, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(data);
    CHECK_GL_ERROR("LoadHDRToTexture2D");
}

void NclglRenderer::CreateCaptureFBO() {
    glGenFramebuffers(1, &captureFBO);
    glGenRenderbuffers(1, &captureRBO);

    BindFBO(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 512, 512);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, captureRBO);

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        std::cout << "[ERROR] Capture FBO incomplete: 0x" << std::hex << status << std::dec << "\n";
    }

    BindFBO(GL_FRAMEBUFFER, 0);
    CHECK_GL_ERROR("CreateCaptureFBO");
}

void NclglRenderer::CaptureToCubemap(Shader* shader, GLuint targetCubemap, int resolution, bool generateMips) {
    if (!shader || !shader->LoadSuccess()) {
        std::cout << "[ERROR] Invalid shader for cubemap capture\n";
        return;
    }

    if (!unitCube) {
        std::cerr << "[IBL] CRITICAL: unitCube not available for cubemap capture\n";
        return;
    }

    // Setup FBO and RBO (use BindFBO to avoid redundant bindings)
    BindFBO(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, resolution, resolution);

    // Set viewport
    glViewport(0, 0, resolution, resolution);

    // Bind shader and set projection matrix
    BindShader(shader);
    GLuint prog = shader->GetProgram();
    glUniformMatrix4fv(glGetUniformLocation(prog, "projection"), 1, false, (float*)&captureProj);

    // Render to each cubemap face
    for (int i = 0; i < 6; ++i) {
        glUniformMatrix4fv(glGetUniformLocation(prog, "view"), 1, false, (float*)&captureViews[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, targetCubemap, 0);

        GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            std::cerr << "[IBL] FBO incomplete for face " << i << " (status=" << status << ")\n";
        }

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        unitCube->Draw();
    }

    // Unbind FBO once at the end
    BindFBO(GL_FRAMEBUFFER, 0);

    // Generate mipmaps if requested
    if (generateMips) {
        glBindTexture(GL_TEXTURE_CUBE_MAP, targetCubemap);
        glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    }

    CHECK_GL_ERROR("CaptureToCubemap");
}

void NclglRenderer::IBL_Precompute() {
    auto start = std::chrono::high_resolution_clock::now();
    std::cout << "=========================================\n";
    std::cout << "[IBL] Starting IBL precomputation...\n";
    std::cout << "=========================================\n";

    // Load HDR environment map
    LoadHDRToTexture2D("assets/textures/hdr/venice_dawn_1_2k.hdr");
    if (!envEquirectTex) {
        std::cout << "[IBL] Skipping IBL precompute (no HDR)\n";
        return;
    }

    // Setup capture views (six faces)
    captureProj = Matrix4::Perspective(1.0f, 10000.0f, 1.0f, 90.0f);
    captureViews[0] = Matrix4::BuildViewMatrix(Vector3(0,0,0), Vector3( 1, 0, 0), Vector3(0,-1, 0)); // +X
    captureViews[1] = Matrix4::BuildViewMatrix(Vector3(0,0,0), Vector3(-1, 0, 0), Vector3(0,-1, 0)); // -X
    captureViews[2] = Matrix4::BuildViewMatrix(Vector3(0,0,0), Vector3( 0, 1, 0), Vector3(0, 0, 1)); // +Y
    captureViews[3] = Matrix4::BuildViewMatrix(Vector3(0,0,0), Vector3( 0,-1, 0), Vector3(0, 0,-1)); // -Y
    captureViews[4] = Matrix4::BuildViewMatrix(Vector3(0,0,0), Vector3( 0, 0, 1), Vector3(0,-1, 0)); // +Z
    captureViews[5] = Matrix4::BuildViewMatrix(Vector3(0,0,0), Vector3( 0, 0,-1), Vector3(0,-1, 0)); // -Z

    CreateCaptureFBO();

    // Step 1: Convert equirect to cubemap (128^2 RGB16F)
    std::cout << "[IBL] Step 1: Converting equirect to cubemap...\n";
    glGenTextures(1, &envCubeMap);
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubeMap);
    for (int i = 0; i < 6; ++i) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, 128, 128, 0, GL_RGB, GL_FLOAT, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    shEquirect2Cube = new Shader("Equirect2Cube_Vert.glsl", "Equirect2Cube_Frag.glsl");
    if (shEquirect2Cube->LoadSuccess()) {
        BindShader(shEquirect2Cube);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, envEquirectTex);
        glUniform1i(glGetUniformLocation(shEquirect2Cube->GetProgram(), "uEquirectMap"), 0);
        CaptureToCubemap(shEquirect2Cube, envCubeMap, 128, true);
        std::cout << "[IBL]   envCube: 128^2 RGB16F + mipmaps\n";
    } else {
        // [新增] 添加关键失败日志
        std::cerr << "[CRITICAL_ERROR] Failed to load Equirect2Cube shader! Cannot generate HDR cubemap.\n";
        useIBL = false;
        showSkybox = false;
        // (不需要 return，因为 envEquirectTex 检查会处理)
    }
    CHECK_GL_ERROR("IBL_Step1_Equirect2Cube");

    // Step 2: Generate irradiance map (32^2 RGB16F)
    std::cout << "[IBL] Step 2: Generating irradiance cubemap...\n";
    glGenTextures(1, &irradianceCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceCube);
    for (int i = 0; i < 6; ++i) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, 32, 32, 0, GL_RGB, GL_FLOAT, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    shIrradiance = new Shader("IrradianceConvolution_Vert.glsl", "IrradianceConvolution_Frag.glsl");
    if (shIrradiance->LoadSuccess()) {
        BindShader(shIrradiance);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, envCubeMap);
        glUniform1i(glGetUniformLocation(shIrradiance->GetProgram(), "uEnvMap"), 0);
        CaptureToCubemap(shIrradiance, irradianceCube, 32, false);
        std::cout << "[IBL]   irradiance: 32^2 RGB16F\n";
    } else {
        std::cout << "[ERROR] Failed to load Irradiance shader\n";
    }
    CHECK_GL_ERROR("IBL_Step2_Irradiance");

    // Step 3: Generate prefiltered environment map (128^2 RGB16F + 5 mip levels)
    std::cout << "[IBL] Step 3: Generating prefiltered cubemap...\n";
    glGenTextures(1, &prefilterCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterCube);
    for (int i = 0; i < 6; ++i) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, 128, 128, 0, GL_RGB, GL_FLOAT, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    shPrefilter = new Shader("PrefilterEnv_Vert.glsl", "PrefilterEnv_Frag.glsl");
    if (shPrefilter->LoadSuccess()) {
        BindShader(shPrefilter);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, envCubeMap);
        glUniform1i(glGetUniformLocation(shPrefilter->GetProgram(), "uEnvMap"), 0);

        const int maxMipLevels = 5;
        for (int mip = 0; mip < maxMipLevels; ++mip) {
            int mipWidth = 128 >> mip;
            int mipHeight = 128 >> mip;
            float roughness = (float)mip / (float)(maxMipLevels - 1);

            glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mipWidth, mipHeight);

            glViewport(0, 0, mipWidth, mipHeight);
            glUniform1f(glGetUniformLocation(shPrefilter->GetProgram(), "uRoughness"), roughness);

            BindFBO(GL_FRAMEBUFFER, captureFBO);
            for (int i = 0; i < 6; ++i) {
                glUniformMatrix4fv(glGetUniformLocation(shPrefilter->GetProgram(), "projection"), 1, false, (float*)&captureProj);
                glUniformMatrix4fv(glGetUniformLocation(shPrefilter->GetProgram(), "view"), 1, false, (float*)&captureViews[i]);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, prefilterCube, mip);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                unitCube->Draw();
            }
        }
        // Unbind FBO once after all mip levels
        BindFBO(GL_FRAMEBUFFER, 0);
        std::cout << "[IBL]   prefilter: 128^2 RGB16F, mips=5\n";
    } else {
        std::cout << "[ERROR] Failed to load Prefilter shader\n";
    }
    CHECK_GL_ERROR("IBL_Step3_Prefilter");

    // Step 4: Generate BRDF LUT (512^2 RG16F)
    std::cout << "[IBL] Step 4: Generating BRDF LUT...\n";
    glGenTextures(1, &brdfLUT);
    glBindTexture(GL_TEXTURE_2D, brdfLUT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, 512, 512, 0, GL_RG, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    shBRDF = new Shader("BRDF_Integrate_Vert.glsl", "BRDF_Integrate_Frag.glsl");
    if (shBRDF->LoadSuccess()) {
        BindFBO(GL_FRAMEBUFFER, captureFBO);
        glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 512, 512);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, brdfLUT, 0);

        glViewport(0, 0, 512, 512);
        BindShader(shBRDF);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Render full-screen quad
        if (screenQuad) {
            screenQuad->Draw();
        }

        BindFBO(GL_FRAMEBUFFER, 0);
        std::cout << "[IBL]   brdfLUT: 512^2 RG16F\n";
    } else {
        std::cout << "[ERROR] Failed to load BRDF shader\n";
    }
    CHECK_GL_ERROR("IBL_Step4_BRDF");

    // Restore viewport
    Vector2 screenSize = window.GetScreenSize();
    glViewport(0, 0, (GLsizei)screenSize.x, (GLsizei)screenSize.y);

    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    std::cout << "=========================================\n";
    std::cout << "[IBL] Precompute completed in " << duration << " ms\n";
    std::cout << "[IBL] Texture IDs:\n";
    std::cout << "  envEquirectTex:  " << envEquirectTex << "\n";
    std::cout << "  envCubeMap:      " << envCubeMap << "\n";
    std::cout << "  irradianceCube:  " << irradianceCube << "\n";
    std::cout << "  prefilterCube:   " << prefilterCube << "\n";
    std::cout << "  brdfLUT:         " << brdfLUT << "\n";
    std::cout << "=========================================\n";

    // Validate IBL textures
    IBL_ValidateTextures();

    CHECK_GL_ERROR("IBL_Precompute_Final");
}

void NclglRenderer::IBL_ValidateTextures() {
    std::cout << "[IBL] Validating IBL textures...\n";

    // Validate envCubeMap
    if (glIsTexture(envCubeMap)) {
        glBindTexture(GL_TEXTURE_CUBE_MAP, envCubeMap);
        GLint width = 0, height = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_TEXTURE_HEIGHT, &height);
        std::cout << "[IBL]   envCube " << width << "x" << height << " (ID=" << envCubeMap << ")\n";
    } else {
        std::cerr << "[IBL]   ERROR: envCubeMap is not a valid texture (ID=" << envCubeMap << ")\n";
    }

    // Validate irradianceCube
    if (glIsTexture(irradianceCube)) {
        glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceCube);
        GLint width = 0, height = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_TEXTURE_HEIGHT, &height);
        std::cout << "[IBL]   irradiance " << width << "x" << height << " (ID=" << irradianceCube << ")\n";
    } else {
        std::cerr << "[IBL]   ERROR: irradianceCube is not a valid texture (ID=" << irradianceCube << ")\n";
    }

    // Validate prefilterCube
    if (glIsTexture(prefilterCube)) {
        glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterCube);
        GLint width = 0, height = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_CUBE_MAP_POSITIVE_X, 0, GL_TEXTURE_HEIGHT, &height);
        std::cout << "[IBL]   prefilter " << width << "x" << height << " (ID=" << prefilterCube << ")\n";
    } else {
        std::cerr << "[IBL]   ERROR: prefilterCube is not a valid texture (ID=" << prefilterCube << ")\n";
    }

    // Validate brdfLUT
    if (glIsTexture(brdfLUT)) {
        glBindTexture(GL_TEXTURE_2D, brdfLUT);
        GLint width = 0, height = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
        std::cout << "[IBL]   brdfLUT " << width << "x" << height << " (ID=" << brdfLUT << ")\n";
    } else {
        std::cerr << "[IBL]   ERROR: brdfLUT is not a valid texture (ID=" << brdfLUT << ")\n";
    }

    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void NclglRenderer::RenderSkybox() {
    if (!showSkybox || !unitCube) {
        static bool logged = false;
        if (!logged && showSkybox) {
            if (!unitCube) std::cerr << "[SKYBOX] unitCube is NULL\n";
            logged = true;
        }
        return;
    }

    // Save depth state
    GLboolean depthMask;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
    GLenum depthFunc;
    glGetIntegerv(GL_DEPTH_FUNC, (GLint*)&depthFunc);

    // [FIX F6/F7] Save and disable culling for skybox
    GLboolean cullEnabled = glIsEnabled(GL_CULL_FACE);
    if (cullEnabled) {
        glDisable(GL_CULL_FACE);
    }

    // Setup skybox rendering: depth mask off, depth func LEQUAL
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);

    // [STAGE-J] Branch on skybox mode
    if (skyboxMode == SkyboxMode::DayNightBlend) {
        // New day/night blended skybox
        if (!skyboxDayNightShader || !skyboxDayNightShader->LoadSuccess()) {
            std::cerr << "[SKYBOX] Day/Night shader not available\n";
            // Restore states
            glDepthMask(depthMask);
            glDepthFunc(depthFunc);
            if (cullEnabled) glEnable(GL_CULL_FACE);
            return;
        }

        if (!cubeMapDay || !cubeMapNight) {
            std::cerr << "[SKYBOX] Day/Night cubemaps not loaded\n";
            // Restore states
            glDepthMask(depthMask);
            glDepthFunc(depthFunc);
            if (cullEnabled) glEnable(GL_CULL_FACE);
            return;
        }

        BindShader(skyboxDayNightShader);
        GLuint prog = skyboxDayNightShader->GetProgram();

        // Remove translation from view matrix (keep only rotation)
        Matrix4 skyView = viewMatrix;
        skyView.values[12] = 0;
        skyView.values[13] = 0;
        skyView.values[14] = 0;

        // Bind uniforms
        glUniformMatrix4fv(glGetUniformLocation(prog, "uProj"), 1, false, (float*)&projMatrix);
        glUniformMatrix4fv(glGetUniformLocation(prog, "uView"), 1, false, (float*)&skyView);

        // [STAGE-J] Smooth day/night blend based on continuous timeOfDay (0..1)
        glUniform1f(glGetUniformLocation(prog, "timeOfDay"), timeOfDay);

        // Bind day and night cubemaps
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubeMapDay);
        glUniform1i(glGetUniformLocation(prog, "cubeTexDay"), 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubeMapNight);
        glUniform1i(glGetUniformLocation(prog, "cubeTexNight"), 1);

        // Draw unit cube
        unitCube->Draw();

    } else {
        // Legacy single skybox mode
        if (!skyboxShader || !skyboxShader->LoadSuccess()) {
            std::cerr << "[SKYBOX] Legacy shader not available\n";
            // Restore states
            glDepthMask(depthMask);
            glDepthFunc(depthFunc);
            if (cullEnabled) glEnable(GL_CULL_FACE);
            return;
        }

        // Determine which cubemap to use
        GLuint texToUse = 0;
        const char* source = "";
        if (skyUseSixFace && skyboxCube6) {
            texToUse = skyboxCube6;
            source = "sixface";
        } else if (envCubeMap) {
            texToUse = envCubeMap;
            source = "env";
        }

        if (!texToUse) {
            static bool logged = false;
            if (!logged) {
                std::cerr << "[SKYBOX] No valid cubemap texture available\n";
                if (skyUseSixFace && !skyboxCube6) std::cerr << "[SKYBOX] skyboxCube6 is NULL\n";
                if (!skyUseSixFace && !envCubeMap) std::cerr << "[SKYBOX] envCubeMap is NULL\n";
                logged = true;
            }
            // Restore states
            glDepthMask(depthMask);
            glDepthFunc(depthFunc);
            if (cullEnabled) glEnable(GL_CULL_FACE);
            return;
        }

        // Log skybox draw info (once per frame is fine, but we'll only log changes)
        static bool lastSkyUseSixFace = skyUseSixFace;
        static GLuint lastTexID = 0;
        if (lastSkyUseSixFace != skyUseSixFace || lastTexID != texToUse) {
            std::cout << "[SKY] draw source=" << source << ", tex=" << texToUse
                      << ", shader=" << skyboxShader->GetProgram() << "\n";
            lastSkyUseSixFace = skyUseSixFace;
            lastTexID = texToUse;
        }

        BindShader(skyboxShader);
        GLuint prog = skyboxShader->GetProgram();

        // Remove translation from view matrix (keep only rotation)
        Matrix4 skyView = viewMatrix;
        skyView.values[12] = 0;
        skyView.values[13] = 0;
        skyView.values[14] = 0;

        // Bind uniforms (using standard names)
        glUniformMatrix4fv(glGetUniformLocation(prog, "uProj"), 1, false, (float*)&projMatrix);
        glUniformMatrix4fv(glGetUniformLocation(prog, "uView"), 1, false, (float*)&skyView);

        // [FIX] Set uSkyboxDebug (int) for F6 visibility testing
        GLint locDebug = glGetUniformLocation(prog, "uSkyboxDebug");
        if (locDebug >= 0) {
            glUniform1i(locDebug, 0); // 0=normal rendering, 1=magenta debug
        }

        // Bind selected cubemap to texture unit 0
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, texToUse);
        glUniform1i(glGetUniformLocation(prog, "uSkybox"), 0);

        // Draw unit cube
        unitCube->Draw();
    }

    // Restore depth state
    glDepthMask(depthMask);
    glDepthFunc(depthFunc);

    // [FIX F6/F7] Restore culling state
    if (cullEnabled) {
        glEnable(GL_CULL_FACE);
    }

    CHECK_GL_ERROR("RenderSkybox");
}

void NclglRenderer::LoadDamagedHelmet() {
    std::cout << "[GLTF] Loading DamagedHelmet from GLTF...\n";

    // Load actual GLTF model (NOT sphere fallback)
    if (!helmetMesh) {
        std::string gltfPath = "assets/models/DamagedHelmet/DamagedHelmet.gltf";
        helmetScene = new GLTFScene();

        if (!GLTFLoader::Load(gltfPath, *helmetScene)) {
            std::cerr << "[ERROR][GLTF] Failed to load helmet from " << gltfPath << "\n";
            std::cerr << "[ERROR][GLTF] Helmet invalid (file=" << gltfPath << "). Abort drawing helmet.\n";
            delete helmetScene;
            helmetScene = nullptr;
            return;
        }

        if (helmetScene->meshes.empty() || !helmetScene->meshes[0]) {
            std::cerr << "[ERROR][GLTF] Helmet scene has no meshes\n";
            delete helmetScene;
            helmetScene = nullptr;
            return;
        }

        // Get raw pointer from shared_ptr (scene owns the mesh)
        helmetMesh = helmetScene->meshes[0].get();

        // [INSTRUMENTATION] Log mesh details
        if (!helmetMesh || helmetMesh->GetTriCount() == 0) {
            std::cerr << "[ERROR][GLTF] Helmet invalid after load\n";
            delete helmetScene;
            helmetScene = nullptr;
            helmetMesh = nullptr;
            return;
        }

        std::cout << "[MESH] Helmet verts=" << (helmetMesh->GetTriCount() * 3)
                  << " indices=" << (helmetMesh->GetTriCount() * 3)
                  << " submeshes=" << helmetMesh->GetSubMeshCount()
                  << " tris=" << helmetMesh->GetTriCount() << "\n";

        std::cout << "[GLTF] Helmet loaded successfully\n";
    }

    // 正确拼接路径
    std::string texBasePath = "assets/models/DamagedHelmet/";

    // 加载 Albedo (sRGB)
    std::string albedoPath = texBasePath + "Default_albedo.jpg";
    helmetAlbedoTex = LoadTextureFromFile(albedoPath, true); // Use sRGB for albedo
    if (helmetAlbedoTex == 0) {
        std::cerr << "[MODEL] ERROR: Failed to load Albedo from " << albedoPath << "\n";
        std::cerr << "[STB] " << stbi_failure_reason() << "\n";
        unsigned char white[] = {255, 255, 255, 255};
        glGenTextures(1, &helmetAlbedoTex);
        glBindTexture(GL_TEXTURE_2D, helmetAlbedoTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    // 加载 Normal map (Linear)
    std::string normalPath = texBasePath + "Default_normal.jpg";
    helmetNormalTex = LoadTextureFromFile(normalPath, false); // Linear space for normal map
    if (helmetNormalTex == 0) {
        std::cerr << "[MODEL] ERROR: Failed to load Normal from " << normalPath << "\n";
        std::cerr << "[STB] " << stbi_failure_reason() << "\n";
        unsigned char normal[] = {128, 128, 255, 255};
        glGenTextures(1, &helmetNormalTex);
        glBindTexture(GL_TEXTURE_2D, helmetNormalTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, normal);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    // 加载 Metallic-Roughness (B=Metallic, G=Roughness)
    std::string metalRoughPath = texBasePath + "Default_metalRoughness.jpg";
    helmetMetalRoughTex = LoadTextureFromFile(metalRoughPath, false); // Linear space
    if (helmetMetalRoughTex == 0) {
        std::cerr << "[MODEL] ERROR: Failed to load MetalRoughness from " << metalRoughPath << "\n";
        std::cerr << "[STB] " << stbi_failure_reason() << "\n";
        unsigned char metalRough[] = {0, 128, 0, 255};
        glGenTextures(1, &helmetMetalRoughTex);
        glBindTexture(GL_TEXTURE_2D, helmetMetalRoughTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, metalRough);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    // 加载 AO map (optional)
    std::string aoPath = texBasePath + "Default_AO.jpg";
    helmetAOTex = LoadTextureFromFile(aoPath, false); // Linear space
    if (helmetAOTex == 0) {
        std::cout << "[MODEL] WARNING: AO texture not found, using white fallback\n";
        unsigned char white[] = {255, 255, 255, 255};
        glGenTextures(1, &helmetAOTex);
        glBindTexture(GL_TEXTURE_2D, helmetAOTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    // 加载 Emissive map (optional)
    std::string emissivePath = texBasePath + "Default_emissive.jpg";
    helmetEmissiveTex = LoadTextureFromFile(emissivePath, true); // sRGB for emissive
    if (helmetEmissiveTex == 0) {
        std::cout << "[MODEL] WARNING: Emissive texture not found, using black fallback\n";
        unsigned char black[] = {0, 0, 0, 255};
        glGenTextures(1, &helmetEmissiveTex);
        glBindTexture(GL_TEXTURE_2D, helmetEmissiveTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, black);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    // 设置纹理参数（仅对真正加载的纹理）
    GLuint textures[] = { helmetAlbedoTex, helmetNormalTex, helmetMetalRoughTex, helmetAOTex, helmetEmissiveTex };
    for (GLuint tex : textures) {
        if (tex > 0 && glIsTexture(tex)) {
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            GLint width;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
            if (width > 1) {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            } else {
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            }
        }
    }

    std::cout << "[MODEL] DamagedHelmet textures loaded:\n";
    std::cout << "  Albedo:     " << (helmetAlbedoTex > 0 ? "OK" : "FAIL") << " (ID=" << helmetAlbedoTex << ")\n";
    std::cout << "  Normal:     " << (helmetNormalTex > 0 ? "OK" : "FAIL") << " (ID=" << helmetNormalTex << ")\n";
    std::cout << "  MetalRough: " << (helmetMetalRoughTex > 0 ? "OK" : "FAIL") << " (ID=" << helmetMetalRoughTex << ")\n";
    std::cout << "  AO:         " << (helmetAOTex > 0 ? "OK" : "FAIL") << " (ID=" << helmetAOTex << ")\n";
    std::cout << "  Emissive:   " << (helmetEmissiveTex > 0 ? "OK" : "FAIL") << " (ID=" << helmetEmissiveTex << ")\n";

    // [MAT] Material texture presence and color space info
    std::cout << "[MAT] albedo=" << (helmetAlbedoTex > 0 ? std::to_string(helmetAlbedoTex) : "none")
              << " orm=" << (helmetMetalRoughTex > 0 ? std::to_string(helmetMetalRoughTex) : "none")
              << " normal=" << (helmetNormalTex > 0 ? std::to_string(helmetNormalTex) : "none")
              << ", sRGB(albedo)=true, linear(orm/normal)=true\n";

    CHECK_GL_ERROR("LoadDamagedHelmet");
}

void NclglRenderer::RenderHelmet() {
    if (!helmetMesh || !pbrShader || !pbrShader->LoadSuccess()) {
        std::cerr << "[RENDER] Cannot render helmet: missing mesh or shader\n";
        return;
    }

    // 确保所有纹理都有效
    if (helmetAlbedoTex == 0 || helmetNormalTex == 0 || helmetMetalRoughTex == 0) {
        std::cerr << "[RENDER] Cannot render helmet: critical textures missing\n";
        return;
    }

    BindShader(pbrShader);
    GLuint prog = pbrShader->GetProgram();

    // [FIX] Debug: Check if uniforms are available
    GLint locUseIBL = glGetUniformLocation(prog, "uUseIBL");
    GLint locInvertGreen = glGetUniformLocation(prog, "uInvertGreen");
    static bool loggedOnce = false;
    if (!loggedOnce) {
        std::cout << "[DBG] RenderHelmet prog=" << prog
                  << " loc(uUseIBL)=" << locUseIBL
                  << " loc(uInvertGreen)=" << locInvertGreen << "\n";
        loggedOnce = true;
    }

    // === TEXTURE BINDINGS (following glTF PBR convention) ===
    // [TEX] Log texture unit bindings (once per run)
    static bool loggedTexUnits = false;
    if (!loggedTexUnits) {
        std::cout << "[TEX] baseColor=#0, orm=#1, normal=#2, irrCube=#3, preCube=#4, brdfLUT=#5\n";
        loggedTexUnits = true;
    }

    // Slot 0: BaseColor/Albedo (sRGB)
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, helmetAlbedoTex);
    glUniform1i(glGetUniformLocation(prog, "uAlbedoTex"), 0);
    glUniform1i(glGetUniformLocation(prog, "uUseAlbedoTex"), helmetAlbedoTex > 0 ? 1 : 0);

    // Slot 1: ORM (Occlusion-Roughness-Metallic, linear)
    // Note: DamagedHelmet uses separate MetalRoughness texture (no AO channel)
    // We need to load it as ORM format in shader: R=AO(1.0), G=Roughness, B=Metallic
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, helmetMetalRoughTex);
    glUniform1i(glGetUniformLocation(prog, "uORMTex"), 1);
    glUniform1i(glGetUniformLocation(prog, "uUseORMTex"), helmetMetalRoughTex > 0 ? 1 : 0);

    // Slot 2: Normal map (linear, may be DirectX format)
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, helmetNormalTex);
    glUniform1i(glGetUniformLocation(prog, "uNormalTex"), 2);
    glUniform1i(glGetUniformLocation(prog, "uUseNormalMap"), useNormalMap && helmetNormalTex > 0 ? 1 : 0);

    // Check if normal texture name contains "NormalDX" to auto-detect DirectX format
    // For now, manually set based on known DamagedHelmet format (OpenGL convention)
    glUniform1i(glGetUniformLocation(prog, "uNormalIsDX"), 0);

    // Slot 3-5: IBL textures
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_CUBE_MAP, irradianceCube);
    glUniform1i(glGetUniformLocation(prog, "uIrradianceMap"), 3);

    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_CUBE_MAP, prefilterCube);
    glUniform1i(glGetUniformLocation(prog, "uPrefilterMap"), 4);

    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, brdfLUT);
    glUniform1i(glGetUniformLocation(prog, "uBRDFLUT"), 5);

    // Set IBL toggle
    if (locUseIBL >= 0) {
        glUniform1i(locUseIBL, useIBL ? 1 : 0);
    }

    // === DEBUG TOGGLES ===
    // Default: normal rendering (all debug modes off)
    glUniform1i(glGetUniformLocation(prog, "uDebugConstMaterial"), 0);
    glUniform1i(glGetUniformLocation(prog, "uDebugUV"), 0);
    glUniform1i(glGetUniformLocation(prog, "uDebugNormal"), 0);

    // TODO: Add keyboard shortcuts to toggle these debug modes

    // === MVP 矩阵 ===
    Matrix4 modelMat = Matrix4::Translation(Vector3(0, 0, 0)) *
                       Matrix4::Rotation(rotation, Vector3(0, 1, 0)) *
                       Matrix4::Scale(Vector3(1.6f, 1.6f, 1.6f));  // 归一化缩放

    glUniformMatrix4fv(glGetUniformLocation(prog, "modelMatrix"), 1, false, (float*)&modelMat);
    glUniformMatrix4fv(glGetUniformLocation(prog, "viewMatrix"), 1, false, (float*)&viewMatrix);
    glUniformMatrix4fv(glGetUniformLocation(prog, "projMatrix"), 1, false, (float*)&projMatrix);

    // === 光照参数（复用现有设置）===
    glUniform3fv(glGetUniformLocation(prog, "uLightPositions[0]"), 1, (float*)&lightPosition);
    Vector3 scaledLightColor = lightColor * lightIntensity;
    glUniform3fv(glGetUniformLocation(prog, "uLightColors[0]"), 1, (float*)&scaledLightColor);
    Vector3 cameraPos = camera->GetPosition();  // Store temporary to get address
    glUniform3fv(glGetUniformLocation(prog, "uCameraPos"), 1, (float*)&cameraPos);

    // === 材质参数 ===
    glUniform1i(glGetUniformLocation(prog, "uUseNormalMap"), useNormalMap ? 1 : 0);

    // [FIX F8] Set uInvertGreen (int) - must match shader uniform name
    if (locInvertGreen >= 0) {
        glUniform1i(locInvertGreen, invertNormalGreen ? 1 : 0);
    }

    glUniform1f(glGetUniformLocation(prog, "uExposure"), exposure);
    glUniform1i(glGetUniformLocation(prog, "uToneMappingMode"), toneMappingMode);
    glUniform1f(glGetUniformLocation(prog, "uAmbientStrength"), ambientStrength);

    // [INSTRUMENTATION] Log draw call details
    static int frameCount = 0;
    if (frameCount++ < 5) {  // Log first 5 frames only
        std::cout << "[DRAW] mesh=Helmet tris=" << helmetMesh->GetTriCount()
                  << " submeshes=" << helmetMesh->GetSubMeshCount() << "\n";
    }

    // 渲染头盔
    helmetMesh->Draw();

    CHECK_GL_ERROR("RenderHelmet");
}

// ============================================================================
// WATER SYSTEM
// ============================================================================

void NclglRenderer::InitWaterSystem() {
    std::cout << "[RENDER_STAGE] Initializing water system...\n";

    waterRenderer = new WaterRenderer();
    buoyancy = new Buoyancy();

    // Initialize water renderer with normal maps
    bool waterInit = waterRenderer->Init(
        "assets/textures/water/WaterNM1.png",
        "assets/textures/water/WaterNM2.png"
    );

    if (!waterInit) {
        std::cerr << "[ERROR] Failed to initialize water renderer\n";
        delete waterRenderer;
        waterRenderer = nullptr;
        return;
    }

    // Configure water settings
    WaterSettings& settings = waterRenderer->GetSettings();
    settings.radius = 1.5f;
    settings.fresnel_F0 = 0.02f;
    settings.deepColor = Vector3(0.0f, 0.25f, 0.35f);
    settings.absorbCoeff = Vector3(1.5f, 0.7f, 0.3f);

    // Initialize buoyancy system
    buoyancy->Init(settings.radius, 0.1f);  // radius=1.5, cubeHalfExtent=0.1

    // Water sphere is currently centered at world origin (0,0,0) in world space.
    // Use a full center vector so future transforms can be accounted for.
    waterSphereCenter = Vector3(0.0f, 0.0f, 0.0f);

    std::cout << "[WATER] Water system initialized successfully\n";
    std::cout << "[WATER] center = (" << waterSphereCenter.x << "," << waterSphereCenter.y << "," << waterSphereCenter.z
              << "), radius = " << settings.radius << "\n";
}

void NclglRenderer::RenderWater() {
    if (!waterRenderer || !showWater) {
        return;
    }

    // Update water renderer settings
    waterRenderer->SetWireframe(waterWireframe);
    waterRenderer->SetDebugFlat(waterDebugFlat);

    // [STAGE-I] Save and disable face culling for water sphere if enabled
    GLboolean cullWasEnabled = GL_FALSE;
    GLint oldCullFace = GL_BACK;

    if (waterSphereNoCull) {
        cullWasEnabled = glIsEnabled(GL_CULL_FACE);
        if (cullWasEnabled) {
            glGetIntegerv(GL_CULL_FACE_MODE, &oldCullFace);
        }
        glDisable(GL_CULL_FACE);
    }

    // Render water with depth mask disabled to prevent "gray sphere" artifacts
    glDepthMask(GL_FALSE);

    // [STAGE-K2] Sun / Moon directional lighting for water sphere
    Vector3 sunDir = sunWorldPos;
    if (sunDir.Length() > 0.0f) {
        sunDir.Normalise();
    }
    Vector3 moonDir = moonWorldPos;
    if (moonDir.Length() > 0.0f) {
        moonDir.Normalise();
    }

    // Warm sun and cool moon colors
    Vector3 sunColor(1.0f, 0.8f, 0.4f);
    Vector3 moonColor(0.6f, 0.75f, 1.0f);

    // Intensity based on global day/night factor from sun direction
    float lightHeight = sunDir.y; // dot(sunDir, worldUp)
    float dayFactor   = ClampValue(lightHeight * 0.5f + 0.5f, 0.0f, 1.0f);
    float dayMask     = smoothstep(0.1f, 0.6f, dayFactor);
    float nightMask   = 1.0f - dayMask;

    float sunIntensity  = dayMask;
    float moonIntensity = nightMask * 0.7f; // Slightly dimmer moon

    // Boat-centered foam parameters: island acts as a small boat
    {
        const WaterSettings& ws = waterRenderer->GetSettings();
        const float R = ws.radius;

        Vector3 boatCenter = islandRootPosition;
        if (boatCenter.Length() < 0.001f) {
            boatCenter = waterSphereCenter;
        }

        float foamRadius    = 0.22f * R;
        float foamWidth     = 0.06f * R;
        float foamIntensity = 0.9f;

        waterRenderer->SetBoatFoamParams(boatCenter, foamRadius, foamWidth,
                                         foamIntensity);
    }

    waterRenderer->Render(viewMatrix, projMatrix, camera->GetPosition(),
                         irradianceCube, prefilterCube,
                         sunDir, sunColor,
                         moonDir, moonColor,
                         sunIntensity, moonIntensity,
                         waterSphereCenter.y);
    glDepthMask(GL_TRUE);

    // [STAGE-I] Restore culling state
    if (waterSphereNoCull) {
        if (cullWasEnabled) {
            glEnable(GL_CULL_FACE);
            glCullFace(oldCullFace);
        } else {
            glDisable(GL_CULL_FACE);
        }
    }

    static bool logged = false;
    if (!logged) {
        std::cout << "[WATER-F] Using WaterRenderer with depth-mask protection\n";
        logged = true;
    }
}

void NclglRenderer::ShutdownWaterSystem() {
    if (waterRenderer) {
        waterRenderer->Shutdown();
        delete waterRenderer;
        waterRenderer = nullptr;
    }
    if (buoyancy) {
        delete buoyancy;
        buoyancy = nullptr;
    }
}

// Helper function to get geometry mode name for display
const char* NclglRenderer::GetGeometryModeName() const {
    switch (geomMode) {
        case GeometryMode::WaterSphere: return "WaterSphere";
        case GeometryMode::Helmet:      return "Helmet";
        case GeometryMode::TestSphere:  return "Sphere";
        case GeometryMode::Cube:        return "Cube";
        default:                        return "Unknown";
    }
}

// Helper function to get season mode name for display
const char* NclglRenderer::GetSeasonModeName() const {
    switch (season) {
        case SeasonMode::Spring: return "Spring";
        case SeasonMode::Winter: return "Winter";
        default:                 return "Unknown";
    }
}

// ============================================================================
// ISLAND SYSTEM IMPLEMENTATION
// ============================================================================

// Simple OBJ loader for Kenney island models
Mesh* NclglRenderer::LoadIslandOBJ(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cout << "[ISLAND][ERR] Failed to open OBJ: " << path << std::endl;
        return nullptr;
    }

    std::vector<Vector3> positions;
    std::vector<Vector2> texCoords;
    std::vector<Vector3> normals;
    std::vector<unsigned int> indices;

    std::vector<Vector3> tempPos;
    std::vector<Vector2> tempUV;
    std::vector<Vector3> tempNorm;

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            float x, y, z;
            iss >> x >> y >> z;
            tempPos.push_back(Vector3(x, y, z));
        }
        else if (prefix == "vt") {
            float u, v;
            iss >> u >> v;
            tempUV.push_back(Vector2(u, v));
        }
        else if (prefix == "vn") {
            float nx, ny, nz;
            iss >> nx >> ny >> nz;
            tempNorm.push_back(Vector3(nx, ny, nz));
        }
        else if (prefix == "f") {
            unsigned int vertIdx[3], uvIdx[3], normIdx[3];
            for (int i = 0; i < 3; i++) {
                std::string vertex;
                iss >> vertex;
                std::replace(vertex.begin(), vertex.end(), '/', ' ');
                std::istringstream viss(vertex);
                viss >> vertIdx[i];
                if (viss >> uvIdx[i]) {
                    viss >> normIdx[i];
                } else {
                    uvIdx[i] = normIdx[i] = vertIdx[i];
                }
            }

            for (int i = 0; i < 3; i++) {
                positions.push_back(tempPos[vertIdx[i] - 1]);
                if (!tempUV.empty() && uvIdx[i] <= tempUV.size()) {
                    texCoords.push_back(tempUV[uvIdx[i] - 1]);
                } else {
                    texCoords.push_back(Vector2(0.5f, 0.5f));
                }
                if (!tempNorm.empty() && normIdx[i] <= tempNorm.size()) {
                    normals.push_back(tempNorm[normIdx[i] - 1]);
                } else {
                    normals.push_back(Vector3(0, 1, 0));
                }
                indices.push_back((unsigned int)positions.size() - 1);
            }
        }
    }
    file.close();

    if (positions.empty()) {
        std::cout << "[ISLAND][ERR] No geometry in OBJ: " << path << std::endl;
        return nullptr;
    }

    std::vector<Vector4> colours(positions.size(), Vector4(1, 1, 1, 1));
    std::vector<Vector4> tangents(positions.size(), Vector4(1, 0, 0, 1));
    std::vector<Vector4> skinWeights;
    std::vector<Vector4i> skinIndices;
    std::vector<Mesh::SubMesh> submeshes;
    submeshes.push_back({0, (int)indices.size(), 0});

    // Diagnostic: UV data verification
    std::cout << "[ISLAND][OK] loaded OBJ: " << path
              << " vtx=" << positions.size()
              << " idx=" << indices.size()
              << " UVs=" << texCoords.size() << std::endl;

    if (!texCoords.empty()) {
        std::cout << "[ISLAND][UV] First UV: (" << texCoords[0].x << ", " << texCoords[0].y << ")" << std::endl;
        std::cout << "[ISLAND][UV] Last UV: (" << texCoords.back().x << ", " << texCoords.back().y << ")" << std::endl;
    } else {
        std::cout << "[ISLAND][WARN] No UV coordinates in OBJ file!" << std::endl;
    }

    return Mesh::MeshFromVectors(positions, colours, texCoords, normals, tangents,
                                  skinWeights, skinIndices, indices, submeshes);
}

void NclglRenderer::InitIslandAssets() {
    if (islandAssetsLoaded) {
        return;  // Already loaded
    }

    std::cout << "=== [ISLAND] Initializing Island Assets ===" << std::endl;

    // Load colormap texture
    std::cout << "[ISLAND][TEX] Loading colormap: assets/textures/island/colormap.png" << std::endl;
    const std::string colormapPath = "assets/textures/island/colormap.png";
    int width, height, channels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(colormapPath.c_str(), &width, &height, &channels, 4);

    if (data) {
        glGenTextures(1, &islandColormapTex);
        glBindTexture(GL_TEXTURE_2D, islandColormapTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        stbi_image_free(data);
        std::cout << "[ISLAND][TEX][OK] Loaded colormap: " << width << "x" << height << std::endl;
    } else {
        std::cerr << "[ISLAND][TEX][ERR] Failed to load colormap: " << stbi_failure_reason() << std::endl;
    }
    std::cout << "[ISLAND][TEX] colormap tex ID = " << islandColormapTex << std::endl;

    if (islandColormapTex == 0) {
        std::cout << "[ISLAND][ERR] colormap texture ID is 0!" << std::endl;
    }

    // Load Spring OBJ models
    std::cout << "[ISLAND] Loading spring OBJ models..." << std::endl;
    Mesh* springBlockLarge = LoadIslandOBJ("assets/models/island/spring/block-grass-large.obj");
    Mesh* springBlockLow = LoadIslandOBJ("assets/models/island/spring/block-grass-low.obj");
    Mesh* springOverhangEdge = LoadIslandOBJ("assets/models/island/spring/block-grass-overhang-edge.obj");
    Mesh* springOverhangCorner = LoadIslandOBJ("assets/models/island/spring/block-grass-overhang-corner.obj");
    Mesh* springTree = LoadIslandOBJ("assets/models/island/spring/tree.obj");
    Mesh* springTreePine = LoadIslandOBJ("assets/models/island/spring/tree-pine.obj");
    Mesh* springFlowers = LoadIslandOBJ("assets/models/island/spring/flowers.obj");
    Mesh* springRocks = LoadIslandOBJ("assets/models/island/spring/rocks.obj");
    Mesh* springLadder = LoadIslandOBJ("assets/models/island/spring/ladder.obj");
    Mesh* springCrate = LoadIslandOBJ("assets/models/island/spring/crate.obj");
    Mesh* springFlag = LoadIslandOBJ("assets/models/island/spring/flag.obj");

    // Load Winter OBJ models
    std::cout << "[ISLAND] Loading winter OBJ models..." << std::endl;
    Mesh* winterBlockLarge = LoadIslandOBJ("assets/models/island/winter/block-snow-large.obj");
    Mesh* winterBlockLow = LoadIslandOBJ("assets/models/island/winter/block-snow-low.obj");
    Mesh* winterOverhangEdge = LoadIslandOBJ("assets/models/island/winter/block-snow-overhang-edge.obj");
    Mesh* winterOverhangCorner = LoadIslandOBJ("assets/models/island/winter/block-snow-overhang-corner.obj");
    Mesh* winterTreeSnow = LoadIslandOBJ("assets/models/island/winter/tree-snow.obj");
    Mesh* winterTreePineSnow = LoadIslandOBJ("assets/models/island/winter/tree-pine-snow.obj");
    Mesh* winterRocks = LoadIslandOBJ("assets/models/island/winter/rocks.obj");
    Mesh* winterLadder = LoadIslandOBJ("assets/models/island/winter/ladder.obj");
    Mesh* winterCrate = LoadIslandOBJ("assets/models/island/winter/crate.obj");
    Mesh* winterFlag = LoadIslandOBJ("assets/models/island/winter/flag.obj");
    Mesh* winterFlowers = LoadIslandOBJ("assets/models/island/winter/flowers.obj");

    // Rebuild shared layout for spring & winter
    islandSpringParts.clear();
    islandWinterParts.clear();

    std::cout << "[ISLAND] Building SPRING island scene graph..." << std::endl;

    // 1) Main core platform (big grass block)
    if (springBlockLarge) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.0f, 0.0f)) *
            Matrix4::Scale(Vector3(1.2f, 1.0f, 1.2f));
        islandSpringParts.push_back({ springBlockLarge, m });
    }

    // 2) Side lower platform
    if (springBlockLow) {
        Matrix4 m =
            Matrix4::Translation(Vector3(1.2f, 0.2f, 0.0f));
        islandSpringParts.push_back({ springBlockLow, m });
    }

    // 3) Bottom overhang edge
    if (springOverhangEdge) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.4f, 1.0f));
        islandSpringParts.push_back({ springOverhangEdge, m });
    }

    // 4) Bottom overhang corner
    if (springOverhangCorner) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.4f, -1.0f));
        islandSpringParts.push_back({ springOverhangCorner, m });
    }

    // 5) Rocks at the base
    if (springRocks) {
        Matrix4 rock =
            Matrix4::Translation(Vector3(0.15f, 1.10f, -0.15f)) *
            Matrix4::Scale(Vector3(0.55f, 0.55f, 0.55f));
        islandSpringParts.push_back({ springRocks, rock });
    }

    // 6) Tree (left back)
    if (springTree) {
        Matrix4 m =
            Matrix4::Translation(Vector3(-0.9f, 0.6f, -0.7f));
        islandSpringParts.push_back({ springTree, m });
    }

    // 7) Pine tree (right front)
    if (springTreePine) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.9f, 0.6f, 0.7f));
        islandSpringParts.push_back({ springTreePine, m });
    }

    // 8) Flowers / small decoration on top
    if (springFlowers) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.5f, 0.6f));
        islandSpringParts.push_back({ springFlowers, m });
    }

    // 9) Ladder
    if (springLadder) {
        Matrix4 ladder =
            Matrix4::Translation(Vector3(1.00f, 0.85f, 0.28f)) *
            Matrix4::Rotation(22.0f, Vector3(0.0f, 0.0f, 1.0f));
        islandSpringParts.push_back({ springLadder, ladder });
    }

    // 10) Crate (box)
    if (springCrate) {
        Matrix4 box =
            Matrix4::Translation(Vector3(-0.25f, 0.55f, 0.20f)) *
            Matrix4::Scale(Vector3(0.45f, 0.45f, 0.45f));
        islandSpringParts.push_back({ springCrate, box });
    }

    // 11) Flag
    if (springFlag) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.8f, 0.8f, -0.6f));
        islandSpringParts.push_back({ springFlag, m });
    }

    std::cout << "[ISLAND] Building WINTER island scene graph..." << std::endl;

    // 1) Main core platform (snow version)
    if (winterBlockLarge) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.0f, 0.0f)) *
            Matrix4::Scale(Vector3(1.2f, 1.0f, 1.2f));
        islandWinterParts.push_back({ winterBlockLarge, m });
    }

    // 2) Side lower platform
    if (winterBlockLow) {
        Matrix4 m =
            Matrix4::Translation(Vector3(1.2f, 0.2f, 0.0f));
        islandWinterParts.push_back({ winterBlockLow, m });
    }

    // 3) Bottom overhang edge
    if (winterOverhangEdge) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.4f, 1.0f));
        islandWinterParts.push_back({ winterOverhangEdge, m });
    }

    // 4) Bottom overhang corner
    if (winterOverhangCorner) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.4f, -1.0f));
        islandWinterParts.push_back({ winterOverhangCorner, m });
    }

    // 5) Rocks
    if (winterRocks) {
        Matrix4 rock =
            Matrix4::Translation(Vector3(0.15f, 1.10f, -0.15f)) *
            Matrix4::Scale(Vector3(0.55f, 0.55f, 0.55f));
        islandWinterParts.push_back({ winterRocks, rock });
    }

    // 6) Tree (snow)
    if (winterTreeSnow) {
        Matrix4 m =
            Matrix4::Translation(Vector3(-0.9f, 0.6f, -0.7f));
        islandWinterParts.push_back({ winterTreeSnow, m });
    }

    // 7) Pine tree (snow)
    if (winterTreePineSnow) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.9f, 0.6f, 0.7f));
        islandWinterParts.push_back({ winterTreePineSnow, m });
    }

    // 8) Flowers / snow decoration
    if (winterFlowers) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.0f, 0.5f, 0.6f));
        islandWinterParts.push_back({ winterFlowers, m });
    }

    // 9) Ladder (snow)
    if (winterLadder) {
        Matrix4 ladder =
            Matrix4::Translation(Vector3(1.00f, 0.85f, 0.28f)) *
            Matrix4::Rotation(22.0f, Vector3(0.0f, 0.0f, 1.0f));
        islandWinterParts.push_back({ winterLadder, ladder });
    }

    // 10) Crate (snow box)
    if (winterCrate) {
        Matrix4 box =
            Matrix4::Translation(Vector3(-0.25f, 0.55f, 0.20f)) *
            Matrix4::Scale(Vector3(0.45f, 0.45f, 0.45f));
        islandWinterParts.push_back({ winterCrate, box });
    }

    // 11) Flag (snow)
    if (winterFlag) {
        Matrix4 m =
            Matrix4::Translation(Vector3(0.8f, 0.8f, -0.6f));
        islandWinterParts.push_back({ winterFlag, m });
    }

    std::cout << "[ISLAND] Scene graph built: springParts="
              << islandSpringParts.size()
              << " winterParts=" << islandWinterParts.size()
              << std::endl;

    islandAssetsLoaded = true;
    std::cout << "=== [ISLAND] Island Assets Init Complete ===" << std::endl;

    BuildIslandSceneGraph();
}

void NclglRenderer::BuildIslandSceneGraph() {
    std::cout << "[ISLAND] Building scene graph for season: " << GetSeasonModeName() << "\n";

    // Point to the active season's parts list
    if (season == SeasonMode::Spring) {
        currentIslandParts = &islandSpringParts;
    } else {
        currentIslandParts = &islandWinterParts;
    }

    std::cout << "[ISLAND] Active parts: " << currentIslandParts->size() << "\n";
}

void NclglRenderer::DrawIslandOnWaterSphere(float dt) {
    static bool firstRun = true;
    static float diagTimer = 0.0f;
    diagTimer += dt;

    if (!islandAssetsLoaded || !currentIslandParts || currentIslandParts->empty()) {
        if (firstRun) {
            std::cout << "[ERR] DrawIslandOnWaterSphere: assets not loaded or parts empty!" << std::endl;
            firstRun = false;
        }
        return;
    }

    // Update island wobble phase (single unified parameter)
    islandWobbleTime += dt;

    // Calculate island position and animation
    const float t = islandWobbleTime;

    // Use configured water radius if available
    float R = 1.5f;  // Water sphere radius
    if (waterRenderer) {
        R = waterRenderer->GetSettings().radius;
    }
    const float pi = 3.14159265359f;

    // Stage K polish: subtle, physically-plausible wobble driven by single phase t
    const float bobAmp = islandBobAmp;   // fraction of radius (~0.02)
    const float bobHz  = islandBobHz;    // 0.2-0.5 Hz range
    const float bobOffset = bobAmp * R * sinf(2.0f * pi * bobHz * t);

    // ✅ 沉入水面的偏移（负值，向下压）
    const float submergeOffset = -islandSubmergeDepth * R;

    // ✅ 最终高度：水球顶部 + baseLift*半径 + 起伏偏移 + 沉入偏移 + 微调偏移
    const float surfaceTopY = waterSphereCenter.y + R;
    const float y = surfaceTopY + islandBaseLift * R + bobOffset + submergeOffset + islandContactTweak;
    Vector3 islandPos = Vector3(0, y, 0);
    islandTopHeight = 1.2f * R; // approximate top platform height for camera framing

    if (firstRun || diagTimer >= 2.0f) {
        std::cout << "=== [ISLAND][CONTACT] Island-Water Contact ===" << std::endl;

        float diff = y - surfaceTopY;  // Difference between island center and water surface

        std::cout << "[ISLAND][CONTACT] surfaceTop=" << surfaceTopY
                  << " | islandCenterY=" << y
                  << " | diff(center - surface)=" << diff << std::endl;
        std::cout << "[ISLAND][CONTACT] baseLift=" << islandBaseLift << " (*R=" << (islandBaseLift * R) << ")"
                  << " | submerge=" << islandSubmergeDepth << " (*R=" << submergeOffset << ")"
                  << " | contactTweak=" << islandContactTweak
                  << " | bob=" << bobOffset
                  << " | scale=" << islandScale << std::endl;

        float penetration = surfaceTopY - y;
        if (penetration > 0) {
            std::cout << "[ISLAND][CONTACT] ✅ Island penetrates water surface by " << penetration << " units (GOOD - looks floating)" << std::endl;
        } else {
            std::cout << "[ISLAND][CONTACT] ⚠ Island is " << (-penetration) << " units above water (gap visible)" << std::endl;
        }

        diagTimer = 0.0f;  // Reset timer

        // One-time diagnostic summary of rebuilt island layout
        static bool layoutLogged = false;
        if (!layoutLogged) {
            std::cout << "[ISLAND] Rebuilt island layout. blocksSpring=" << islandSpringParts.size()
                      << ", blocksWinter=" << islandWinterParts.size()
                      << ", rootPos=(" << islandPos.x << "," << islandPos.y << "," << islandPos.z << ")\n";
            layoutLogged = true;
        }
    }

    // Stage G: More visible tilt (~1.2 degrees)
    const float tiltAmpDeg = 1.2f;  // 1.2 degrees - more visible
    const float tiltHz = bobHz * 0.7f;
    float tiltX = (tiltAmpDeg * pi / 180.0f) * sinf(2.0f * pi * tiltHz * t);
    float tiltZ = (tiltAmpDeg * pi / 180.0f) * cosf(2.0f * pi * (tiltHz * 0.8f) * t + 1.0f);

    // No yaw rotation for now (can add very slow rotation later if desired)
    float yaw = 0.0f;

    // ✅ 正确的矩阵顺序：T * R * S
    // 1. Scale: 先缩放（围绕原点）
    Matrix4 S = Matrix4::Scale(Vector3(islandScale, islandScale, islandScale));

    // 2. Rotate: 旋转（围绕原点）
    Matrix4 R_mat =
        Matrix4::Rotation(yaw,   Vector3(0, 1, 0)) *  // Y轴自转
        Matrix4::Rotation(tiltX, Vector3(1, 0, 0)) *  // X轴倾斜
        Matrix4::Rotation(tiltZ, Vector3(0, 0, 1));   // Z轴倾斜

    // 3. Translate: 最后平移到水球顶部
    Matrix4 T = Matrix4::Translation(islandPos);

    // ✅ 最终矩阵：先缩放，再旋转，最后平移
    islandRootPosition = islandPos;
    islandRootMatrix   = T * R_mat * S;

    // Stage G: Log bobbing motion
    static int bobFrame = 0;
    if ((bobFrame++ % 240) == 0) {
        std::cout << "[ISLAND-G] bobOffset=" << bobOffset
                  << " tiltX(deg)=" << (tiltX * 180.0f / pi)
                  << " tiltZ(deg)=" << (tiltZ * 180.0f / pi) << std::endl;
    }

    // Shader setup
    if (!shader) {
        if (firstRun) std::cout << "[ERR] shader is nullptr!" << std::endl;
        return;
    }

    glUseProgram(shader->GetProgram());

    // [STAGE-K2] Update sun/moon lighting uniforms for island shader (VertexColor)
    Vector3 sunDir = sunWorldPos;
    if (sunDir.Length() > 0.0f) {
        sunDir.Normalise();
    }
    Vector3 moonDir = moonWorldPos;
    if (moonDir.Length() > 0.0f) {
        moonDir.Normalise();
    }

    Vector3 sunColor(1.0f, 0.8f, 0.4f);
    Vector3 moonColor(0.6f, 0.75f, 1.0f);

    // Lighting intensity based on global day/night factor from sun direction
    float lightHeightIsland = sunDir.y;
    float dayFactorIsland   = ClampValue(lightHeightIsland * 0.5f + 0.5f, 0.0f, 1.0f);
    float dayMaskIsland     = smoothstep(0.1f, 0.6f, dayFactorIsland);
    float nightMaskIsland   = 1.0f - dayMaskIsland;

    float sunIntensity = dayMaskIsland;
    float moonIntensity = nightMaskIsland * 0.7f;

    GLint locSunDir = glGetUniformLocation(shader->GetProgram(), "uSunDir");
    GLint locSunColor = glGetUniformLocation(shader->GetProgram(), "uSunColor");
    GLint locSunIntensity = glGetUniformLocation(shader->GetProgram(), "uSunIntensity");
    GLint locMoonDir = glGetUniformLocation(shader->GetProgram(), "uMoonDir");
    GLint locMoonColor = glGetUniformLocation(shader->GetProgram(), "uMoonColor");
    GLint locMoonIntensity = glGetUniformLocation(shader->GetProgram(), "uMoonIntensity");

    if (locSunDir >= 0) {
        glUniform3f(locSunDir, sunDir.x, sunDir.y, sunDir.z);
    }
    if (locSunColor >= 0) {
        glUniform3f(locSunColor, sunColor.x, sunColor.y, sunColor.z);
    }
    if (locSunIntensity >= 0) {
        glUniform1f(locSunIntensity, sunIntensity);
    }
    if (locMoonDir >= 0) {
        glUniform3f(locMoonDir, moonDir.x, moonDir.y, moonDir.z);
    }
    if (locMoonColor >= 0) {
        glUniform3f(locMoonColor, moonColor.x, moonColor.y, moonColor.z);
    }
    if (locMoonIntensity >= 0) {
        glUniform1f(locMoonIntensity, moonIntensity);
    }

    if (firstRun || diagTimer >= 2.0f) {
        GLint prog = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
        std::cout << "[ISLAND][SHADER] active program = " << prog << std::endl;

        GLint locDiffuse = glGetUniformLocation(shader->GetProgram(), "diffuseTex");
        std::cout << "[ISLAND][SHADER] diffuseTex location = " << locDiffuse << std::endl;
        if (locDiffuse < 0) {
            std::cout << "[ISLAND][ERR][SHADER] diffuseTex not found!" << std::endl;
        }

        GLint locModel = glGetUniformLocation(shader->GetProgram(), "modelMatrix");
        std::cout << "[ISLAND][SHADER] modelMatrix location = " << locModel << std::endl;
        if (locModel < 0) {
            std::cout << "[ISLAND][ERR][SHADER] modelMatrix not found!" << std::endl;
        }

        // Check texture binding state
        GLint boundTex = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &boundTex);
        std::cout << "[ISLAND][TEX] islandColormapTex ID = " << islandColormapTex << std::endl;
        std::cout << "[ISLAND][TEX] Currently bound texture ID = " << boundTex << std::endl;
    }

    // Bind colormap texture
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, islandColormapTex);

    // Set uniform and verify
    GLint diffuseLocation = glGetUniformLocation(shader->GetProgram(), "diffuseTex");
    if (diffuseLocation >= 0) {
        glUniform1i(diffuseLocation, 0);

        // Verify uniform was set correctly
        if (firstRun || diagTimer >= 2.0f) {
            GLint uniformValue = -1;
            glGetUniformiv(shader->GetProgram(), diffuseLocation, &uniformValue);
            std::cout << "[ISLAND][UNIFORM] diffuseTex set to texture unit " << uniformValue << std::endl;
        }
    } else {
        std::cout << "[ISLAND][ERR] Cannot set diffuseTex uniform - location is -1!" << std::endl;
    }

    // Set view and projection matrices (same for all parts)
    glUniformMatrix4fv(glGetUniformLocation(shader->GetProgram(), "viewMatrix"), 1, false, viewMatrix.values);
    glUniformMatrix4fv(glGetUniformLocation(shader->GetProgram(), "projMatrix"), 1, false, projMatrix.values);

    if (firstRun || diagTimer >= 2.0f) {
        GLboolean cull;
        glGetBooleanv(GL_CULL_FACE, &cull);
        std::cout << "[ISLAND] CULL_FACE = " << (cull ? "ON" : "OFF") << std::endl;

        GLboolean depth;
        glGetBooleanv(GL_DEPTH_TEST, &depth);
        std::cout << "[ISLAND] DEPTH_TEST = " << (depth ? "ON" : "OFF") << std::endl;
    }

    glDisable(GL_CULL_FACE);

    // Draw all island parts with their local transforms
    int drawnCount = 0;
    for (const IslandPart& part : *currentIslandParts) {
        if (part.mesh) {
            Matrix4 model = islandRootMatrix * part.localTransform;
            glUniformMatrix4fv(glGetUniformLocation(shader->GetProgram(), "modelMatrix"), 1, false, model.values);
            part.mesh->Draw();
            drawnCount++;
        }
    }

    // ✅ Normal visualization: re-render island parts with normal debug shader
    if (showNormals && normalDebugShader) {
        glUseProgram(normalDebugShader->GetProgram());
        glUniformMatrix4fv(glGetUniformLocation(normalDebugShader->GetProgram(), "viewMatrix"), 1, false, viewMatrix.values);
        glUniformMatrix4fv(glGetUniformLocation(normalDebugShader->GetProgram(), "projMatrix"), 1, false, projMatrix.values);

        // Re-draw all island parts with normal colors
        for (const IslandPart& part : *currentIslandParts) {
            if (part.mesh) {
                Matrix4 model = islandRootMatrix * part.localTransform;
                glUniformMatrix4fv(glGetUniformLocation(normalDebugShader->GetProgram(), "modelMatrix"), 1, false, model.values);
                part.mesh->Draw();
            }
        }
    }

    // Check for OpenGL errors
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        std::cout << "[ERR][GL] OpenGL error code = " << err << std::endl;
    }

    // Re-enable culling
    glEnable(GL_CULL_FACE);

    if (firstRun || diagTimer >= 2.0f) {
        std::cout << "[RENDER_STAGE] island: drew " << drawnCount
                  << " parts, season=" << GetSeasonModeName() << std::endl;
        std::cout << "====================================" << std::endl;
        diagTimer = 0.0f;
        firstRun = false;
    }
}

void NclglRenderer::ShutdownIslandSystem() {
    std::cout << "[ISLAND] Shutting down island system...\n";

    // Delete colormap texture
    if (islandColormapTex) {
        glDeleteTextures(1, &islandColormapTex);
        islandColormapTex = 0;
    }

    // Delete spring part meshes
    for (IslandPart& part : islandSpringParts) {
        delete part.mesh;
    }
    islandSpringParts.clear();

    // Delete winter part meshes
    for (IslandPart& part : islandWinterParts) {
        delete part.mesh;
    }
    islandWinterParts.clear();

    currentIslandParts = nullptr;
    islandAssetsLoaded = false;

    // Delete snow shaders
    delete snowShader;
    snowShader = nullptr;
    delete snowDebugShader;
    snowDebugShader = nullptr;
    delete snowParticleShader;     // [STAGE-I]
    snowParticleShader = nullptr;

    // Delete snow mesh
    delete snowQuadMesh;
    snowQuadMesh = nullptr;

    // [STAGE-I] Delete snow VAO/VBO
    if (snowVAO) {
        glDeleteVertexArrays(1, &snowVAO);
        snowVAO = 0;
    }
    if (snowVBO) {
        glDeleteBuffers(1, &snowVBO);
        snowVBO = 0;
    }

    // Delete snow texture
    if (snowflakeTex) {
        glDeleteTextures(1, &snowflakeTex);
        snowflakeTex = 0;
    }

    std::cout << "[ISLAND] Shutdown complete\n";
}

// ============================================================================
// SNOW PARTICLE SYSTEM (Winter mode only)
// ============================================================================

float NclglRenderer::RandomFloat(float min, float max) {
    return min + static_cast<float>(rand()) / (static_cast<float>(RAND_MAX / (max - min)));
}

void NclglRenderer::RespawnSnowParticle(SnowParticle& p) {
    // Spawn in a wide area around camera for natural snow effect
    float rangeXZ = 12.0f;    // XZ range around camera (increased for more coverage)
    float spawnHeightAboveCam = 5.0f;  // Height above camera to spawn

    Vector3 camPos = camera ? camera->GetPosition() : Vector3(0, 2.0f, 5.0f);

    p.pos = Vector3(
        camPos.x + RandomFloat(-rangeXZ, rangeXZ),
        camPos.y + spawnHeightAboveCam + RandomFloat(0.0f, 3.0f),  // 5-8 units above camera
        camPos.z + RandomFloat(-rangeXZ, rangeXZ)
    );

    // Gentle downward velocity with slight horizontal wind
    p.vel = Vector3(
        RandomFloat(-0.2f, 0.2f),        // Gentle horizontal wind (X)
        -RandomFloat(0.5f, 0.8f),        // Moderate downward speed
        RandomFloat(-0.2f, 0.2f)         // Gentle horizontal wind (Z)
    );

    // Longer lifetime: 12-20 seconds
    p.life = RandomFloat(10.0f, 20.0f);
}

void NclglRenderer::InitSnowSystem() {
    if (snowInited) return;

    std::cout << "[SNOW] Initializing snow particle system...\n";

    // Load snowflake texture using stbi
    int width, height, channels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load("assets/textures/particles/snowflake.png",
                                    &width, &height, &channels, 4);  // Force RGBA

    if (!data) {
        std::cerr << "[SNOW][ERR] Failed to load snowflake texture: "
                  << stbi_failure_reason() << "\n";
        return;
    }

    std::cout << "[SNOW] Loaded snowflake texture (" << width << "x" << height
              << ", " << channels << " channels)\n";

    // Create OpenGL texture
    glGenTextures(1, &snowflakeTex);
    glBindTexture(GL_TEXTURE_2D, snowflakeTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    // Set texture parameters
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindTexture(GL_TEXTURE_2D, 0);
    stbi_image_free(data);

    std::cout << "[SNOW] Created OpenGL texture: " << snowflakeTex << "\n";

    // Load snow shader
    snowShader = new Shader("assets/shaders/SnowParticleVert.glsl",
                            "assets/shaders/SnowParticleFrag.glsl");

    if (!snowShader || !snowShader->LoadSuccess()) {
        std::cerr << "[SNOW][ERR] Failed to load snow shader\n";
        return;
    }

    std::cout << "[SNOW] Loaded snow shader\n";

    // Stage G: Load ultra-simple debug shader
    snowDebugShader = new Shader("SnowDebugSimpleVert.glsl",
                                  "SnowDebugSimpleFrag.glsl");

    if (!snowDebugShader || !snowDebugShader->GetProgram()) {
        std::cout << "[SNOW-G] Failed to load SnowDebugSimple shader!" << std::endl;
    } else {
        std::cout << "[SNOW-G] SnowDebugSimple shader loaded, program="
                  << snowDebugShader->GetProgram() << std::endl;
    }

    // [STAGE-I] Load real snow particle shader
    snowParticleShader = new Shader("assets/shaders/SnowParticle.vert",
                                    "assets/shaders/SnowParticle.frag");

    if (!snowParticleShader || !snowParticleShader->GetProgram()) {
        std::cout << "[SNOW-I] Failed to load SnowParticle shader!" << std::endl;
    } else {
        std::cout << "[SNOW-I] SnowParticle shader loaded, program="
                  << snowParticleShader->GetProgram() << std::endl;
    }

    // Create a simple quad mesh for particles
    // Vertices: position (x, y, z) + color (r, g, b, a) + texcoord (u, v)
    std::vector<Vector3> positions = {
        Vector3(-0.5f, -0.5f, 0.0f),  // Bottom-left
        Vector3( 0.5f, -0.5f, 0.0f),  // Bottom-right
        Vector3( 0.5f,  0.5f, 0.0f),  // Top-right
        Vector3(-0.5f,  0.5f, 0.0f)   // Top-left
    };

    std::vector<Vector4> colors = {
        Vector4(1.0f, 1.0f, 1.0f, 1.0f),  // White
        Vector4(1.0f, 1.0f, 1.0f, 1.0f),
        Vector4(1.0f, 1.0f, 1.0f, 1.0f),
        Vector4(1.0f, 1.0f, 1.0f, 1.0f)
    };

    std::vector<Vector2> texCoords = {
        Vector2(0.0f, 0.0f),  // Bottom-left
        Vector2(1.0f, 0.0f),  // Bottom-right
        Vector2(1.0f, 1.0f),  // Top-right
        Vector2(0.0f, 1.0f)   // Top-left
    };

    std::vector<Vector3> normals = {
        Vector3(0.0f, 0.0f, 1.0f),  // Forward
        Vector3(0.0f, 0.0f, 1.0f),
        Vector3(0.0f, 0.0f, 1.0f),
        Vector3(0.0f, 0.0f, 1.0f)
    };

    std::vector<Vector4> tangents = {
        Vector4(1.0f, 0.0f, 0.0f, 1.0f),  // Right
        Vector4(1.0f, 0.0f, 0.0f, 1.0f),
        Vector4(1.0f, 0.0f, 0.0f, 1.0f),
        Vector4(1.0f, 0.0f, 0.0f, 1.0f)
    };

    std::vector<Vector4> skinWeights = {
        Vector4(0.0f, 0.0f, 0.0f, 0.0f),
        Vector4(0.0f, 0.0f, 0.0f, 0.0f),
        Vector4(0.0f, 0.0f, 0.0f, 0.0f),
        Vector4(0.0f, 0.0f, 0.0f, 0.0f)
    };

    std::vector<Vector4i> skinIndices(4);  // Default constructor creates (0,0,0,0)

    std::vector<unsigned int> indices = {
        0, 1, 2,  // First triangle
        2, 3, 0   // Second triangle
    };

    std::vector<Mesh::SubMesh> submeshes;
    Mesh::SubMesh sm;
    sm.start = 0;
    sm.count = 6;  // 2 triangles * 3 vertices
    sm.base = 0;
    submeshes.push_back(sm);

    snowQuadMesh = Mesh::MeshFromVectors(positions, colors, texCoords, normals, tangents,
                                         skinWeights, skinIndices, indices, submeshes);

    std::cout << "[SNOW] Created quad mesh\n";

    // [STAGE-I] Initialize real snow particle system
    snowParticles.resize(SNOW_COUNT);

    // Spawn particles around island top
    const float PI = 3.14159265359f;
    for (int i = 0; i < SNOW_COUNT; ++i) {
        SnowParticle& p = snowParticles[i];

        float angle = RandomFloat(0.0f, 2.0f * PI);
        float radius = RandomFloat(0.0f, 1.6f);   // around water sphere
        float height = RandomFloat(1.2f, 2.4f);   // some height above sphere center

        p.pos = Vector3(
            cosf(angle) * radius,
            height,
            sinf(angle) * radius
        );

        // small downward velocity + slight horizontal drift
        p.vel = Vector3(
            RandomFloat(-0.1f, 0.1f),
            RandomFloat(-0.6f, -0.3f),
            RandomFloat(-0.1f, 0.1f)
        );

        p.life = RandomFloat(5.0f, 10.0f);  // lifetime
    }

    // [STAGE-I] Create VAO/VBO for snow particles
    glGenVertexArrays(1, &snowVAO);
    glGenBuffers(1, &snowVBO);

    glBindVertexArray(snowVAO);
    glBindBuffer(GL_ARRAY_BUFFER, snowVBO);
    glBufferData(GL_ARRAY_BUFFER, SNOW_COUNT * sizeof(Vector3), nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vector3), (void*)0);

    glBindVertexArray(0);

    std::cout << "[SNOW-I] Created VAO/VBO for " << SNOW_COUNT << " snow particles\n";

    snowInited = true;
    std::cout << "[SNOW-I] Initialization complete: " << SNOW_COUNT << " particles, tex=" << snowflakeTex << "\n";
}

void NclglRenderer::UpdateSnow(float dt) {
    if (!snowInited) return;

    // [STAGE-I] Simple loop physics
    const float sphereRadius = 1.5f; // use the same R as water sphere
    const float resetHeight  = 2.5f; // top boundary
    const float bottomY      = -0.2f; // below water sphere
    const float PI = 3.14159265359f;

    for (int i = 0; i < SNOW_COUNT; ++i) {
        SnowParticle& p = snowParticles[i];

        p.pos += p.vel * dt;

        // simple loop: if below bottom, respawn at top
        if (p.pos.y < bottomY) {
            float angle  = RandomFloat(0.0f, 2.0f * PI);
            float radius = RandomFloat(0.0f, sphereRadius * 1.3f);

            p.pos.x = cosf(angle) * radius;
            p.pos.z = sinf(angle) * radius;
            p.pos.y = resetHeight;
        }
    }

    // [STAGE-I] upload to GPU
    glBindBuffer(GL_ARRAY_BUFFER, snowVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0,
                    SNOW_COUNT * sizeof(Vector3),
                    snowParticles.data());
}

void NclglRenderer::RenderSnow() {
    // [STAGE-I] Only draw magenta debug quad if enabled (default OFF)
    if (!showSnowDebugQuad) {
        return;
    }

    // Stage G: Ultra-simple magenta debug quad - guaranteed visibility
    // Only called when geomMode == WaterSphere && season == Winter

    if (!snowDebugShader || !snowDebugShader->GetProgram() || !snowQuadMesh) {
        return;
    }

    // 1. Extreme GL state to ensure visibility
    glDisable(GL_DEPTH_TEST);   // No depth test - always on top
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);        // Fully opaque - no alpha issues

    glUseProgram(snowDebugShader->GetProgram());

    // 2. Pass view/proj matrices
    GLint locView  = glGetUniformLocation(snowDebugShader->GetProgram(), "viewMatrix");
    GLint locProj  = glGetUniformLocation(snowDebugShader->GetProgram(), "projMatrix");
    GLint locModel = glGetUniformLocation(snowDebugShader->GetProgram(), "modelMatrix");

    if (locView  >= 0) glUniformMatrix4fv(locView,  1, false, viewMatrix.values);
    if (locProj  >= 0) glUniformMatrix4fv(locProj,  1, false, projMatrix.values);

    // 3. Draw a huge magenta quad above the island
    //    y = 2.8 (higher than before), scale = 2.0 (very large)
    Vector3 snowPos(0.0f, 2.8f, 0.0f);
    Matrix4 model =
        Matrix4::Translation(snowPos) *
        Matrix4::Scale(Vector3(2.0f, 2.0f, 2.0f));

    if (locModel >= 0) glUniformMatrix4fv(locModel, 1, false, model.values);

    snowQuadMesh->Draw();

    glUseProgram(0);

    // 4. Restore default state
    glEnable(GL_DEPTH_TEST);
    // Note: Cull/blend state restored based on project defaults

    static int frameCount = 0;
    if ((frameCount++ % 120) == 0) {
        std::cout << "[SNOW-G] RenderSnowDebugSimple at (0, 2.8, 0), scale=2.0" << std::endl;
    }
}

// [STAGE-I] Draw real falling snow particles using point sprites
void NclglRenderer::DrawWinterSnow() {
    if (!snowInited || !snowParticleShader || !snowParticleShader->GetProgram()) {
        return;
    }

    if (season != SeasonMode::Winter) {
        return;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // keep depth test ON, but you may want depth mask OFF to avoid heavy overdraw
    glDepthMask(GL_TRUE);

    glUseProgram(snowParticleShader->GetProgram());

    // Set uniforms
    GLint locView = glGetUniformLocation(snowParticleShader->GetProgram(), "uView");
    GLint locProj = glGetUniformLocation(snowParticleShader->GetProgram(), "uProj");
    GLint locPointSize = glGetUniformLocation(snowParticleShader->GetProgram(), "uPointSize");

    if (locView >= 0) glUniformMatrix4fv(locView, 1, GL_FALSE, viewMatrix.values);
    if (locProj >= 0) glUniformMatrix4fv(locProj, 1, GL_FALSE, projMatrix.values);
    if (locPointSize >= 0) glUniform1f(locPointSize, 7.0f); // tweak

    glBindVertexArray(snowVAO);
    glDrawArrays(GL_POINTS, 0, SNOW_COUNT);
    glBindVertexArray(0);

    glUseProgram(0);
    glDisable(GL_BLEND);
}

// ============================================================================
// [STAGE-J] DAY/NIGHT TIME SYSTEM
// ============================================================================

void NclglRenderer::UpdateTimeOfDay(float dt) {
    if (autoTimeTransition) {
        timeOfDay += dt * dayNightSpeed;
        if (timeOfDay >= 1.0f) {
            timeOfDay -= 1.0f; // loop 0..1
        }
    }

    // Classic east-west sun orbit around waterSphereCenter
    const float PI = 3.14159265359f;
    float theta = 2.0f * PI * timeOfDay;

    Vector3 worldUp(0.0f, 1.0f, 0.0f);
    Vector3 east(1.0f, 0.0f, 0.0f);

    // Sun direction on a vertical plane aligned east-west
    Vector3 sunDir = east * cosf(theta) + worldUp * sinf(theta);
    sunDir.Normalise();

    sunWorldPos  = waterSphereCenter + sunDir * sunBody.orbitRadius;
    moonWorldPos = waterSphereCenter - sunDir * moonBody.orbitRadius; // opposite side

    // Day/night factor based on sun height relative to world up
    float lightHeight = sunDir.y; // dot(sunDir, worldUp) since both are normalized
    float dayFactor   = ClampValue(lightHeight * 0.5f + 0.5f, 0.0f, 1.0f); // [-1,1] -> [0,1]
    float dayMask     = smoothstep(0.1f, 0.6f, dayFactor);

    prevIsDay = isDay;
    isDay = (dayMask > 0.5f);

    if (isDay != prevIsDay) {
        std::cout << "[TIME] DayNightChange state=" << (isDay ? "DAY" : "NIGHT")
                  << " timeOfDay=" << timeOfDay << "\n";
    }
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

// ============================================================================
// [STAGE-K] AUTO CAMERA TRACK
// ============================================================================

Vector3 NclglRenderer::TrackPosition(float t) {
    // BoatOrbit camera: orbit around the island "boat" center.
    const float PI = 3.14159265359f;

    // Use configured water radius if available
    float waterRadius = 1.5f;
    if (waterRenderer) {
        waterRadius = waterRenderer->GetSettings().radius;
    }

    // Approximate island top height in world units
    float topHeight = islandTopHeight;
    if (topHeight <= 0.0f) {
        topHeight = waterRadius; // fallback if not configured
    }

    // Camera subject: roughly middle of the main top platform
    Vector3 boatCenter = islandRootPosition + Vector3(0.0f, 0.5f * topHeight, 0.0f);

    float orbitRadius = waterRadius * 2.0f;   // BoatOrbit radius
    float orbitPeriod = 20.0f;                // seconds per full orbit
    float angle       = 2.0f * PI * t / orbitPeriod;

    float x = boatCenter.x + cosf(angle) * orbitRadius;
    float z = boatCenter.z + sinf(angle) * orbitRadius;

    // Height: slightly above boat center, with a gentle bob
    float baseHeight  = boatCenter.y + 0.3f * waterRadius;
    float heightAmp   = 0.15f * waterRadius;
    float y           = baseHeight + heightAmp * sinf(angle * 0.6f);

    return Vector3(x, y, z);
}

Vector3 NclglRenderer::TrackLookAt() {
    // BoatOrbit camera always looks at boatCenter
    float waterRadius = 1.5f;
    if (waterRenderer) {
        waterRadius = waterRenderer->GetSettings().radius;
    }

    float topHeight = islandTopHeight;
    if (topHeight <= 0.0f) {
        topHeight = waterRadius;
    }

    Vector3 boatCenter = islandRootPosition + Vector3(0.0f, 0.5f * topHeight, 0.0f);
    return boatCenter;
}

void NclglRenderer::UpdateAutoCamera(float dt) {
    // Legacy auto camera disabled; use UpdateBoatOrbitCamera instead.
    (void)dt;
}

void NclglRenderer::UpdateBoatOrbitCamera(float dt) {
    if (!useAutoCamera || !camera || debugSnowOnlyMode) {
        return; // manual camera mode, no camera, or snow-only debug mode
    }

    // 1) Target point: center of the island "boat"
    // Aim a bit below the top so we see more of the island sides
    Vector3 boatCenter = islandRootPosition + Vector3(0.0f, 0.35f * islandTopHeight, 0.0f);

    // 2) Lazy init of orbit radius / height, based on island size
    if (autoCamOrbitRadius <= 0.0f) {
        float R = 1.5f;
        if (waterRenderer) {
            R = waterRenderer->GetSettings().radius;
        }

        // Use the water radius as a stable scale reference.
        // A slightly further radius with modest height gives a comfy 3/4 view.
        autoCamOrbitRadius  = 1.3f * R;
        autoCamHeightOffset = 0.22f * R;

        std::cout << "[CAMERA] BoatOrbit initialized (retuned): radius="
                  << autoCamOrbitRadius
                  << ", heightOffset=" << autoCamHeightOffset
                  << ", angularSpeed=" << autoCamAngularSpeed << " rad/s\n";
    }

    // 3) Advance angle
    autoCamAngle += autoCamAngularSpeed * dt;
    const float twoPI = 2.0f * 3.14159265359f;
    if (autoCamAngle > twoPI) {
        autoCamAngle -= twoPI;
    }

    // 4) Compute orbit position on a horizontal circle around the island
    float cx = boatCenter.x + autoCamOrbitRadius * cosf(autoCamAngle);
    float cz = boatCenter.z + autoCamOrbitRadius * sinf(autoCamAngle);
    float cy = boatCenter.y + autoCamHeightOffset;
    Vector3 camPosWorld(cx, cy, cz);

    camera->SetPosition(camPosWorld);
    camPos = camPosWorld;

    // 5) Look at the island center and update yaw/pitch
    Vector3 lookDir = boatCenter - camPosWorld;
    lookDir.Normalise();

    float yaw   = RadiansToDegrees(atan2f(-lookDir.x, -lookDir.z));
    float pitch = RadiansToDegrees(asinf(lookDir.y));

    camera->SetYaw(yaw);
    camera->SetPitch(pitch);
    camYaw = yaw;
    camPitch = pitch;
}
