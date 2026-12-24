# Sponza Atrium - Interactive 3D OpenGL Scene

A real-time, photorealistic 3D scene built in **C++17** and **OpenGL 4.1 Core Profile**, set inside the Crytek Sponza Atrium with a procedurally generated, hierarchically animated LeBron James centerpiece, multi-source Blinn-Phong lighting, soft PCF shadows, cubemap reflections, skybox, fog, and rain. This project is build for my Graphics class in my 3rd year of studies.

---

![Application screenshot](appscreeenshot.png)

## Features

- **3D Scene & Assets**: Crytek Sponza Atrium + textured LeBron James statue loaded via `tiny_obj_loader` and `stb_image` (diffuse, specular, and `map_d` alpha-cutout masks, trilinear mipmaps, sRGB framebuffer, 4× MSAA).
- **Procedural Geometry & Hierarchical Animation**: Procedurally generated pedestal (`createCube`), floating golden King's Crown (`createTorus` + 6 hierarchical `createCone` spikes), and orbiting/bouncing golden sphere (`createSphere`).
- **Multi-Source Blinn-Phong Illumination (Eye Space)**:
  - Global directional Sun/Moon light with interactive rotation and Day/Night mode.
  - 4 flickering local point lights inside Sponza's corner hanging braziers (quadratic distance attenuation).
  - Camera-mounted flashlight spotlight with smooth `smoothstep` cone falloff.
- **Two-Pass Shadow Mapping**: `2048×2048` offscreen depth FBO with slope-scaled depth bias, alpha-masked foliage/chain shadows, 3×3 PCF soft shadow filtering, and a live depth-map debug view.
- **Environment & Atmosphere**: 6-face cubemap skybox, world-space cubemap reflections on metallic centerpiece elements, exponential-squared distance fog, and a `GL_LINES` rain system.
- **Interactive Camera & Viewing Modes**: First-person `WASD` + mouse look (`deltaTime`), AABB collision detection with wall-sliding, automated elliptical camera tour, interactive centerpiece translation/rotation/scaling, Solid / Wireframe / Point polygon modes, Smooth vs. Flat shading (`dFdx`/`dFdy`), and a toggleable on-screen controls HUD.

---

## Controls

| Category | Key / Input | Action |
|---|---|---|
| **Move Camera** | `W` / `A` / `S` / `D` | Move forward, left, backward, right |
| **Vertical Move** | `Space` / `Left Shift` | Move camera up / down |
| **Look Around** | Mouse / Arrow keys | Rotate pitch & yaw (`TAB` locks/unlocks mouse) |
| **Camera Tour** | `T` | Toggle elliptical orbit camera tour |
| **Collision** | `C` | Toggle AABB collision detection |
| **Centerpiece** | `I` / `K` / `U` / `O` | Translate centerpiece along X and Z |
| **Rotate / Scale** | `Q` / `E` and `Z` / `X` | Rotate and scale centerpiece |
| **Animation** | `P` | Pause / resume centerpiece & crown animation |
| **Viewing Modes** | `1` / `2` / `3` | Solid, Wireframe, and Point modes |
| **Shading** | `4` | Toggle Smooth vs. Flat shading |
| **Light Sources** | `5` / `6` / `7` | Toggle Sun/Moon, Brazier Point Lights, Flashlight |
| **Sun & Time** | `J` / `L` / `N` | Rotate Sun/Moon; toggle Day / Night mode |
| **Atmosphere** | `F` / `R` | Toggle Fog and Rain |
| **HUD / Debug** | `H` / `M` | Toggle on-screen Controls HUD / Shadow depth map |
| **Exit** | `ESC` | Close application |

---

## Project Structure

```text
OpenGL Project Core/
├── CMakeLists.txt
├── main.cpp                    # Main loop, 2-pass renderer, lighting, tour, rain
├── Window.h / Window.cpp       # GLFW window & OpenGL 4.1 Core context
├── Camera.hpp / Camera.cpp     # FPS camera (lookAt, yaw/pitch, deltaTime)
├── Shader.hpp / Shader.cpp     # GLSL loader & cached uniform locations
├── Model3D.hpp / Model3D.cpp   # OBJ/MTL loader with mipmaps, sRGB & alpha masks
├── Mesh.hpp / Mesh.cpp         # VAO/VBO/EBO mesh renderer
├── SkyBox.hpp / SkyBox.cpp     # 6-face cubemap skybox
├── ProceduralGeometry.hpp/.cpp # Parametric cube, torus, cone, sphere & quad generators
├── ControlsOverlay.hpp         # Self-contained 2D bitmap HUD overlay
├── shaders/                    # GLSL 410 Core vertex & fragment shaders
├── models/                     # Crytek Sponza & LeBron James OBJ assets
├── skybox/                     # 6 cubemap TGA textures
└── DOCUMENTATION.md            # Full project documentation
```

---

## Building & Running

### Dependencies
- CMake `>= 3.16` and a C++17 compiler (`g++` / `clang++`)
- OpenGL 4.1+, **GLFW3**, **GLEW**, **GLM**

### Build from Terminal (Linux)
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
cd build && ./OpenGLProject
```

### Dedicated NVIDIA GPU on Linux (PRIME Offload)
If running on a dual-GPU laptop (Intel + NVIDIA), launch with:
```bash
__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia ./OpenGLProject
```
*(In CLion, add `__NV_PRIME_RENDER_OFFLOAD=1;__GLX_VENDOR_LIBRARY_NAME=nvidia` under **Run/Debug Configurations → Environment variables**.)*

---

## Credits & Assets
- **Crytek Sponza Atrium**: Frank Meinl (Crytek), cleaned OBJ edition by Morgan McGuire ([Computer Graphics Archive](https://casual-effects.com/data)).
- **Libraries**: GLFW, GLEW, GLM, `stb_image`, `tinyobjloader`.
