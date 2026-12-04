# Vulkan Compute Raytracer (Blender UI & `.OBJ` Mesh Support)

A real-time, GPU-accelerated 3D raytracer built from scratch in **C++17**, **SDL2**, and the **Vulkan API**. Instead of traditional rasterization pipelines, this application uses a Vulkan compute shader (`shaders/raytrace.comp`) to evaluate analytic ray-primitive and triangle mesh intersections per pixel, writing directly to swapchain storage images while compositing an interactive Blender-style CAD overlay.

## Screenshot

![Raytracer viewport and Blender-style UI](screenshots/screenshot.png)

## Table of Contents

1. [Features](#features)
2. [Project Structure](#project-structure)
3. [File-by-File Breakdown](#file-by-file-breakdown)
4. [GPU Memory & Descriptor Layout](#gpu-memory--descriptor-layout)
5. [Dependencies & Build Instructions](#dependencies--build-instructions)
6. [Controls & UI Guide](#controls--ui-guide)
7. [Mathematical Framework](#mathematical-framework)

## Features

* **Real-Time Compute Shader Raytracing**: Dispatches `16x16` local workgroups across the swapchain resolution (`1280x720`), performing per-pixel ray generation, intersection testing, shading, and UI alpha-blending on the GPU.
* **Analytic Primitives & Custom `.OBJ` Meshes**:
  * **Infinite Plane** (`type = 0`)
  * **Sphere** (`type = 1`)
  * **Bounded Cone** (`type = 2`)
  * **Axis-Aligned Box / Cube** (`type = 3`)
  * **Wavefront `.OBJ` Meshes** (`type = 4`) with polygon fan triangulation, automatic face-normal calculation, and support for negative/relative vertex indices.
* **Material & Lighting Model**:
  * **Matte (`materialType = 0`)**: Lambertian diffuse shading with directional sunlight and ambient fill.
  * **Metal (`materialType = 1`)**: Specular reflection vectors sampled against a procedural sky-to-ground environment gradient.
* **Interactive Blender-Style CAD Overlay & 3D Gyroscope**:
  * Software-rendered `5x7` bitmap UI composited via a dedicated Vulkan storage buffer.
  * **3D Axis Gyroscope**: Click and drag **X (Red)**, **Y (Green)**, **Z (Blue)**, or **Center** handles projected into screen space to translate objects precisely in 3D.
  * **Direct Scene Manipulation**: Pick objects in the viewport via CPU raycasting, drag objects along the ground plane in `Select/Drop` mode, edit `X/Y/Z` coordinates and `Scale`, toggle materials, pick color swatches, or drag-and-drop `.OBJ` files directly onto the window.

## Project Structure

The codebase is separated into distinct modules across `include/`, `src/`, and `shaders/`:

```text
.
├── CMakeLists.txt
├── README.md
├── include/
│   ├── app/
│   │   └── VulkanApp.h
│   ├── scene/
│   │   └── SceneManager.h
│   └── ui/
│       ├── BitmapFont.h
│       ├── BlenderUI.h
│       └── UIMath.h
├── src/
│   ├── app/
│   │   ├── main.cpp
│   │   └── App.cpp
│   ├── scene/
│   │   └── SceneManager.cpp
│   ├── ui/
│   │   ├── BitmapFont.cpp
│   │   ├── BlenderUI.cpp
│   │   └── UIMath.cpp
│   └── vulkan/
│       ├── VulkanContext.cpp
│       ├── VulkanSwapchain.cpp
│       ├── VulkanBuffer.cpp
│       ├── VulkanPipeline.cpp
│       └── VulkanRenderer.cpp
└── shaders/
    ├── raytrace.comp
    └── raytrace.comp.spv
```

## File-by-File Breakdown

### Root Build & Documentation Files
* **`CMakeLists.txt`**: Configures the C++17 build, locates `Vulkan`, `SDL2` (via `pkg-config`), and `glslc`, compiles `shaders/raytrace.comp` into `shaders/raytrace.comp.spv` automatically before compiling C++ targets, links the `Raytracer` executable, and provides optional flags for strict warnings (`RAYTRACER_WERROR`) and sanitizers (`RAYTRACER_ENABLE_ASAN`).
* **`README.md`**: Complete technical documentation covering project architecture, file responsibilities, GPU buffer layouts, build steps, controls, and raytracing formulas.

### Application Module (`include/app/` & `src/app/`)
* **`include/app/VulkanApp.h`**: Declares window constants (`1280x720`), `QueueFamilyIndices`, and the `VulkanApp` class, which owns all Vulkan handles (`VkInstance`, `VkDevice`, `VkSwapchainKHR`, compute pipeline, descriptor sets, command buffers, SSBOs, and synchronization primitives), camera state, `SceneManager`, and `BlenderUI`.
* **`src/app/main.cpp`**: Application entry point (`main()`). Instantiates `VulkanApp`, launches the main execution loop via `app.run()`, and catches/logs top-level exceptions.
* **`src/app/App.cpp`**: Implements SDL2 initialization and window creation (`VK_KHR_surface` compatible), the main `SDL_PollEvent` loop, `.OBJ` drag-and-drop (`SDL_DROPFILE`) handling, mouse-drag camera orbiting (`Yaw`/`Pitch`), real-time `WASD` + `Up`/`Down` keyboard movement, and ordered Vulkan/SDL resource cleanup (`cleanup()`).

### Scene & Mesh Module (`include/scene/` & `src/scene/`)
* **`include/scene/SceneManager.h`**: Defines `Vector3`, `ObjectType`, the strict 64-byte `std140`-aligned `SceneObject` struct, `GPUTriangle` (`std430` vertex/normal layout), `LoadedMesh`, and the `SceneManager` class interface.
* **`src/scene/SceneManager.cpp`**: Implements `loadDefaultScene()` (populating the floor plane, chrome sphere, blue cone, and green cube), `addObject()` and `removeObject()`, `loadBlenderObj()` (parsing Wavefront `.obj` `v` and `f` records, triangulating polygons into fans, and computing unit face normals), and `rebuildTriangleBuffer()` (transforming local mesh vertices into world space based on each object's position and scale).

### UI & Viewport Interaction Module (`include/ui/` & `src/ui/`)
* **`include/ui/BitmapFont.h`**: Declares `ui_draw::drawRect()` and `ui_draw::drawText()` helper functions for software UI rendering.
* **`src/ui/BitmapFont.cpp`**: Contains the 95-character ASCII `5x7` bitmap glyph table (`' '` through `'~'`) and implements filled/bordered rectangle and scaled pixel-font rendering on an `SDL_Renderer`.
* **`include/ui/UIMath.h`**: Defines the `GizmoAxis` enum (`NONE`, `X`, `Y`, `Z`, `CENTER`) and declares `UIMath` methods for world-to-screen projection, screen-to-ray unprojection, CPU object ray-picking, and 2D gizmo handle hit-testing.
* **`src/ui/UIMath.cpp`**: Implements camera-space point rotation, perspective projection (`projectToScreen`), world ray generation (`screenToRay`), analytic CPU ray intersection tests for viewport object selection (`pickSceneObject`), and point-to-segment distance checks (`hitTestGizmo`) for dragging the 3D gyroscope axes.
* **`include/ui/BlenderUI.h`**: Defines `ToolMode` (`SELECT`, `MOVE`), `UIState` (selected object index, active gizmo axis, drag flags, `.OBJ` path text input state, and status bar message), and the `BlenderUI` class interface.
* **`src/ui/BlenderUI.cpp`**: Manages the offscreen `ABGR8888` `SDL_Surface` and software renderer, processes UI clicks/drags/keyboard text input (`handleEvent`), draws the 3D X/Y/Z axis gyroscope (`drawGizmo`), renders the Blender-inspired top bar, left primitive-spawner panel, right scene outliner/inspector panel, and bottom status bar (`render`), and outputs raw RGBA bytes for GPU upload.

### Vulkan Backend Module (`src/vulkan/`)
* **`src/vulkan/VulkanContext.cpp`**: Handles core Vulkan initialization: creating `VkInstance` with SDL2 extensions, creating `VkSurfaceKHR`, querying compute/graphics and present queue families (`findQueueFamilies`), selecting a physical GPU (`pickPhysicalDevice`), creating the `VkDevice` and queues (`createLogicalDevice`), and orchestrating full Vulkan startup in `initVulkan()`.
* **`src/vulkan/VulkanSwapchain.cpp`**: Queries surface capabilities, configures and creates `VkSwapchainKHR` (`VK_FORMAT_B8G8R8A8_UNORM`, `VK_PRESENT_MODE_FIFO_KHR`, `VK_IMAGE_USAGE_STORAGE_BIT`), and creates `VkImageView` objects for each swapchain image.
* **`src/vulkan/VulkanBuffer.cpp`**: Allocates host-visible, host-coherent Vulkan storage buffers (`sceneBuffer`, `triangleBuffer`, and `uiBuffer`) via `findMemoryType()`, packs `GPUSceneData` (`std140`), and uploads updated scene transforms, mesh triangles (`updateSceneBuffer`), and software UI pixels (`updateUIOverlay`) each frame.
* **`src/vulkan/VulkanPipeline.cpp`**: Defines the 4-binding `VkDescriptorSetLayout`, loads compiled SPIR-V bytecode from `shaders/raytrace.comp.spv`, builds the `VkPipelineLayout` and `VkComputePipeline`, allocates the `VkDescriptorPool`, and binds the swapchain storage image and SSBOs to per-frame `VkDescriptorSet`s.
* **`src/vulkan/VulkanRenderer.cpp`**: Creates the `VkCommandPool`, records per-swapchain-image compute command buffers with `VkImageMemoryBarrier` layout transitions (`UNDEFINED` $\rightarrow$ `GENERAL` $\rightarrow$ `PRESENT_SRC_KHR`) and `vkCmdDispatch` calls, creates `VkSemaphore` and `VkFence` sync objects, and executes `drawFrame()` to acquire, submit, and present frames.

### Shaders (`shaders/`)
* **`shaders/raytrace.comp`**: GLSL 450 compute shader (`local_size_x = 16, local_size_y = 16`) that casts primary rays per pixel, intersects planes, spheres, bounded cones, boxes, and triangle meshes, computes matte diffuse or metallic environment lighting, alpha-blends the CPU UI overlay from `UIBuffer`, and stores final RGBA colors into `resultImage`.
* **`shaders/raytrace.comp.spv`**: Compiled SPIR-V binary generated from `raytrace.comp` by `glslc` during the CMake build and loaded at runtime by `VulkanPipeline.cpp`.

## GPU Memory & Descriptor Layout

`VulkanPipeline` binds four descriptors to `set = 0` for `VK_SHADER_STAGE_COMPUTE_BIT`:

| Binding | Descriptor Type | Shader Resource | Description |
| :--- | :--- | :--- | :--- |
| `0` | `VK_DESCRIPTOR_TYPE_STORAGE_IMAGE` | `resultImage` (`rgba8`) | Swapchain target image transitioned between `UNDEFINED` $\rightarrow$ `GENERAL` $\rightarrow$ `PRESENT_SRC_KHR`. |
| `1` | `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER` | `SceneBuffer` (`std140`) | Holds up to 10 `SceneObject` structs (64 bytes each), `objectCount`, `cameraYaw`, `cameraPitch`, and `cameraPos`. |
| `2` | `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER` | `TriangleBuffer` (`std430`) | Dynamic triangle pool (up to `65,536` `GPUTriangle` structs) storing world-space vertices and face normals. |
| `3` | `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER` | `UIBuffer` (`std430`) | Packed `ABGR8888` pixel buffer (`1280 x 720` `uint32_t` values) alpha-blended over the rendered frame. |

## Dependencies & Build Instructions

### Prerequisites

* **CMake** `3.15` or newer
* **C++17** compatible compiler (`GCC`, `Clang`, or `MSVC`)
* **Vulkan SDK** (headers, loader, and `glslc` SPIR-V compiler)
* **SDL2** development libraries (`sdl2` discoverable via `pkg-config`)

#### Installing Dependencies on Linux (Fedora / Ubuntu)

* **Fedora**:
  ```bash
  sudo dnf install cmake gcc-c++ vulkan-loader-devel vulkan-headers glslc SDL2-devel pkgconf-pkg-config
  ```
* **Ubuntu / Debian**:
  ```bash
  sudo apt install cmake g++ libvulkan-dev glslc libsdl2-dev pkg-config
  ```

### Building & Running

`CMakeLists.txt` automatically invokes `glslc` to compile `shaders/raytrace.comp` into `shaders/raytrace.comp.spv` before building the `Raytracer` executable:

```bash
mkdir -p build && cd build
cmake ..
cmake --build . -j
./Raytracer
```

*(Note: Run `./Raytracer` from either the project root or `build/` directory, as `VulkanPipeline.cpp` searches both `shaders/raytrace.comp.spv` and `../shaders/raytrace.comp.spv`.)*

### Optional CMake Build Flags

| Flag | Default | Description |
| :--- | :--- | :--- |
| `-DRAYTRACER_WERROR=ON` | `OFF` | Treats all compiler warnings as errors (`/WX` on MSVC, `-Werror` on GCC/Clang). |
| `-DRAYTRACER_ENABLE_ASAN=ON` | `OFF` | Enables AddressSanitizer and UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`) on GCC/Clang. |

## Controls & UI Guide

### Keyboard & Viewport Navigation

| Input | Action |
| :--- | :--- |
| `W` / `S` | Move camera forward / backward along the horizontal view direction |
| `A` / `D` | Strafe camera left / right |
| `Up` / `Down` Arrow | Move camera up / down along the world $Y$-axis |
| `Left-Click + Drag` (Background) | Orbit camera (`cameraYaw` and `cameraPitch`, clamped to $[-1.45, 1.45]$ rad) |
| `ESC` | Cancel text input if typing a file path; otherwise exit the application |

### Object Manipulation & UI Panels

* **Top Bar**:
  * `Select/Drop`: Enables raycast picking and dragging objects horizontally across the $XZ$ plane.
  * `Gyroscope`: Enables the 3D $X/Y/Z$ axis translation gizmo on the selected object.
  * `Reset Scene`: Restores the default 4-object scene (Floor Plane, Chrome Sphere, Blue Cone, Green Cube).
* **Left Panel (`ADD OBJECTS`)**:
  * Spawn new primitives (`+ Add Sphere`, `+ Add Cube`, `+ Add Cone`) at $(0, 1, 4)$.
* **Right Panel (`SCENE & PROPERTIES`)**:
  * Click any listed object (up to 6 visible slots) to select it.
  * Increment/decrement `X`, `Y`, `Z` coordinates ($\pm 0.25$) and `Scale` ($\pm 0.15$).
  * Toggle surface material between `Mat: Matte` and `Mat: Metal` and select from 4 base color swatches.
  * Type a path into `Blender .OBJ Path:` and press `Enter` (or click `Load Blender .OBJ`), or **drag-and-drop** any `.obj` file directly onto the window.
  * Click `Delete Object` to remove the currently selected object.

## Mathematical Framework

The raytracer relies on analytic geometry, linear algebra, and trigonometry across both `shaders/raytrace.comp` (GPU rendering) and `src/ui/UIMath.cpp` (CPU ray-picking and gizmo projection).

### 1. Screen-to-World Ray Generation

For a pixel at coordinates $(p_x, p_y)$ on a viewport of dimensions $W \times H$ with aspect ratio $a = \frac{W}{H}$, normalized screen coordinates $(u, v)$ are computed as:

$$
u = \left(\frac{2 p_x}{W} - 1\right) \cdot a, \qquad v = -\left(\frac{2 p_y}{H} - 1\right)
$$

An unrotated camera-space ray direction $\mathbf{d}_0 = \text{normalize}(u, v, 1)$ is rotated into world space by applying yaw ($\psi$) around the $Y$-axis and pitch ($\theta$) around the $X$-axis:

$$
\begin{aligned}
x_1 &= d_{0x} \cos\psi + d_{0z} \sin\psi \\
z_1 &= -d_{0x} \sin\psi + d_{0z} \cos\psi \\
y_2 &= d_{0y} \cos\theta - z_1 \sin\theta \\
z_2 &= d_{0y} \sin\theta + z_1 \cos\theta
\end{aligned}
$$

Each ray is parameterized as $\mathbf{r}(t) = \mathbf{o} + t\mathbf{d}$ for $t > 0.001$, where $\mathbf{o}$ is `cameraPos` and $\mathbf{d} = \text{normalize}(x_1, y_2, z_2)$.

### 2. Analytic Primitive Intersections

* **Infinite Horizontal Plane ($y = y_p$)**:

$$
t = \frac{y_p - o_y}{d_y}, \qquad |d_y| \ge 10^{-4}
$$

* **Sphere (Center $\mathbf{c}$, Radius $R$)**:
  With $\mathbf{oc} = \mathbf{o} - \mathbf{c}$ and unit direction $\mathbf{d}$:

$$
t^2 + 2(\mathbf{oc} \cdot \mathbf{d})t + (\|\mathbf{oc}\|^2 - R^2) = 0 \implies t = \frac{-b - \sqrt{b^2 - 4c}}{2}
$$

* **Bounded Cone (Apex height $h = \text{scale}$, Base radius $R = 0.5h$)**:
  Using slope factor $k = \left(\frac{R}{h}\right)^2$, the quadratic intersection along the infinite cone is solved and clipped to local vertical bounds $0 \le y_{\text{hit}} - c_y \le h$.

* **Axis-Aligned Box (Slab Method)**:
  For box bounds $[\mathbf{b}_{\min}, \mathbf{b}_{\max}] = \mathbf{c} \pm \mathbf{s}$, entry and exit intervals $\mathbf{t}_0 = (\mathbf{b}_{\min} - \mathbf{o}) \oslash \mathbf{d}$ and $\mathbf{t}_1 = (\mathbf{b}_{\max} - \mathbf{o}) \oslash \mathbf{d}$ yield:

$$
t_{\text{enter}} = \max(\min(\mathbf{t}_0, \mathbf{t}_1)), \qquad t_{\text{exit}} = \min(\max(\mathbf{t}_0, \mathbf{t}_1))
$$

  A valid hit occurs when $t_{\text{exit}} \ge \max(t_{\text{enter}}, 0.001)$.

* **Custom Mesh Triangles (Möller–Trumbore Algorithm)**:
  For triangle vertices $(\mathbf{v}_0, \mathbf{v}_1, \mathbf{v}_2)$ with edges $\mathbf{e}_1 = \mathbf{v}_1 - \mathbf{v}_0$ and $\mathbf{e}_2 = \mathbf{v}_2 - \mathbf{v}_0$, barycentric coordinates $(u, v)$ and ray distance $t$ are solved via:

$$
u = \frac{(\mathbf{o} - \mathbf{v}_0) \cdot (\mathbf{d} \times \mathbf{e}_2)}{\mathbf{e}_1 \cdot (\mathbf{d} \times \mathbf{e}_2)}, \qquad v = \frac{\mathbf{d} \cdot ((\mathbf{o} - \mathbf{v}_0) \times \mathbf{e}_1)}{\mathbf{e}_1 \cdot (\mathbf{d} \times \mathbf{e}_2)}
$$

  subject to $u \ge 0$, $v \ge 0$, and $u + v \le 1$.

### 3. Shading & UI Compositing

* **Lambertian Matte Shading**:

$$
C_{\text{matte}} = C_{\text{albedo}} \cdot \left(\max(0, \mathbf{n} \cdot \mathbf{l}) + 0.22\right)
$$

* **Metallic Reflection**:

$$
\mathbf{r}_{\text{refl}} = \mathbf{d} - 2(\mathbf{d} \cdot \mathbf{n})\mathbf{n}, \qquad C_{\text{metal}} = C_{\text{env}}(\mathbf{r}_{\text{refl}}) \cdot \left(0.35 + 0.65 \, C_{\text{albedo}}\right)
$$

* **Overlay Alpha Blending**:
  Unpacked UI RGBA channels $(r_u, g_u, b_u, \alpha_u)$ are composited over the final raytraced pixel color $C_{\text{scene}}$:

$$
C_{\text{final}} = (1 - \alpha_u) C_{\text{scene}} + \alpha_u C_{\text{ui}}
$$