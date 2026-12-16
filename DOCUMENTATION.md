# Interactive Photorealistic 3D Scene in OpenGL — Sponza Atrium

## 1. Contents
1. [Contents](#1-contents)
2. [Subject Specification](#2-subject-specification)
3. [Scenario](#3-scenario)
   - 3.1. [Scene and Objects Description](#31-scene-and-objects-description)
   - 3.2. [Functionalities](#32-functionalities)
4. [Implementation Details](#4-implementation-details)
   - 4.1. [Functions and Special Algorithms](#41-functions-and-special-algorithms)
     - 4.1.1. [Possible Solutions](#411-possible-solutions)
     - 4.1.2. [The Motivation of the Chosen Approach](#412-the-motivation-of-the-chosen-approach)
   - 4.2. [Graphics Model](#42-graphics-model)
   - 4.3. [Data Structures](#43-data-structures)
   - 4.4. [Class Hierarchy](#44-class-hierarchy)
5. [Graphical User Interface Presentation / User Manual](#5-graphical-user-interface-presentation--user-manual)
6. [Conclusions and Further Developments](#6-conclusions-and-further-developments)
7. [References](#7-references)

---

## 2. Subject Specification
The goal of this project is to design and implement an interactive, photorealistic 3D scene in C++ using the OpenGL 4.1 Core Profile pipeline **[1]**, **[2]**, built with GLFW, GLEW, GLM, `stb_image`, and `tinyobjloader` **[5]**. The user explores the environment in real time via keyboard and mouse controls, manipulates scene objects directly, and can activate an automated camera orbit animation.

The application covers the core course requirements:
- Interactive 3D scene visualization with camera movement, elliptical camera animation, and object translation, rotation, and scaling.
- Multiple viewing and shading modes (solid, wireframe, point rendering, and smooth versus flat surface shading).
- Multi-source Blinn-Phong illumination combining a global directional light (Sun/Moon), four local flickering point lights, and a camera-mounted spotlight (flashlight).
- High-resolution diffuse, specular, and alpha-cutout mask textures with trilinear mipmapping, sRGB color correction, and 4× MSAA.
- Two-pass directional shadow mapping with 3×3 Percentage-Closer Filtering (PCF) and an optional depth-map debug view.
- Hierarchical component animation, skybox cubemap reflections, exponential fog, simple 3D rain, and AABB collision detection.

---

## 3. Scenario

### 3.1. Scene and Objects Description
The scene takes place inside the **Crytek Sponza Atrium** **[6]**, a classic architectural courtyard featuring two levels of stone colonnades and arches, masonry brick walls, tiled floors, hanging cloth banners, potted courtyard plants, ornate stone vases, and four suspended metal braziers near the corners of the inner courtyard. Because the center roof is open to the sky, sunlight and the surrounding 6-face skybox are visible directly above the atrium.

In the center of the courtyard stands an interactive **LeBron James Centerpiece** on a dark purple pedestal. The textured 3D statue of LeBron James rotates smoothly on top of the pedestal with a reflective **golden crown** (torus band + 6 cone spikes) floating and spinning above his head, while a reflective golden basketball sphere orbits and bounces around him. Inside each of the four corner hanging braziers sits a glowing emissive orb representing a warm firelight point-light source.

### 3.2. Functionalities
- **Camera navigation & automated tour**: Move freely with `WASD`, `Space`/`Shift`, mouse look, or arrow keys, or toggle an automated circular orbit tour (`T`) around the centerpiece.
- **Object manipulation**: Interactively translate (`I/K/U/O`), rotate (`Q/E`), and scale (`Z/X`) the centerpiece, or pause/resume its component animation (`P`).
- **Multi-source lighting & day/night**: Independently toggle the directional Sun/Moon (`5`), the 4 corner brazier point lights (`6`), and the camera flashlight spotlight (`7`); rotate the Sun angle (`J/L`) and toggle day/night mode (`N`).
- **Viewing & debugging modes**: Switch between Solid (`1`), Wireframe (`2`), and Point (`3`) rendering, toggle Smooth vs. Flat shading (`4`), and inspect the live shadow depth map (`M`).
- **Atmosphere, Collision & HUD**: Toggle exponential-squared fog (`F`), simple 3D rain streaks (`R`), AABB collision detection (`C`) against courtyard walls, pillars, and the pedestal, and an on-screen controls overlay (`H`).

---

## 4. Implementation Details

### 4.1. Functions and Special Algorithms

#### 4.1.1. Possible Solutions
- **Lighting Model**: *Gouraud shading* (per-vertex) is fast but loses detail on specular highlights. Standard *Phong shading* computes a per-fragment reflection vector, whereas **Blinn-Phong shading** **[1]**, **[2]** uses the halfway vector between the light and view directions.
- **Shadow Generation**: *Shadow volumes* are expensive for high-polygon scenes like Sponza (~262k triangles). Single-sample *basic shadow mapping* is fast but produces jagged edges. **Shadow mapping with 3×3 PCF** **[2]**, **[3]** averages neighboring depth samples to soften edges.
- **Collision Detection**: Exact triangle-mesh collision is costly per frame, while bounding spheres fit rectangular pillars poorly. **Axis-Aligned Bounding Boxes (AABB)** with sphere-vs-box distance tests **[4]** fit architectural walls and pillars cleanly at minimal CPU cost.
- **Camera Tour**: Manual keyframe animation or splines offer complex paths, whereas a **parametric elliptical orbit** (`cos(t)`, `sin(t)`) provides a smooth, continuous loop with minimal math overhead.

#### 4.1.2. The Motivation of the Chosen Approach
- **Eye-Space Blinn-Phong** matches the laboratory pipeline **[1]**, keeps view-direction computation simple (`-fPosEye.xyz`), and produces smooth specular highlights without grazing-angle artifacts.
- **Two-Pass 2048×2048 Shadow Mapping with 3×3 PCF** integrates directly with OpenGL Framebuffer Objects **[2]**, **[3]**, supports alpha-cutout shadows (`discard` in `depthMap.frag`) for Sponza's chains and foliage, and eliminates shadow acne via slope-scaled depth bias.
- **AABB Collision with Axis-by-Axis Sliding** tests X, Y, and Z movement offsets independently so the camera glides smoothly along courtyard walls and pillars instead of getting stuck.
- **Simple `GL_LINES` Rain** updates 1,000 vertical segments in a dynamic VBO each frame, delivering an atmospheric weather effect with negligible CPU/GPU overhead.

### 4.2. Graphics Model
Rendering executes in **two passes** per frame under OpenGL 4.1 Core Profile **[1]**, **[2]**:

1. **Shadow Depth Pass**: Binds `shadowMapFBO` with a `2048×2048` `GL_DEPTH_COMPONENT` texture (`GL_CLAMP_TO_BORDER` = `1.0`) and renders Sponza and the centerpiece from the directional light's orthographic matrix (`lightSpaceTrMatrix`).
2. **Main Shading Pass**: Restores the screen framebuffer, applies the active polygon mode, and renders:
   - Sponza, the pedestal, and LeBron James with `basic.vert`/`basic.frag` (directional light + 3×3 PCF shadow + 4 attenuated point lights + camera spotlight + exponential fog).
   - The floating golden crown (band + 6 spikes) and orbiting golden sphere with `reflectShader.vert`/`reflectShader.frag`, blending Blinn-Phong lighting and shadows with world-space skybox cubemap reflections (`reflect(I, N)`).
   - Emissive light spheres inside the four hanging braziers (`lightCubeShader`), the 6-face skybox (`skyboxShader` with `GL_LEQUAL` depth testing), and optional 3D rain streaks (`GL_LINES`).

All diffuse textures use `GL_SRGB_ALPHA` with trilinear mipmaps (`GL_LINEAR_MIPMAP_LINEAR`) rendered to an sRGB framebuffer (`GL_FRAMEBUFFER_SRGB`) with 4× MSAA.

### 4.3. Data Structures
- **`gps::Vertex`**: Stores `Position` (`glm::vec3`), `Normal` (`glm::vec3`), and `TexCoords` (`glm::vec2`).
- **`gps::Texture`**: Stores texture ID (`GLuint`), type (`diffuseTexture`, `specularTexture`, `maskTexture`), and file path for deduplication.
- **`gps::Buffers` / `gps::ProceduralMesh`**: Wraps `VAO`, `VBO`, `EBO`, and `indexCount` for GPU meshes.
- **`AABB`**: Stores `glm::vec3 min` and `glm::vec3 max` for the courtyard pillars and dynamic centerpiece pedestal.
- **`CenterpieceMatrices`**: Holds hierarchical `glm::mat4` matrices (`pedestal`, `lebron`, `crownRing`, `crownSpikes[6]`, `orbitingBall`) derived from the shared `root` transform.

### 4.4. Class Hierarchy
The application follows the modular `namespace gps` architecture from the laboratory works **[1]**:

```mermaid
classDiagram
    class Window {
        -WindowDimensions dimensions
        -GLFWwindow* window
        +Create(width, height, title)
        +Delete()
        +getWindow()
        +getWindowDimensions()
    }
    class Camera {
        -vec3 cameraPosition
        -vec3 cameraFrontDirection
        -vec3 cameraRightDirection
        -vec3 cameraUpDirection
        -float yaw, pitch
        +getViewMatrix()
        +move(direction, speed)
        +rotate(pitchDelta, yawDelta)
        +setPose(pos, target)
    }
    class Shader {
        +GLuint shaderProgram
        +loadShader(vertPath, fragPath)
        +useShaderProgram()
    }
    class Model3D {
        -vector~Mesh~ meshes
        -vector~Texture~ loadedTextures
        +LoadModel(fileName)
        +Draw(shader)
    }
    class Mesh {
        +vector~Vertex~ vertices
        +vector~GLuint~ indices
        +vector~Texture~ textures
        +bool windAffected
        +bool doubleSided
        +Draw(shader)
    }
    class SkyBox {
        -GLuint skyboxVAO, skyboxVBO
        -GLuint cubemapTexture
        +Load(cubeMapFaces)
        +Draw(shader, view, proj)
        +GetTextureId()
    }
    class ProceduralMesh {
        +GLuint VAO, VBO, EBO
        +GLsizei indexCount
        +draw()
        +destroy()
    }

    Model3D "1" *-- "many" Mesh : owns
    Model3D ..> Shader : draws with
    Mesh ..> Shader : binds uniforms
    SkyBox ..> Shader : draws with
```

---

## 5. Graphical User Interface Presentation / User Manual
At startup, a `1280×720` OpenGL window opens inside the Sponza courtyard with first-person mouse look active and the control legend printed to the console.

| Category                     | Key / Input             | Action                                                      |
| ---------------------------- | ----------------------- | ----------------------------------------------------------- |
| **Camera Movement**          | `W` / `A` / `S` / `D`   | Move forward, left, backward, right                         |
| **Vertical Movement**        | `Space` / `Left Shift`  | Move camera up / down                                       |
| **Camera Look**              | Mouse / Arrow keys      | Rotate camera pitch and yaw (`TAB` locks/unlocks mouse)     |
| **Camera Tour**              | `T`                     | Toggle circular orbit camera tour                           |
| **Collision Detection**      | `C`                     | Toggle AABB collision detection                             |
| **Centerpiece Transform**    | `I` / `K` / `U` / `O`   | Translate centerpiece along X and Z                         |
| **Centerpiece Rotate/Scale** | `Q` / `E` and `Z` / `X` | Rotate and scale centerpiece                                |
| **Object Animation**         | `P`                     | Pause / resume LeBron & orbiting golden ball                |
| **Viewing Modes**            | `1` / `2` / `3` / `4`   | Solid, Wireframe, Point modes; Smooth vs. Flat shading      |
| **Light Sources**            | `5` / `6` / `7`         | Toggle Sun/Moon, Brazier Point Lights, Flashlight Spotlight |
| **Sun Angle & Time**         | `J` / `L` / `N`         | Rotate Sun/Moon direction; toggle Day / Night mode          |
| **Atmosphere & Debug**       | `F` / `R` / `H` / `M`   | Toggle Fog, Rain, Controls HUD overlay, Shadow depth-map    |
| **Exit**                     | `ESC`                   | Close application                                           |

---

## 6. Conclusions and Further Developments
This project integrates the core OpenGL laboratory techniques — MVP transformations, hierarchical animation, eye-space Blinn-Phong lighting with three light types, two-pass PCF shadow mapping, cubemap skybox and reflections, alpha-cutout textures, fog, 3D rain, and AABB collision detection — into a cohesive, real-time 3D scene.

Future improvements could include normal/bump mapping using Sponza's `*_bump.png` textures, wind animation on the hanging banners, omnidirectional point-light shadows, and frustum culling.

---

## 7. References
- **[1]** Technical University of Cluj-Napoca (UTCN), *Graphics Processing (GP) Laboratory Works 1–11*, Department of Computer Science, 2026.
- **[2]** Joey de Vries, *LearnOpenGL — Graphics Programming* (Lighting, Shadow Mapping, Cubemaps, Framebuffers), https://learnopengl.com/
- **[3]** Tomas Akenine-Möller, Eric Haines, Naty Hoffman, *Real-Time Rendering* (4th Edition), CRC Press, 2018.
- **[4]** Christer Ericson, *Real-Time Collision Detection*, Morgan Kaufmann, 2004.
- **[5]** GLFW, GLEW, GLM, `stb_image`, and `tinyobjloader` open-source libraries: https://www.glfw.org/, https://github.com/g-truc/glm, https://github.com/nothings/stb, https://github.com/tinyobjloader/tinyobjloader
- **[6]** Frank Meinl (Crytek) & Morgan McGuire, *Crytek Sponza Atrium 3D Scene*, Computer Graphics Archive, https://casual-effects.com/data
