#pragma once
#include "Window.h"
#include "Shader.h"
#include "Mesh.h"
#include "Camera.h"
#include "Matrix4.h"
#include <vector>

// Forward declarations
class UnitCube;
struct GLTFScene;
class WaterRenderer;
class Buoyancy;

// Helper macro for checking OpenGL errors
#define CHECK_GL_ERROR(stage) NclglRenderer::CheckGLError(__FILE__, __LINE__, stage)

// Shading mode enum
enum class ShadingMode {
    VertexColor = 0,
    Textured = 1,
    Lighting = 2
};

// Geometry mode enum - controls which primary model is rendered
enum class GeometryMode {
    WaterSphere = 0,
    Helmet,
    TestSphere,
    Cube,
    Count  // Total number of modes
};

// Season mode enum - controls island appearance in WaterSphere mode
enum class SeasonMode {
    Spring = 0,
    Winter
};

class NclglRenderer: public OGLRenderer {
public:
    NclglRenderer(Window& parent);
    virtual ~NclglRenderer(void);

    void UpdateScene(float msec);
    void RenderScene();

    // Must be called after GLAD is initialized
    void InitializeAssets();
    void CompletePostContextInit();  // Deprecated: use InitializeAssets() instead

    // Static helper for error checking
    static void CheckGLError(const char* file, int line, const char* stage);

protected:
    void InitGL();
    void LoadAssets();
    void InitMinimalTrianglePipeline();
    void DestroyMinimalTrianglePipeline();
    void RenderMinimalTriangle();
    void PerformRenderSelfCheck();

    // Input handling
    void HandleKeyboardInput(float msec);
    void HandleCameraMovement(float msec);
    void ResetCamera();

    // Coordinate axis rendering
    void RenderCoordinateAxes();
    void InitCoordinateAxes();
    void DestroyCoordinateAxes();

    // FPS display
    void UpdateFPSDisplay(float deltaTime);

    // Material system
    void CreateProceduralTexture();
    void LoadPBRTextures();
    void PrintActiveUniforms(GLuint program);
    void RenderCubeWithCurrentShader();
    void RenderSphere();

    // Post-processing
    void CreatePostProcessFBO();

    Window& window;
    Camera* camera;

    // Split-screen support
    bool    splitScreenEnabled;
    Camera* secondaryCamera;

    // Split-screen toggle key: prefers 9, fallback 8 if needed
    int     splitScreenToggleKey;

    // Multiple shaders for different modes
    Shader* shader;              // Basic/VertexColor shader
    Shader* lightingShader;      // Phong lighting shader
    Shader* texturedShader;      // Textured shader
    Shader* postProcessShader;   // Post-process shader
    Shader* pbrShader;           // PBR shader (Cook-Torrance)
    Shader* normalDebugShader;   // Normal visualization shader (debug)

    Mesh* mesh;          // Cube mesh
    Mesh* sphereMesh;    // UV Sphere mesh
    Mesh* screenQuad;    // For post-processing

    Matrix4 projMatrix;
    Matrix4 viewMatrix;
    Matrix4 modelMatrix;

    float   rotation;

    bool    useMinimalPipeline;
    bool    minimalPipelineReady;
    bool    pendingPostInit;
    GLuint  minimalProgram;
    GLuint  minimalVAO;
    GLuint  minimalVBO;

    // Interactive state
    bool    wireframeMode;
    bool    depthTestEnabled;
    int     cullFaceMode;  // 0=off, 1=back, 2=front
    bool    showFpsInTitle;

    // FPS tracking
    float   fpsAccumulator;
    int     fpsFrameCount;
    float   lastFPS;

    // Camera control (Unity-style Free Fly)
    Vector3 camPos;              // World position
    float   camYaw;              // Yaw angle (degrees, Y-axis rotation)
    float   camPitch;            // Pitch angle (degrees, X-axis rotation)
    float   moveSpeed;           // Base movement speed
    float   moveSpeedFast;       // Fast movement speed (Shift)
    float   moveSpeedSlow;       // Slow movement speed (Ctrl)
    float   mouseSensitivity;    // Mouse rotation sensitivity

    // Coordinate axes
    GLuint  axesVAO;
    GLuint  axesVBO;
    Shader* axesShader;
    bool    axesReady;

    // Material & Lighting system
    ShadingMode currentShadingMode;
    bool    lightingEnabled;
    float   shininess;
    Vector3 lightPosition;
    Vector3 lightColor;
    float   lightIntensity;      // Light intensity multiplier

    // Texture system
    GLuint  proceduralTexture;
    bool    useTexture;
    int     textureFilterMode;  // 0=NEAREST, 1=LINEAR
    int     textureWrapMode;    // 0=REPEAT, 1=CLAMP

    // Post-processing
    bool    postProcessEnabled;
    bool    postProcessFBOReady;  // FBO completeness check
    int     postProcessMode;      // 0=none, 1=grayscale, 2=invert
    GLuint  postProcessFBO;
    GLuint  postProcessTexture;
    GLuint  postProcessDepthRBO;

    // PBR System
    bool    usePBR;              // Toggle between Phong and PBR
    bool    useNormalMap;        // Toggle normal mapping
    bool    useGammaCorrection;  // Toggle gamma correction
    bool    renderSphere;        // Toggle between Cube and Sphere

    // PBR Rendering Parameters
    float   exposure;            // Exposure multiplier for tone mapping
    int     toneMappingMode;     // 0=Reinhard, 1=ACES
    float   ambientStrength;     // Ambient/IBL approximation strength
    bool    useManualGamma;      // Manual gamma correction (when FRAMEBUFFER_SRGB disabled)
    bool    invertNormalGreen;   // Invert normal map G channel (DX ↔ OpenGL)
    bool    useSRGBFramebuffer;  // Enable GL_FRAMEBUFFER_SRGB

    // PBR Textures (Metal053B)
    GLuint  pbrAlbedoTex;        // sRGB Color map
    GLuint  pbrNormalTex;        // Tangent-space normal (OpenGL)
    GLuint  pbrMetalTex;         // Metalness [0,1]
    GLuint  pbrRoughTex;         // Roughness [0,1]

    // IBL System
    bool    useIBL;              // Toggle IBL (F5)
    bool    showSkybox;          // Toggle skybox display (F6)
    bool    skyUseSixFace;       // Toggle skybox source: true=six-face cubemap, false=envCubeMap (F7)
    GLuint  skyboxCube6;         // Six-face cubemap texture (loaded from folder)
    GLuint  envEquirectTex;      // HDR equirectangular 2D texture
    GLuint  envCubeMap;          // Environment cubemap (128^2 RGB16F)
    GLuint  irradianceCube;      // Irradiance cubemap (32^2 RGB16F)
    GLuint  prefilterCube;       // Prefiltered cubemap (128^2 RGB16F + mips)
    GLuint  brdfLUT;             // BRDF LUT (512^2 RG16F 2D)
    GLuint  captureFBO;          // Capture FBO for cubemap rendering
    GLuint  captureRBO;          // Capture RBO for depth
    Matrix4 captureViews[6];     // Six face view matrices
    Matrix4 captureProj;         // 90-degree projection
    Shader* shEquirect2Cube;     // Equirect to cubemap shader
    Shader* shIrradiance;        // Irradiance convolution shader
    Shader* shPrefilter;         // Prefilter shader
    Shader* shBRDF;              // BRDF integration shader
    Shader* skyboxShader;        // Skybox rendering shader
    Mesh*   cubeMesh;            // Unit cube for cubemap capture (deprecated)

    // [STAGE-J] Time-of-day system (0.0 = day, 1.0 = night, loops)
    float timeOfDay;             // Current time (0..1, loops)
    float dayNightSpeed;         // Speed of time progression (default 0.05 = 20sec cycle)
    bool autoTimeTransition;     // Auto-advance time (T key toggle)

    // [STAGE-J] Day/Night Skybox Mode
    enum class SkyboxMode {
        LegacySingle = 0,        // existing behavior (env cube / six-face)
        DayNightBlend = 1        // new day/night blended cubemaps
    };
    SkyboxMode skyboxMode;       // Current skybox mode (F6 toggle)
    GLuint cubeMapDay;           // Day skybox cubemap from cross PNG
    GLuint cubeMapNight;         // Night skybox cubemap from cross PNG
    Shader* skyboxDayNightShader; // Day/night blending shader

    // [STAGE-J] Celestial Bodies (Sun & Moon)
    struct CelestialBody {
        Mesh*   mesh = nullptr;
        Vector3 color;
        float   orbitRadius = 4.0f;
        float   scale = 0.3f;
    };
    CelestialBody sunBody;
    CelestialBody moonBody;
    Vector3 sunWorldPos;         // Current sun position
    Vector3 moonWorldPos;        // Current moon position
    Shader* celestialShader;     // Toon shader for sun/moon
    UnitCube* unitCube;          // Unit cube for skybox and IBL capture

    // [STAGE-K] Day/Night Switch
    bool isDay;                  // Current day/night state (driven by sun direction / timeOfDay)
    bool prevIsDay;              // Previous frame state for detecting transitions
    GLuint currentCubeMap;       // Currently active skybox (cubeMapDay or cubeMapNight)

    // [STAGE-K] Auto Camera Track
    bool useAutoCamera;          // Auto camera track mode (key 3 toggle)
    float camTrackT;             // Time parameter for camera track path
    float autoCamAngle;          // current orbit angle in radians
    float autoCamOrbitRadius;    // orbit radius around island
    float autoCamHeightOffset;   // camera height above island center
    float autoCamAngularSpeed;   // radians per second

    // glTF Model System
    bool    renderHelmet;        // Toggle to render DamagedHelmet (key 5)
    Mesh*   helmetMesh;          // DamagedHelmet mesh (raw pointer into helmetScene)
    GLTFScene* helmetScene;      // GLTF scene data (owns the mesh)
    GLuint  helmetAlbedoTex;     // Helmet albedo
    GLuint  helmetNormalTex;     // Helmet normal
    GLuint  helmetMetalRoughTex; // Helmet metallic-roughness
    GLuint  helmetAOTex;         // Helmet ambient occlusion
    GLuint  helmetEmissiveTex;   // Helmet emissive

    // Input system - edge-triggered with debouncing
    bool    prevKeyStateF5;
    bool    prevKeyStateF6;
    bool    prevKeyStateF7;
    bool    prevKeyStateF8;
    bool    prevKeyStateF9;      // Edge-triggered for snow debug mode
    bool    prevKeyState4;       // Edge-triggered for geometry mode cycling
    bool    prevKeyState5;       // Edge-triggered for season mode cycling
    float   keyDebounceTimer;
    const float KEY_DEBOUNCE_TIME = 0.2f;  // 200ms debounce

    // FBO binding deduplication
    GLuint  currentBoundFBO;
    void    BindFBO(GLuint fbo);
    void    BindFBO(GLenum target, GLuint fbo);  // [FIX] Overload with explicit target

    // IBL Methods
    void LoadHDRToTexture2D(const std::string& path);
    void CreateCaptureFBO();
    void CaptureToCubemap(Shader* shader, GLuint targetCubemap, int resolution, bool generateMips = false);
    void IBL_Precompute();
    void IBL_ValidateTextures();  // Debug validation for IBL textures
    void RenderSkybox();
    void LoadDamagedHelmet();
    void RenderHelmet();

    // Helper to sync PBR uniforms every frame
    void SyncPBRUniforms();

    // Geometry Mode System
    GeometryMode geomMode;       // Current primary geometry being rendered
    const char* GetGeometryModeName() const;  // Helper to get mode name for display

    // Water System
    WaterRenderer* waterRenderer;
    Buoyancy* buoyancy;
    bool showWater;              // Toggle water rendering
    bool waterWireframe;         // Water wireframe mode (H key)
    bool waterDebugFlat;         // Water flat shading debug (J key)
    bool waterSphereNoCull;      // [STAGE-I] Disable culling for water sphere (F10)
    Vector3 waterSphereCenter;   // World-space center of water sphere (for foam/equator/camera)
    void InitWaterSystem();
    void RenderWater();
    void ShutdownWaterSystem();

    // Island System (WaterSphere mode only)
    SeasonMode season;           // Current season mode
    const char* GetSeasonModeName() const;  // Helper to get season name

    // Island part structure with local transform
    struct IslandPart {
        Mesh*   mesh;
        Matrix4 localTransform;  // Local position/rotation/scale
    };

    // Island resources
    GLuint islandColormapTex;    // Single colormap texture for all island parts
    bool islandAssetsLoaded;     // Flag to prevent reloading

    // Island submesh storage (parts with transforms)
    std::vector<IslandPart> islandSpringParts;
    std::vector<IslandPart> islandWinterParts;
    std::vector<IslandPart>* currentIslandParts;  // Points to active season's parts

    // Island animation parameters
    float islandScale;           // Overall scale factor
    float islandBaseLift;        // Base elevation above sphere surface (ratio * R)
    float islandSubmergeDepth;   // Depth to submerge into water surface (ratio * R, negative offset)
    float islandContactTweak;    // Additional world-space offset to fine-tune contact (world units)
    float islandBobAmp;          // Vertical bobbing amplitude
    float islandBobHz;           // Vertical bobbing frequency (Hz)
    float islandTiltDeg;         // Tilt angle amplitude (degrees)
    float islandTiltHz;          // Tilt frequency (Hz)
    float islandYawDegPerSec;    // Rotation speed (deg/sec)
    float islandYawAccumulator;  // Accumulated yaw rotation
    float islandGlobalTime;      // Time accumulator for island animations
    float islandWobbleTime;      // Unified phase parameter for wobble
    Vector3 islandRootPosition;  // World-space root position of the island "boat"
    Matrix4 islandRootMatrix;    // World-space root transform (T * R * S)
    float   islandTopHeight;     // Approximate height of top platform (world units)

    // Normal visualization
    bool showNormals;            // Toggle normal visualization (N key)

    // Coordinate axes display
    bool showAxes;               // Toggle coordinate axes display (0 key)

    // Snow particle system (Winter mode only)
    struct SnowParticle {
        Vector3 pos;
        Vector3 vel;
        float   life;   // Remaining lifetime in seconds
    };
    std::vector<SnowParticle> snowParticles;
    GLuint snowflakeTex;
    Shader* snowShader;
    Shader* snowDebugShader;     // Stage G: ultra-simple snow debug shader
    Shader* snowParticleShader;  // [STAGE-I] Real snow particle point sprite shader
    Mesh* snowQuadMesh;          // Single quad for snow particles
    GLuint snowVAO;              // [STAGE-I] VAO for snow particle positions
    GLuint snowVBO;              // [STAGE-I] VBO for snow particle positions
    bool snowInited;
    bool debugSnowOnlyMode;      // DEBUG: Only render snow, freeze camera
    bool debugFreezeIslandBob;   // DEBUG: Disable island bobbing for camera testing
    bool showSnowDebugQuad;      // [STAGE-I] Show magenta debug quad (F9)
    static const int SNOW_COUNT = 600; // [STAGE-I] Number of snow particles

    // Island methods
    Mesh* LoadIslandOBJ(const std::string& path);  // Simple OBJ loader for island models
    void InitIslandAssets();                 // Load colormap and OBJ models once
    void BuildIslandSceneGraph();            // Rebuild active mesh list based on season
    void DrawIslandOnWaterSphere(float dt);  // Render island with animation
    void ShutdownIslandSystem();             // Cleanup island resources

    // Snow system methods
    void InitSnowSystem();                   // Initialize snow particles and texture
    void RespawnSnowParticle(SnowParticle& p);  // Reset a single particle to initial state
    void UpdateSnow(float dt);               // Update all snow particles
    void RenderSnow();                       // Render magenta debug quad (F9 toggle)
    void DrawWinterSnow();                   // [STAGE-I] Draw real falling snow particles
    float RandomFloat(float min, float max); // Helper for random values

    // [STAGE-J] Day/Night and Celestial System
    GLuint CreateCubeMapFromVerticalCross(const std::string& filename);  // Load cross PNG to cubemap
    void UpdateTimeOfDay(float dt);          // Update time-of-day with auto-transition
    void DrawCelestialBodies();              // Render sun and moon orbiting the water sphere

    // [STAGE-K] Auto Camera Track
    Vector3 TrackPosition(float t);          // Compute camera position on track path
    Vector3 TrackLookAt();                   // Get camera look-at target for auto track
    void UpdateAutoCamera(float dt);         // Update auto camera track
    void UpdateBoatOrbitCamera(float dt);    // New simple orbit camera around island
};
