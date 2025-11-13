# Integration Guide: PBR+IBL Subsystems

This guide provides **step-by-step instructions** to integrate the new PBR+IBL subsystems into your existing `NclglRenderer` class.

---

## Step 1: Add Files to Visual Studio Project

### Add Source Files
1. Open Visual Studio project
2. Right-click `src/Renderer_NGL` filter → **Add → Existing Item**
3. Select and add:
   - `Materials.h` + `Materials.cpp`
   - `IBLPrecompute.h` + `IBLPrecompute.cpp`
   - `SkyboxRenderer.h` + `SkyboxRenderer.cpp`
   - `SceneRenderer.h` + `SceneRenderer.cpp`
   - `PostFX.h` + `PostFX.cpp`

4. Right-click `src/Systems` filter (or create it) → **Add → Existing Item**
5. Add:
   - `TimeOfDayManager.h` + `TimeOfDayManager.cpp`

### Verify Shader Files
Ensure these shader files exist in `assets/shaders/`:
- `pbr_lit.vert` + `pbr_lit.frag`
- `ibl_convolve_irradiance.vert` + `ibl_convolve_irradiance.frag`
- `ibl_prefilter_env.vert` + `ibl_prefilter_env.frag`
- `ibl_brdf_lut.vert` + `ibl_brdf_lut.frag`

---

## Step 2: Modify `NclglRenderer.h`

### Add Includes (after existing includes)
```cpp
// New subsystem includes
#include "Materials.h"
#include "IBLPrecompute.h"
#include "SkyboxRenderer.h"
#include "SceneRenderer.h"
#include "PostFX.h"
#include "../Systems/TimeOfDayManager.h"
```

### Add Member Variables (in `protected:` section)
```cpp
// New subsystems
MaterialManager* materialManager;
IBLPrecompute* iblPrecompute;
SkyboxRenderer* skyboxRenderer;
SceneRenderer* sceneRenderer;
PostFX* postFX;
TimeOfDayManager* timeOfDay;

// Input state for material switching
bool prevKeyState1;
bool prevKeyState2;
bool prevKeyStateF9;
```

---

## Step 3: Modify `NclglRenderer.cpp` Constructor

### Add Initializers
In the **constructor initializer list**, add:
```cpp
, materialManager(nullptr)
, iblPrecompute(nullptr)
, skyboxRenderer(nullptr)
, sceneRenderer(nullptr)
, postFX(nullptr)
, timeOfDay(nullptr)
, prevKeyState1(false)
, prevKeyState2(false)
, prevKeyStateF9(false)
```

### Allocate Subsystems
In the **constructor body**, add:
```cpp
// Allocate subsystems
materialManager = new MaterialManager();
iblPrecompute = new IBLPrecompute();
skyboxRenderer = new SkyboxRenderer();
sceneRenderer = new SceneRenderer();
postFX = new PostFX();
timeOfDay = new TimeOfDayManager();
```

---

## Step 4: Modify Destructor

In `~NclglRenderer()`, add cleanup **before** existing deletions:
```cpp
// Delete subsystems
delete materialManager;
delete iblPrecompute;
delete skyboxRenderer;
delete sceneRenderer;
delete postFX;
delete timeOfDay;
```

---

## Step 5: Initialize Subsystems in `InitializeAssets()` or `LoadAssets()`

Find the function where you load shaders/textures (likely `LoadAssets()` or `InitializeAssets()`).

### Add After Shader Loading
```cpp
// Initialize subsystems
std::cout << "\n========================================\n";
std::cout << "[SUBSYSTEM] Initializing PBR+IBL subsystems\n";
std::cout << "========================================\n";

// Initialize skybox renderer
skyboxRenderer->Init();

// Initialize IBL precompute
iblPrecompute->Init();

// Precompute IBL from current skybox
if (skyboxRenderer->GetCurrentCubemap() != 0) {
    iblPrecompute->PrecomputeFromCubemap(skyboxRenderer->GetCurrentCubemap());
}

// Initialize scene renderer
sceneRenderer->Init();

// Initialize post-FX
Vector2 screenSize = window.GetScreenSize();
postFX->Init(static_cast<int>(screenSize.x), static_cast<int>(screenSize.y));

std::cout << "[SUBSYSTEM] All subsystems initialized\n";
std::cout << "========================================\n\n";
```

---

## Step 6: Add Input Handling in `UpdateScene()`

Find the `UpdateScene()` function and add **after** existing input handling:

```cpp
// Material switching (keys 1/2)
bool currentKey1 = Window::GetKeyboard()->KeyDown(KEYBOARD_1);
bool currentKey2 = Window::GetKeyboard()->KeyDown(KEYBOARD_2);

if (currentKey1 && !prevKeyState1) {
    materialManager->NextPreset();
}
if (currentKey2 && !prevKeyState2) {
    materialManager->PreviousPreset();
}

prevKeyState1 = currentKey1;
prevKeyState2 = currentKey2;

// Time-of-day toggle (F9)
bool currentKeyF9 = Window::GetKeyboard()->KeyDown(KEYBOARD_F9);
if (currentKeyF9 && !prevKeyStateF9) {
    timeOfDay->CycleTimeScale();
}
prevKeyStateF9 = currentKeyF9;

// Update time-of-day
timeOfDay->Update(msec * 0.001f);

// Skybox switching with IBL recompute (F6/F7)
// NOTE: If you have existing F6/F7 logic, modify it to call:
if (/* F6 pressed */) {
    skyboxRenderer->NextCubemap();
    if (skyboxRenderer->GetCurrentCubemap() != 0) {
        std::cout << "[IBL_INIT] Recomputing IBL for new skybox\n";
        iblPrecompute->PrecomputeFromCubemap(skyboxRenderer->GetCurrentCubemap());
    }
}
if (/* F7 pressed */) {
    skyboxRenderer->PreviousCubemap();
    if (skyboxRenderer->GetCurrentCubemap() != 0) {
        std::cout << "[IBL_INIT] Recomputing IBL for new skybox\n";
        iblPrecompute->PrecomputeFromCubemap(skyboxRenderer->GetCurrentCubemap());
    }
}
```

---

## Step 7: Modify `RenderScene()`

**Replace** the existing `RenderScene()` implementation with:

```cpp
void NclglRenderer::RenderScene() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Update matrices
    viewMatrix = camera->BuildViewMatrix();
    Vector2 screenSize = window.GetScreenSize();
    projMatrix = Matrix4::Perspective(1.0f, 10000.0f,
        screenSize.x / screenSize.y, 45.0f);

    // [RENDER_STAGE] Skybox
    std::cout << "[RENDER_STAGE] Skybox\n";
    if (skyboxRenderer->IsEnabled()) {
        skyboxRenderer->Render(viewMatrix, projMatrix);
    }

    // [RENDER_STAGE] Scene (PBR)
    std::cout << "[RENDER_STAGE] Scene (PBR)\n";
    Vector3 camPos = camera->GetPosition();
    Vector3 lightPos = timeOfDay->GetLightDirection() * -10.0f;  // Convert direction to position
    Vector3 lightColor = timeOfDay->GetLightColor();
    float lightIntensity = timeOfDay->GetLightIntensity();

    sceneRenderer->Render(
        viewMatrix, projMatrix, camPos,
        materialManager,
        iblPrecompute->GetIrradianceMap(),
        iblPrecompute->GetPrefilterMap(),
        iblPrecompute->GetBRDFLUT(),
        lightPos, lightColor, lightIntensity
    );

    // [RENDER_STAGE] PostFX
    std::cout << "[RENDER_STAGE] PostFX\n";
    postFX->Apply();

    // Swap buffers
    SwapBuffers();
}
```

**NOTE**: If you want to keep existing debug rendering (axes, FPS, etc.), integrate them into the appropriate stages.

---

## Step 8: Build and Test

### Build
1. Press **F7** or **Build → Build Solution**
2. Check for compilation errors
3. If errors occur, verify:
   - All includes are correct
   - All files are added to project
   - Header guards are in place

### Run
1. Press **F5** or **Debug → Start Debugging**
2. Verify console output shows:
   ```
   [IBL_INIT] Started
   [IBL_INIT] Source=cubemap (six-face)
   [IBL_INIT] Irradiance done (size=32)
   [IBL_INIT] Prefilter done (mips=5)
   [IBL_INIT] BRDF LUT done
   [IBL_INIT] Completed (time=XXXXms)
   ```

3. Test controls:
   - `1`/`2`: Switch materials (see console logs)
   - `F6`/`F7`: Switch skybox (see IBL recompute logs)
   - `F9`: Cycle time scale (see time logs)

---

## Step 9: Verify Visual Output

### Expected Behavior
1. **Sphere**: Rendered with current material preset
   - Gold: Metallic with sharp reflections
   - Plastic: Diffuse with medium glossiness
2. **Plane**: Blue plastic ground
3. **Skybox**: Visible in background
4. **IBL**: Reflections match skybox environment

### Screenshots
Take two screenshots:
1. **Gold material, roughness=0.2**: Sharp environment reflections
2. **RoughMetal, roughness=0.8**: Blurred reflections

---

## Troubleshooting

### Compilation Errors

#### "Cannot open include file: 'Materials.h'"
- **Fix**: Verify file path in `#include` matches actual location
- Check that file is added to VS project

#### "Unresolved external symbol"
- **Fix**: Ensure `.cpp` files are added to project, not just `.h`
- Rebuild solution (Clean + Build)

### Runtime Errors

#### Black screen
- **Check**: Console for shader compilation errors
- **Verify**: Shader files exist in `assets/shaders/`
- **Test**: Disable skybox to isolate issue

#### No IBL reflections
- **Check**: Console for `[IBL_INIT] Completed` message
- **Verify**: Cubemap texture loaded correctly
- **Debug**: Print texture IDs to verify non-zero values

#### Crash on startup
- **Check**: All pointers initialized to `nullptr` in constructor
- **Verify**: Subsystems allocated with `new` before `Init()` calls
- **Debug**: Use breakpoints in constructor/destructor

---

## Optional: Disable Debug Logs

If `[RENDER_STAGE]` logs cause performance issues, wrap them in a flag:

```cpp
#define ENABLE_RENDER_STAGE_LOGS 0

#if ENABLE_RENDER_STAGE_LOGS
    std::cout << "[RENDER_STAGE] Skybox\n";
#endif
```

---

## Next Steps

After successful integration:
1. **Add more environments**: Place additional cubemaps in `assets/textures/`
2. **Tune materials**: Adjust roughness/metallic values for different looks
3. **Extend scene**: Add more meshes (cubes, torus, etc.)
4. **Implement post-FX**: Add bloom, DOF, or SSR to `PostFX.cpp`
5. **Optimize**: Profile and reduce IBL sample counts if needed

---

**Generated with Claude Code** 🤖
