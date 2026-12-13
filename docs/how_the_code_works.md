# How the code works

A guide to the triangle renderer in `src/`, written to learn from. Read it next to the code and the
[Khronos Vulkan tutorial](https://docs.vulkan.org/tutorial/latest/00_Introduction.html): the code follows the
tutorial's choices (Vulkan-Hpp RAII, Vulkan 1.3 dynamic rendering, synchronization2, 2 frames in flight), but split
into small classes instead of one big file.

## Contents

1. [The big picture](#1-the-big-picture)
2. [Build: CMake and shaders](#2-build-cmake-and-shaders)
3. [Vulkan-Hpp RAII in five minutes](#3-vulkan-hpp-raii-in-five-minutes)
4. [Startup, file by file](#4-startup-file-by-file)
5. [One frame, step by step](#5-one-frame-step-by-step)
6. [Synchronisation](#6-synchronisation)
7. [Resizing and minimising](#7-resizing-and-minimising)
8. [Shutdown](#8-shutdown)
9. [Learning path: tutorial chapters to code](#9-learning-path-tutorial-chapters-to-code)
10. [Exercises](#10-exercises)
11. [What to add next](#11-what-to-add-next)
12. [Glossary](#12-glossary)

## 1. The big picture

```
main.cpp
 ├─ Window          (window.*)          OS window via GLFW; makes the Vulkan surface
 ├─ VulkanContext   (vulkan_context.*)  instance, validation, GPU, device, queue: lives for the whole program
 └─ Renderer        (renderer.*)        the frame loop
     ├─ Swapchain   (swapchain.*)       the images that appear in the window
     └─ TrianglePass(triangle_pass.*)   pipeline + draw commands for one triangle
```

`main()` creates the three objects in this order and runs:

```cpp
while (!window.shouldClose()) {
  window.pollEvents();    // keyboard, mouse, resize, close
  renderer.drawFrame();   // draw one image and put it on screen
}
```

What Vulkan needs before the first pixel, in order:

| Step | Object | Why |
| --- | --- | --- |
| 1 | Instance | Connects the program to the Vulkan driver |
| 2 | Validation layer + debug messenger | Checks every API call in Debug builds and prints mistakes |
| 3 | Surface | The window, seen from Vulkan |
| 4 | Physical device | The GPU we pick |
| 5 | Logical device + queue | Our connection to that GPU; the queue is where work is submitted |
| 6 | Swapchain + image views | The images shown in the window, and views to render into them |
| 7 | Shader modules + pipeline | The compiled shaders and all fixed GPU state for drawing |
| 8 | Command pool + command buffers | Memory for, and lists of, recorded GPU commands |
| 9 | Semaphores + fences | Ordering between GPU work, presentation and the CPU |

## 2. Build: CMake and shaders

[CMakeLists.txt](../CMakeLists.txt):

- `find_package(Vulkan ...)` finds the Vulkan SDK (headers, loader library, `glslc` shader compiler).
- `FetchContent` downloads and builds GLFW 3.4 inside `build/`, so nothing has to be installed.
- The `foreach` loop compiles **every** file in `shaders/` with `glslc` into SPIR-V:
  `shaders/triangle.vert` → `build/shaders/triangle.vert.spv`. Adding a shader = adding a file.
- `SHADER_DIR` is passed to C++ as a define, so the program knows where the `.spv` files are.
- Two defines change Vulkan-Hpp:
  - `VULKAN_HPP_NO_STRUCT_CONSTRUCTORS` allows C++20 designated initialisers:
    `vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled}`. Fields must be written in declaration order.
  - `VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS` makes `acquireNextImage` / `presentKHR` *return*
    `eErrorOutOfDateKHR` instead of throwing, so the renderer can rebuild the swapchain.
- Debug builds (no `NDEBUG`) turn the validation layer on; Release builds do not.

GPU code is never compiled at run time: GLSL → SPIR-V happens at build time; the driver turns SPIR-V into machine
code when the pipeline is created.

## 3. Vulkan-Hpp RAII in five minutes

The C API (used in `tests/vector_add.cpp`) looks like this:

```c
VkFenceCreateInfo info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
VkFence fence;
vkCreateFence(device, &info, nullptr, &fence);
...
vkDestroyFence(device, fence, nullptr);
```

The same in Vulkan-Hpp RAII (used in `src/`):

```cpp
vk::raii::Fence fence(device, vk::FenceCreateInfo{});   // destroyed automatically at end of scope
```

Rules worth knowing:

- `vk::raii::X` **owns** the object and destroys it in its destructor. `vk::X` (no `raii`) is just a handle,
  like `VkX` in C.
- `*raiiObject` gives the plain handle, e.g. `*swapchain_.views[i]` is a `vk::ImageView`.
- `vk::raii::X x = nullptr;` is an empty object, filled later by assignment. That is why many members start as
  `= nullptr`.
- Errors throw `vk::SystemError`; `main()` catches it and prints the message.
- **Class members are destroyed in reverse order of declaration.** The code relies on this, e.g. in
  `VulkanContext` the device is declared after the instance, so it is destroyed first, as Vulkan requires.

## 4. Startup, file by file

### 4.1 `Window` ([window.hpp](../src/window.hpp), [window.cpp](../src/window.cpp))

- `glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API)`: GLFW was made for OpenGL; this says "no OpenGL context".
- A framebuffer-size callback sets `resized_ = true`. `takeResized()` returns it once and clears it.
- `requiredInstanceExtensions()`: the instance extensions needed to draw to a window on this OS
  (`VK_KHR_surface` and `VK_KHR_win32_surface` on Windows).
- `createSurface()`: `glfwCreateWindowSurface` makes a `VkSurfaceKHR` for this window; it is wrapped into a
  `vk::raii::SurfaceKHR` so it is destroyed automatically.
- `framebufferExtent()`: the size in pixels. While the window is minimised the size is 0×0, so it waits
  (`glfwWaitEvents`) until the window is restored.

### 4.2 `VulkanContext` ([vulkan_context.hpp](../src/vulkan_context.hpp), [vulkan_context.cpp](../src/vulkan_context.cpp))

All in the constructor, top to bottom:

1. **Validation.** If this is a Debug build and `VK_LAYER_KHRONOS_validation` is installed, it is enabled. The
   layer sits between the program and the driver and checks every call. `VK_EXT_debug_utils` is enabled too, and a
   **debug messenger** calls `debugCallback`, which prints warnings and errors. *Keep the output empty;* any message
   means a bug, even if the picture looks right.
2. **Instance.** `vk::ApplicationInfo` says we want Vulkan 1.3. `vk::InstanceCreateInfo` lists layers and
   extensions.
3. **Surface**, from the window.
4. **Physical device.** Every GPU is checked: Vulkan 1.3? `VK_KHR_swapchain` supported? A queue family that can
   do graphics, compute **and** present to our surface? A discrete GPU wins over an integrated one.
   *Queue family:* a GPU offers groups of queues with different abilities. Using one family for everything keeps
   the code simple; on all desktop GPUs such a family exists.
5. **Logical device.** Features are switched on through a `StructureChain` (a linked list of feature structs,
   `pNext`): `dynamicRendering` (draw without render pass objects) and `synchronization2` (the newer, clearer
   barrier and submit API). Extension: `VK_KHR_swapchain`.
6. **Queue.** One queue from that family. All submits and presents go to it.

### 4.3 `Swapchain` ([swapchain.hpp](../src/swapchain.hpp), [swapchain.cpp](../src/swapchain.cpp))

A swapchain is a small ring of images owned by the window system. We render into one while another is on screen.

`recreate()` (also used for the first creation):

- **Capabilities** of the surface: min/max image count, current size, transform.
- **Format:** `B8G8R8A8_SRGB` if available. With an `_SRGB` format the GPU converts the linear colour our shader
  writes to sRGB when storing it.
- **Extent:** normally the surface tells us the exact size (`currentExtent`). Only if it says "any"
  (`0xFFFFFFFF`) do we use the window size, clamped.
- **Image count:** 3 (triple buffering), within what the surface allows.
- **Present mode:** `FIFO` = vsync, the only mode every driver must support. Frames wait for the monitor refresh.
- **`oldSwapchain`:** when recreating, the old swapchain is passed in, which lets the driver reuse resources.
- **Image views:** an image is raw memory; an *image view* says how to read it (2D, which format, which mip levels
  and layers). Rendering writes through a view.

### 4.4 `TrianglePass` ([triangle_pass.hpp](../src/triangle_pass.hpp), [triangle_pass.cpp](../src/triangle_pass.cpp))

The **constructor builds the graphics pipeline**: every piece of fixed GPU state for drawing, baked into one object
(this is what makes Vulkan fast; nothing has to be checked at draw time).

| Piece | Here | Meaning |
| --- | --- | --- |
| Shader stages | `triangle.vert`, `triangle.frag` | Loaded by `loadShader` ([shader.hpp](../src/shader.hpp)), entry point `main` |
| Vertex input | empty | No vertex buffers yet; positions are inside the vertex shader |
| Input assembly | triangle list | Every 3 vertices form one triangle |
| Viewport state | 1 viewport, 1 scissor | Values set per frame (dynamic state) |
| Rasterisation | fill, cull back faces, clockwise = front | Turns triangles into pixels |
| Multisample | 1 sample | No anti-aliasing |
| Colour blend | write RGBA, no blending | Fragment colour replaces the pixel |
| Dynamic state | viewport, scissor | Can change without a new pipeline, so resizing is cheap |
| Pipeline layout | empty | Later: descriptor sets (buffers, textures) and push constants |
| `PipelineRenderingCreateInfo` | swapchain format | Dynamic rendering: the pipeline only needs the attachment formats |

`record()` **writes the draw commands** into a command buffer:

1. `beginRendering`: render into `target`, clear it to dark grey first (`loadOp = eClear`), keep the result
   (`storeOp = eStore`).
2. `bindPipeline`, `setViewport`, `setScissor`.
3. `draw(3, 1, 0, 0)`: 3 vertices, 1 instance. The vertex shader runs 3 times with `gl_VertexIndex` = 0, 1, 2.
4. `endRendering`.

### 4.5 Shaders ([triangle.vert](../shaders/triangle.vert), [triangle.frag](../shaders/triangle.frag))

- The vertex shader picks a position and colour from two constant arrays using `gl_VertexIndex`, writes
  `gl_Position` (clip space: x and y from -1 to 1, **y points down** in Vulkan) and passes the colour on.
- Between the stages the rasteriser **interpolates** the colour across the triangle.
- The fragment shader writes the interpolated colour to `location = 0`, the first colour attachment.

### 4.6 `Renderer` constructor ([renderer.hpp](../src/renderer.hpp), [renderer.cpp](../src/renderer.cpp))

- Creates the swapchain and the triangle pass (the pass needs the swapchain format).
- **Command pool** with `eResetCommandBuffer`, so each command buffer can be re-recorded every frame.
- **2 command buffers**, **2 `imageAvailable` semaphores**, **2 fences** (created *signalled*, so the very first
  wait does not block forever): one set per frame in flight.
- **One `renderFinished` semaphore per swapchain image** (see [section 6](#6-synchronisation)).

## 5. One frame, step by step

`Renderer::drawFrame()`; `frame_` is 0 or 1 (the frame-in-flight slot), `imageIndex` is which swapchain image
we got.

```
CPU                                     GPU / presentation engine
─────────────────────────────────────   ───────────────────────────────────────────
1 wait inFlight_[frame_]           ◄──  (signalled when this slot's last submit finished)
2 acquireNextImage → imageIndex          image becomes ready → signals imageAvailable_[frame_]
3 reset fence, record commands
4 submit2:  wait imageAvailable_[frame_]
            run commands                 transitions, clear, draw, transition
            signal renderFinished_[imageIndex] + inFlight_[frame_]
5 presentKHR: wait renderFinished_[imageIndex] → image shown at next vsync
6 frame_ = (frame_ + 1) % 2
```

1. **Wait for the fence.** The command buffer of this slot may still be running from two frames ago; it must not
   be overwritten. This is the only point where the CPU waits for the GPU.
2. **Acquire** an image. Returns at once with an index; the image may still be on screen, so the GPU must wait for
   `imageAvailable_[frame_]` before writing to it. If the swapchain is out of date, rebuild and skip this frame.
3. **Reset the fence** only *after* a successful acquire: if we reset it and then returned early, nothing would
   signal it again and the next wait would hang forever.
4. **Record** (`Renderer::record`):
   - Barrier: image layout `Undefined → ColorAttachmentOptimal`. *Undefined* means "throw away the old contents",
     which is fine because we clear anyway.
   - `trianglePass_.record(...)`.
   - Barrier: `ColorAttachmentOptimal → PresentSrcKHR`, the layout the window system needs.
5. **Submit** with `submit2`: wait on `imageAvailable` at the colour-output stage (vertex work may start earlier),
   signal `renderFinished` and the fence when done.
6. **Present:** the presentation engine waits for `renderFinished`, then shows the image.
7. If present says out of date / suboptimal, or the window was resized, rebuild the swapchain.

**Image layouts and barriers.** GPUs store images in different internal arrangements depending on use (being
rendered to, being sampled, being displayed). A *layout transition* is done with an *image memory barrier*, which
also says *which earlier work must finish* (`srcStageMask` / `srcAccessMask`) before *which later work may start*
(`dstStageMask` / `dstAccessMask`). The helper `transitionImage()` in `renderer.cpp` does exactly that and will be
reused for every offscreen image in the G-buffer milestone.

## 6. Synchronisation

| Object | Who signals | Who waits | Count |
| --- | --- | --- | --- |
| `imageAvailable_` (semaphore) | acquire (presentation engine) | our submit (GPU) | per frame in flight (2) |
| `renderFinished_` (semaphore) | our submit (GPU) | present (presentation engine) | **per swapchain image** (3) |
| `inFlight_` (fence) | our submit (GPU) | `waitForFences` (CPU) | per frame in flight (2) |

- **Semaphore:** GPU ↔ GPU ordering. The CPU never waits on it.
- **Fence:** GPU → CPU. The CPU waits on it.
- **Why 2 frames in flight:** the CPU records frame N+1 while the GPU draws frame N. More would only add latency.
- **Why `renderFinished` per image:** it is waited on by present, which knows only the image index, not our frame
  slot. With one per slot, a semaphore could be signalled again while present still waits on it. The tutorial
  chapter *Frames in flight* explains this in detail.

## 7. Resizing and minimising

- On resize the swapchain images have the wrong size: acquire/present return `eErrorOutOfDateKHR` or
  `eSuboptimalKHR`, and GLFW sets the resized flag. Any of these calls `recreateSwapchain()`.
- `recreateSwapchain()` waits until the window is not minimised, waits for the GPU to be idle (`waitIdle`; simple
  and fine for resizes), rebuilds swapchain and views, and rebuilds the per-image semaphores (the image count could
  change).
- The pipeline does **not** need rebuilding, because viewport and scissor are dynamic state.

## 8. Shutdown

- The loop ends when the window is closed.
- `~Renderer()` calls `device.waitIdle()`; then its members are destroyed (semaphores, fences, command buffers,
  pool, pipeline, swapchain) while the device still exists.
- Then `VulkanContext` members are destroyed in reverse order: queue, device, surface, debug messenger, instance.
- Last, `~Window()` destroys the window and shuts down GLFW.
- The validation layer reports any object that was not destroyed. Clean exit = no output.

## 9. Learning path: tutorial chapters to code

[Khronos Vulkan tutorial](https://docs.vulkan.org/tutorial/latest/00_Introduction.html), chapter *Drawing a
triangle* and the next ones. Read a chapter, then find the same thing in our code.

| Tutorial chapter | Our code |
| --- | --- |
| Setup: Base code | `main.cpp`, `Window` |
| Setup: Instance, Validation layers | `VulkanContext` steps 1–2 |
| Setup: Physical devices and queue families, Logical device and queues | `VulkanContext` steps 4–6 |
| Presentation: Window surface | `Window::createSurface` |
| Presentation: Swap chain, Image views | `Swapchain::recreate` |
| Graphics pipeline basics: Shader modules, Fixed functions, Render passes (dynamic rendering) | `TrianglePass` constructor, `shader.hpp` |
| Drawing: Command buffers | `Renderer` constructor, `Renderer::record`, `TrianglePass::record` |
| Drawing: Rendering and presentation, Frames in flight | `Renderer::drawFrame` |
| Swap chain recreation | `Renderer::recreateSwapchain` |
| Vertex buffers, Uniform buffers, Texture mapping, Depth buffering, Loading models | **To add** ([section 11](#11-what-to-add-next)) |

Also useful: the [Vulkan Guide](https://docs.vulkan.org/guide/latest/index.html) on synchronisation, and
RenderDoc to capture a frame and look at every command and image.

## 10. Exercises

Small changes that make each part click. Rebuild with `cmake --build build --config Debug` each time.

1. Change the clear colour in `TrianglePass::record`.
2. Change the colours and positions in `triangle.vert`; make it upside down. Why is y down?
3. Set `frontFace` to `eCounterClockwise`. The triangle disappears: why?
4. Draw two triangles: 6 entries in the arrays and `draw(6, ...)`.
5. Pass time as a **push constant** and rotate the triangle (needs a push-constant range in the pipeline layout
   and `cmd.pushConstants`).
6. Comment out the first barrier in `Renderer::record` and read what the validation layer says.
7. Change `kFramesInFlight` to 1 and 3; print the frame time.
8. Use `eMailbox` present mode when available (no vsync).
9. Open the program in RenderDoc and find the draw call.

## 11. What to add next

In order. Each step should end with a picture and no validation messages.

### Holiday milestone (14 Dec – 3 Jan): from triangle to textured head

| # | Add | Where | Notes |
| --- | --- | --- | --- |
| 1 | **Vertex and index buffers** | new `buffer.*` (create buffer, allocate memory, upload with a staging buffer); `TrianglePass` vertex input | Move positions and colours out of the shader. Tutorial: *Vertex buffers*. Later replace manual allocation with VMA. |
| 2 | **Uniform buffer + camera** | GLM (in the SDK); one uniform buffer per frame in flight; descriptor set layout, pool, sets; pipeline layout gets the set layout | Model, view, projection matrices. Orbit with the mouse via GLFW callbacks. Tutorial: *Uniform buffers*. |
| 3 | **Depth buffer** | depth image + view in `Swapchain` or a new `RenderTargets` class, recreated on resize; depth attachment in `beginRendering`; depth state in the pipeline | Needed for anything 3D. Tutorial: *Depth buffering*. |
| 4 | **Textures** | stb_image; image + view + sampler; copy from a staging buffer with layout transitions | Tutorial: *Texture mapping*. |
| 5 | **Load the head (glTF)** | tinygltf; new `mesh.*` reads positions, normals, UVs, indices and the albedo texture | `MeshPass` replaces `TrianglePass` (same shape: constructor builds the pipeline, `record()` draws). |

### January, part 1 (4 – 17 Jan): G-buffer and lighting

- Offscreen images (albedo, normal, depth, mask), created and resized with the swapchain.
- `GBufferPass`: draws the mesh into those images (multiple colour attachments in `beginRendering`).
- `LightingPass`: compute or full-screen pass, reads the G-buffer, Lambert / Blinn-Phong, writes the final image.
- Debug view: a key switches between albedo, normal, depth, mask and lit result.
- More barriers: G-buffer images go from colour attachment to shader read.

### January, part 2 (18 – 31 Jan): first neural pass

- `neural-face-training`: tiny per-pixel MLP, input = G-buffer values, target = the Phong result first (easy data,
  checks the whole chain), later Blender Cycles skin renders. Export weights as `.bin` + `.json`.
- `WeightLoader`: reads the files into a storage buffer.
- `NeuralPass`: compute shader, one thread per pixel, dense layers + activations; writes the final image.
- Test: run the same inputs in PyTorch and on the GPU, compare numbers (like `vector_add_test`).
- Demo: classic vs. neural shading side by side.

## 12. Glossary

| Term | Meaning |
| --- | --- |
| Instance | Connection between the program and the Vulkan loader/driver |
| Layer | Code between program and driver; the validation layer checks API use |
| Extension | Optional feature, e.g. `VK_KHR_swapchain` |
| Physical device | A GPU |
| Logical device | Our session with a GPU; creates every other object |
| Queue / queue family | Where work is submitted / a group of queues with the same abilities |
| Surface | A window as Vulkan sees it |
| Swapchain | Ring of images owned by the window system |
| Image / image view | GPU memory holding pixels / how to interpret it |
| SPIR-V | Binary shader format Vulkan consumes; we compile GLSL to it |
| Pipeline | All shaders and fixed state for drawing (or computing), baked into one object |
| Pipeline layout | What resources (descriptor sets, push constants) the shaders use |
| Descriptor set | A group of resource bindings (buffers, textures) given to shaders |
| Push constant | Small data (up to ~128 bytes) written straight into the command buffer |
| Dynamic rendering | Vulkan 1.3: `beginRendering`/`endRendering` instead of render pass + framebuffer objects |
| Dynamic state | Pipeline state set while recording (here viewport, scissor) |
| Command buffer / pool | Recorded list of GPU commands / where they are allocated from |
| Barrier | Orders work and changes image layouts |
| Image layout | Internal arrangement of an image for a use (attachment, shader read, present) |
| Semaphore | GPU ↔ GPU signal |
| Fence | GPU → CPU signal |
| Frames in flight | How many frames the CPU may prepare before waiting for the GPU |
| G-buffer | Images with per-pixel surface data (albedo, normal, depth); the network input later |
