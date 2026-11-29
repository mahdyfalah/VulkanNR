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

| # | Milestone | Status |
| --- | --- | --- |
| 1 | Research, project setup, Vulkan compute template | Done |
| 2 | Vulkan graphics basics: window, swapchain, mesh, camera | To do |
| 3 | G-buffer and simple lighting | To do |
| 4 | Load exported weights; GPU vs. PyTorch tests | To do |
| 5 | Track A: neural skin shader on a scanned head | To do |
| 6 | Track B: face enhancer (CG face → photo look) | To do |
| 7 | Tensor Cores, evaluation, thesis | To do |

## Build and run

Needs the Vulkan SDK, CMake 3.19+ and Visual Studio 2022.

```
cmake -S . -B build
cmake --build build --config Release
build\Release\vulkannr.exe
```

It currently runs `vector_add` on the GPU and checks it against the CPU.

## Layout

```
docs/          slides, architecture, notes
shaders/       GLSL shaders
src/main.cpp   Vulkan host
```

## Progress log

| Date | Progress | Next step |
| --- | --- | --- |
| 2026-10-12 | Reviewed reference repos; GPU detected | First compute test |
| 2026-10-23 | Plan and compute template | Supervisor feedback |
| 2026-11-29 | Switched to neural face rendering; chose Vulkan; training repo created | Window and triangle |
