# VulkanNR

Real-time neural face rendering in **Vulkan**. Small neural networks, trained by me on public face data, run in
compute shaders and make a computer-generated face look more like a real photo.

Training code is in a separate repo: [neural-face-training](https://github.com/mahdyfalah/neural-face-training).

**Status:** starting implementation. Slides with related work, the decision and next steps:
[docs/next_steps_slides.pdf](docs/next_steps_slides.pdf) (source: [next_steps_slides.md](docs/next_steps_slides.md)).

## Why Vulkan

Industry standard for games, access to Tensor Cores (cooperative matrix), fp16 and subgroups, and the neural shading
tools (Slang, NVIDIA RTXNS) target it. WebGPU was considered (the supervisor's Vienna engine), but it has no Tensor
Core access and teaches less low-level GPU work.

## Plan

| When | Milestone | Deliverable | Status |
| --- | --- | --- | --- |
| Oct–Nov 2026 | Research, project setup, Vulkan compute template | `vector_add_test` | Done |
| 13 Dec | Window and triangle (Vulkan 1.3, dynamic rendering) | Coloured triangle, validation clean | Done |
| 14 Dec – 3 Jan (3 weeks) | Learn the triangle code with the [Khronos tutorial](https://docs.vulkan.org/tutorial/latest/00_Introduction.html); then vertex/index buffers, uniform buffer, depth buffer, camera, load a head mesh (glTF/OBJ) with an albedo texture | Orbit camera around a textured head | To do |
| 4 – 17 Jan (2 weeks) | G-buffer (albedo, normal, depth, mask) into offscreen images; lighting pass (Lambert/Blinn-Phong); compute pass that reads the G-buffer and writes the screen | Lit head plus a debug view per G-buffer channel | To do |
| 18 – 31 Jan (2 weeks) | First neural pass end to end: tiny per-pixel MLP in [neural-face-training](https://github.com/mahdyfalah/neural-face-training) (G-buffer → colour, first target: the Phong result, then Cycles skin renders), export weights, compute-shader inference, GPU vs. PyTorch test | End-of-semester demo: classic vs. neural shading side by side | To do |
| Summer semester | Track A: neural skin shader with subsurface scattering targets; Track B: face enhancer (CG face → photo look); Tensor Cores (cooperative matrix, fp16); evaluation (PSNR, SSIM, LPIPS, ms per pass); thesis | Thesis | To do |

Background reading along the way (from supervisor notes): subsurface scattering for skin (GPU Gems 3 ch. 14,
separable SSS by Jimenez et al.), global illumination as a source of training targets, and the ViennaVulkanEngine
as a reference for how a larger Vulkan engine is structured.

## Build and run

Needs the Vulkan SDK, CMake 3.19+ and a C++20 compiler. GLFW is downloaded by CMake.

### macOS (Apple Silicon)

Install CMake and the Vulkan/MoltenVK tools with Homebrew:

```
brew install cmake vulkan-loader molten-vk shaderc vulkan-validationlayers
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
```

Homebrew installs MoltenVK's driver manifest and the validation layer library outside the default search paths, so set
these environment variables when running:

```
export VK_DRIVER_FILES=/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json
export VK_LAYER_PATH=/opt/homebrew/share/vulkan/explicit_layer.d
export DYLD_LIBRARY_PATH=/opt/homebrew/lib
./build/vulkannr
./build/vector_add_test
```

The windowed app uses MoltenVK to run Vulkan over Apple's Metal API. The portability extensions are enabled
automatically when the driver exposes them. If the validation layer library cannot be loaded, the app warns and
continues without validation.

### Windows

Install the Vulkan SDK and Visual Studio 2022, then build and run:

```
cmake -S . -B build
cmake --build build --config Debug
build\Debug\vulkannr.exe          # window with a triangle; Debug builds enable the validation layer
build\Debug\vector_add_test.exe   # GPU compute check against the CPU
```

## Layout

```
docs/                   slides, architecture, notes, how_the_code_works.md (walkthrough for learning)
shaders/                GLSL shaders, compiled to build/shaders/<name>.spv
src/main.cpp            creates the window, Vulkan context and renderer; runs the loop
src/window.*            GLFW window and Vulkan surface
src/vulkan_context.*    instance, validation, GPU, device, queue
src/swapchain.*         swapchain images, recreated on resize
src/renderer.*          frame loop: frames in flight, sync, image layouts, submit, present
src/triangle_pass.*     pipeline and draw commands; template for later passes
src/shader.hpp          SPIR-V loading
tests/vector_add.cpp    compute sanity check
```

To add a pass (mesh, G-buffer, neural), copy the shape of `TrianglePass`: build the pipeline in the constructor, add
a `record()` method, own it in `Renderer` and call it from `Renderer::record()`.

## Progress log

| Date | Progress | Next step |
| --- | --- | --- |
| 2026-10-12 | Reviewed reference repos; GPU detected | First compute test |
| 2026-10-23 | Plan and compute template | Supervisor feedback |
| 2026-11-29 | Switched to neural face rendering; chose Vulkan; training repo created | Window and triangle |
| 2026-12-13 | Window and triangle with Vulkan 1.3 (dynamic rendering, synchronization2, 2 frames in flight); compute check moved to `tests/` | Learn it; mesh and camera |
