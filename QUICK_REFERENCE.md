# Quick Reference Card

## 🎯 Integration Checklist

### Before Building
- [ ] Add all `.h`/`.cpp` files to VS project
- [ ] Verify shader files in `assets/shaders/`
- [ ] Add includes to `NclglRenderer.h`
- [ ] Add member variables to `NclglRenderer.h`
- [ ] Initialize subsystems in constructor
- [ ] Add cleanup in destructor
- [ ] Call `Init()` in `LoadAssets()`
- [ ] Add input handling in `UpdateScene()`
- [ ] Modify `RenderScene()` with stages

### After Building
- [ ] Check console for `[IBL_INIT] Completed`
- [ ] Test material switching (`1`/`2`)
- [ ] Test skybox switching (`F6`/`F7`)
- [ ] Test time-of-day (`F9`)
- [ ] Verify visual output (reflections, materials)

---

## 📁 File Locations

### Source Files
```
src/Renderer_NGL/
├── Materials.h/.cpp
├── IBLPrecompute.h/.cpp
├── SkyboxRenderer.h/.cpp
├── SceneRenderer.h/.cpp
└── PostFX.h/.cpp

src/Systems/
└── TimeOfDayManager.h/.cpp
```

### Shader Files
```
assets/shaders/
├── pbr_lit.vert/.frag
├── ibl_convolve_irradiance.vert/.frag
├── ibl_prefilter_env.vert/.frag
└── ibl_brdf_lut.vert/.frag
```

### Documentation
```
./
├── README_PBR_IBL_CUBEMAP.md    (Complete docs)
├── INTEGRATION_GUIDE.md          (Step-by-step)
├── IMPLEMENTATION_SUMMARY.md     (Checklist)
└── QUICK_REFERENCE.md            (This file)
```

---

## 🎮 Controls

| Key | Action |
|-----|--------|
| `1` | Next material |
| `2` | Previous material |
| `F6` | Next skybox |
| `F7` | Previous skybox |
| `F9` | Cycle time scale |
| `WASD` | Move camera |
| `Mouse` | Rotate camera |

---

## 📋 Log Tags

| Tag | Purpose |
|-----|---------|
| `[IBL_INIT]` | IBL precompute progress |
| `[IBL_RENDER]` | IBL render operations |
| `[PBR_SHADER]` | PBR shader status |
| `[RENDER_STAGE]` | Render pipeline stages |
| `[TIME]` | Time-of-day changes |
| `[ERROR]` | Error messages |
| `[MATERIAL]` | Material switching |
| `[SKYBOX]` | Skybox operations |

---

## 🔧 Key Classes

### MaterialManager
```cpp
MaterialManager* materialManager = new MaterialManager();
materialManager->NextPreset();
materialManager->UploadToShader(shaderProgram);
```

### IBLPrecompute
```cpp
IBLPrecompute* ibl = new IBLPrecompute();
ibl->Init();
ibl->PrecomputeFromCubemap(cubemapTexture);
GLuint irradiance = ibl->GetIrradianceMap();
GLuint prefilter = ibl->GetPrefilterMap();
GLuint brdf = ibl->GetBRDFLUT();
```

### SkyboxRenderer
```cpp
SkyboxRenderer* skybox = new SkyboxRenderer();
skybox->Init();
skybox->LoadCubemapByName("envmap_interstellar");
skybox->Render(viewMatrix, projMatrix);
```

### SceneRenderer
```cpp
SceneRenderer* scene = new SceneRenderer();
scene->Init();
scene->Render(viewMatrix, projMatrix, camPos,
              materialManager, irradiance, prefilter, brdf,
              lightPos, lightColor, lightIntensity);
```

### TimeOfDayManager
```cpp
TimeOfDayManager* tod = new TimeOfDayManager();
tod->Update(deltaTime);
tod->CycleTimeScale();
Vector3 lightColor = tod->GetLightColor();
float intensity = tod->GetLightIntensity();
```

---

## 🐛 Common Issues

### Black Screen
- Check shader compilation errors in console
- Verify shader files exist
- Check cubemap loaded correctly

### No Reflections
- Verify `[IBL_INIT] Completed` in console
- Check IBL texture IDs are non-zero
- Ensure IBL uniforms uploaded to shader

### Compilation Error
- Verify all files added to VS project
- Check include paths are correct
- Rebuild solution (Clean + Build)

### Crash on Startup
- Check all pointers initialized to `nullptr`
- Verify `new` called before `Init()`
- Use debugger to find null pointer access

---

## 📊 Expected Performance

| Operation | Time | Frequency |
|-----------|------|-----------|
| IBL Precompute | ~1.2s | Per environment |
| Skybox Render | ~0.1ms | Per frame |
| Scene Render | ~0.5ms | Per frame |
| Total Frame | < 1ms | 1000+ FPS |

---

## 🎨 Material Presets

| Preset | Metallic | Roughness | Albedo |
|--------|----------|-----------|--------|
| Gold | 1.0 | 0.2 | (1.0, 0.77, 0.34) |
| Plastic | 0.0 | 0.5 | (0.8, 0.1, 0.1) |
| RoughMetal | 1.0 | 0.8 | (0.7, 0.7, 0.7) |
| SmoothPlastic | 0.0 | 0.1 | (0.1, 0.5, 0.9) |

---

## 🔬 Shader Uniforms

### pbr_lit.frag
```glsl
// Material
uniform vec3 uMaterialAlbedo;
uniform float uMaterialMetallic;
uniform float uMaterialRoughness;
uniform float uMaterialAO;

// Lighting
uniform vec3 uCamPos;
uniform vec3 uLightPos;
uniform vec3 uLightColor;
uniform float uLightIntensity;

// IBL
uniform samplerCube uIrradianceMap;  // Texture unit 0
uniform samplerCube uPrefilterMap;    // Texture unit 1
uniform sampler2D uBRDFLUT;           // Texture unit 2
```

---

## 📐 IBL Texture Specs

| Texture | Size | Format | Mips | Purpose |
|---------|------|--------|------|---------|
| Irradiance | 32×32 | RGBA16F | 1 | Diffuse IBL |
| Prefilter | 128×128 | RGBA16F | 5 | Specular IBL |
| BRDF LUT | 512×512 | RG16F | 1 | Split-sum |

---

## 🚨 Critical Notes

1. **Call `Init()` before use**: All subsystems require initialization
2. **Check `LoadSuccess()`**: Verify shaders loaded before using
3. **Non-zero textures**: Check texture IDs before binding
4. **Edge-triggered input**: Use prev state variables for key presses
5. **F6/F7 recompute**: Always trigger IBL recompute on skybox change

---

## 💡 Tips

- **Performance**: Disable `[RENDER_STAGE]` logs for production
- **Debugging**: Use `glGetError()` after OpenGL calls
- **Testing**: Start with Gold material (easiest to see reflections)
- **Verification**: Switch skybox to see IBL update visually
- **Optimization**: Reduce IBL sample counts if precompute too slow

---

## 📞 Help

If issues persist:
1. Check `INTEGRATION_GUIDE.md` for detailed steps
2. Review `README_PBR_IBL_CUBEMAP.md` troubleshooting section
3. Verify console logs match expected output
4. Compare your code against integration examples

---

**Generated with Claude Code** 🤖
