# Water Sphere + Floating Cube System

## Overview

This system implements a physically-based water sphere with convincing Fresnel reflections/refractions and a floating cube with buoyancy physics.

## Features

### Water Sphere Rendering
- **Triplanar Normal Mapping**: Eliminates UV seams by sampling normal maps from 3 orthogonal planes
- **Dual Scrolling Normal Maps**: Two normal maps (WaterNM1, WaterNM2) scroll at different speeds for dynamic ripples
- **Fresnel-Schlick Reflections**: Physically-based Fresnel term (F0 ≈ 0.02 for water)
- **Environment Cubemap Reflections**: Samples prefiltered IBL cubemap for realistic reflections
- **Beer-Lambert Absorption**: Approximates underwater light absorption with depth-dependent attenuation
- **Irradiance-Based Refraction**: Uses IBL irradiance map for diffuse underwater lighting

### Buoyancy System
- **Spherical Wave Displacement**: Procedural waves defined by amplitude, frequency, and phase
- **Spring-Damper Physics**: Smooth bobbing motion with configurable stiffness and damping
- **Surface Normal Alignment**: Cube tilts to match local water surface normal
- **Dual Wave Synthesis**: Combines two waves with different parameters for complex motion

## Implementation Details

### Water Shader Pipeline

**Vertex Shader** (`water_sphere.vert`):
- Transforms sphere mesh to world space
- Passes world position and normal to fragment shader

**Fragment Shader** (`water_sphere.frag`):
1. **Triplanar Normal Sampling**:
   - Samples normal maps from XY, XZ, YZ planes
   - Blends based on world normal
   - Applies time-based scrolling for animation

2. **Fresnel Calculation**:
   ```glsl
   float fresnel = F0 + (1 - F0) * pow(1 - NdotV, 5)
   ```

3. **Reflection**: Samples prefiltered environment map along reflection vector

4. **Refraction**:
   - Calculates ray-sphere thickness
   - Applies Beer-Lambert: `atten = exp(-absorbCoeff * thickness)`
   - Mixes deep color with irradiance

5. **Final Mix**: `color = mix(refraction, reflection, fresnel)`

### Buoyancy Physics

**Wave Displacement Function**:
```cpp
disp = A1*sin(ω1*t + f1*θ + g1*φ) + A2*sin(ω2*t + f2*θ - g2*φ)
```
Where:
- `θ` = azimuthal angle (longitude)
- `φ` = polar angle (latitude)
- `A` = amplitude
- `ω` = angular frequency
- `f,g` = phase coefficients

**Spring-Damper Update**:
```cpp
force = k * (targetRadius - currentRadius) - damping * velocity
velocity += force * dt
position += velocity * dt
```

## Parameters

### Water Settings
| Parameter | Default | Description |
|-----------|---------|-------------|
| `radius` | 1.5 | Water sphere radius |
| `fresnel_F0` | 0.02 | Base reflectance (water ≈ 0.02) |
| `deepColor` | (0.0, 0.25, 0.35) | Deep water color (cyan-green) |
| `absorbCoeff` | (1.5, 0.7, 0.3) | RGB absorption (red absorbed most) |
| `nm1_scroll` | (0.05, 0.0) | Normal map 1 scroll speed |
| `nm2_scroll` | (-0.03, 0.02) | Normal map 2 scroll speed |
| `nm1_scale` | 1.0 | Normal map 1 texture scale |
| `nm2_scale` | 2.0 | Normal map 2 texture scale |

### Buoyancy Settings
| Parameter | Default | Description |
|-----------|---------|-------------|
| `wave1.amplitude` | 0.02 | First wave amplitude |
| `wave1.frequency` | 1.5 | First wave angular frequency |
| `wave2.amplitude` | 0.015 | Second wave amplitude |
| `wave2.frequency` | 0.8 | Second wave angular frequency |
| `springK` | 10.0 | Spring stiffness |
| `damping` | 2.0 | Damping coefficient |

## Controls

### Geometry Mode Cycling (NEW)
| Key | Action |
|-----|--------|
| `4` | Cycle geometry mode: **WaterSphere** → Helmet → Sphere → Cube → (repeat) |

**Startup Default**: Water sphere is the primary visible model at startup.

**Modes**:
- **WaterSphere**: Shows water sphere with Fresnel reflections/refractions (default)
- **Helmet**: DamagedHelmet glTF model with PBR + IBL
- **Sphere**: PBR test sphere with procedural UVs
- **Cube**: Standard cube (Phong/Textured/VertexColor modes)

The current mode is displayed in the window title: `geom=WaterSphere`

### Water Controls
| Key | Action |
|-----|--------|
| `H` | Toggle water wireframe mode |
| `Shift+H` | Toggle debug flat shading (shows flat blue, disables Fresnel/normals) |
| `Shift+W` | Toggle water rendering on/off |

### Buoyancy Controls
| Key | Action |
|-----|--------|
| `U` | Decrease wave amplitude |
| `O` | Increase wave amplitude |

### Existing Controls (for reference)
| Key | Action |
|-----|--------|
| `F5` | Toggle IBL on/off |
| `F6` | Toggle skybox on/off |
| `F7` | Toggle skybox source (six-face / envCubeMap) |
| `9`/`0` | Adjust exposure (if you added these) |

## File Structure

### New Files
```
src/Renderer_NGL/
├── WaterRenderer.h/cpp      # Water sphere rendering
└── Buoyancy.h/cpp           # Floating cube physics

assets/shaders/
├── water_sphere.vert        # Water vertex shader
└── water_sphere.frag        # Water fragment shader with Fresnel

assets/textures/water/
├── WaterNM1.png            # First normal map (scrolling)
└── WaterNM2.png            # Second normal map (scrolling)
```

### Modified Files
```
src/Renderer_NGL/
├── NclglRenderer.h          # Added water system members
└── NclglRenderer.cpp        # Integrated water rendering

CSC8502_Final/
└── CSC8502_Final.vcxproj    # Added new source files
```

## Render Pipeline Order

The water system integrates into the existing PBR+IBL pipeline:

1. **Skybox** (GL_LEQUAL depth, fills background)
2. **Water Sphere** (with blending, after skybox)
3. **Scene Geometry** (PBR cube/helmet)
4. **Post-Processing** (if enabled)

This order ensures:
- Water can reflect skybox correctly
- Transparent water blends with background
- Scene geometry can be seen through water (if positioned correctly)

## Log Tags

Watch for these in console output:

- `[WATER]` - Water renderer initialization and settings
- `[BUOY]` - Buoyancy physics updates (position, tilt, wave params)
- `[RENDER_STAGE]` - Render pipeline stage markers
- `[ERROR]` - System failures

## Asset Requirements

### Water Normal Maps

You need two tileable water normal maps saved as:
- `assets/textures/water/WaterNM1.png`
- `assets/textures/water/WaterNM2.png`

**Specifications**:
- Format: PNG, 8-bit RGBA
- Resolution: 512x512 or 1024x1024 recommended
- Content: Tangent-space normal maps (RGB = XYZ in tangent space)
- Tiling: Must be seamless/tileable
- Convention: OpenGL (Y+ is up)

**Where to get them**:
1. Generate procedurally using noise functions
2. Download from texture libraries (e.g., TextureHaven, Poly Haven)
3. Create in software like Substance Designer or Blender

**Temporary Fallback**:
If normal maps are missing, water shader will fail to initialize. You can modify `WaterRenderer::Init()` to use fallback white normal maps or skip initialization gracefully.

## Known Limitations

1. **No Floating Cube Rendering**: Buoyancy physics is implemented but cube rendering at water surface is not yet connected. To add:
   - Call `buoyancy->GetCubeTransform()` in `RenderWater()`
   - Draw a cube mesh at that transform

2. **Simple Tilt**: Cube orientation uses placeholder identity matrix. For full tilt:
   - Implement `GetCubeOrientation()` to build rotation from water normal
   - Use quaternion slerp for smooth interpolation

3. **No Planar Reflections**: Water uses prefiltered cubemap, not real-time planar reflections of scene geometry

4. **Approximate Refraction**: Uses irradiance + absorption, not real ray-traced refraction through water volume

5. **Performance**: Triplanar sampling = 6 texture fetches per pixel. Consider LOW_QUALITY path (single normal map) for lower-end hardware.

## Tuning Tips

### For Calmer Water
```cpp
waterSettings.nm1_scroll = Vector2(0.02f, 0.0f);
waterSettings.nm2_scroll = Vector2(-0.01f, 0.01f);
wave1.amplitude = 0.01f;
wave1.frequency = 0.5f;
```

### For Stormy Water
```cpp
waterSettings.nm1_scroll = Vector2(0.1f, 0.05f);
waterSettings.nm2_scroll = Vector2(-0.08f, 0.07f);
wave1.amplitude = 0.05f;
wave1.frequency = 3.0f;
```

### For Clearer Water (less absorption)
```cpp
waterSettings.absorbCoeff = Vector3(0.5f, 0.3f, 0.1f);
waterSettings.deepColor = Vector3(0.0f, 0.15f, 0.25f);
```

### For More Buoyancy Response
```cpp
buoyancy->SetSpringStiffness(20.0f);  // Stiffer spring
buoyancy->SetDamping(3.0f);           // More damping (less oscillation)
```

## Debugging

1. **Water not visible**:
   - Check `showWater` flag (toggle with Shift+W)
   - Verify IBL textures initialized (`irradianceCube`, `prefilterCube`)
   - Check camera is outside water sphere (radius=1.5)

2. **No ripples/animation**:
   - Verify `waterRenderer->Update(deltaTime)` is called
   - Check normal map scroll speeds are non-zero
   - Toggle wireframe (H) to see mesh deformation (currently no vertex displacement)

3. **Black/wrong colors**:
   - Enable debug flat shading (Shift+H) to test shader compilation
   - Check IBL precompute completed successfully
   - Verify normal maps loaded correctly (check console for `[WATER] Loaded normal map...`)

4. **Buoyancy issues**:
   - Check console for `[BUOY]` logs every 2 seconds
   - Verify `buoyancy->Update()` is called with correct `currentTime`
   - Adjust wave amplitudes (U/O keys)

## Future Enhancements

- [ ] Add cube rendering at buoyancy position
- [ ] Implement proper quaternion-based tilting
- [ ] Add foam/whitecaps at wave peaks
- [ ] Implement caustics (light patterns on seafloor)
- [ ] Add underwater post-process effect when camera submerged
- [ ] Support multiple floating objects
- [ ] Add splash particles on cube impact
- [ ] Implement wave-wake interaction (cube disturbs water)

## References

- Fresnel-Schlick approximation: Schlick (1994)
- Cook-Torrance PBR: Already implemented in `PBR_Frag.glsl`
- Triplanar mapping: Avoids UV seams on procedural geometry
- Beer-Lambert law: Light absorption in participating media

---

**Status**: Core implementation complete. Normal map assets required for testing.

**Next Steps**:
1. Add water normal map textures to `assets/textures/water/`
2. Test build and verify rendering
3. Connect buoyancy cube rendering
4. Capture screenshots for documentation
