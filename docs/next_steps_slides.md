---
marp: true
theme: default
paginate: true
style: |
  section { font-size: 24px; }
  table { font-size: 20px; }
---

# Neural Face Rendering in Vulkan
### Progress and next steps

Mahdi Falah · Supervisor: Prof. Hlavacs · December 2026

**Since last meeting:** first window and triangle in `VulkanNR`.
**Next:** from the triangle to a lit 3D head, then the first neural pass by end of January.

---
# Done: window and triangle

<style scoped>section { font-size: 20px; }</style>

![bg right:42% contain](images/triangle.png)

First graphics output of `VulkanNR`, following the Khronos Vulkan tutorial.

- **Window:** GLFW window + Vulkan surface
- **Device:** RTX 4070 Ti, one queue for graphics, compute, present
- **Swapchain:** 3 images shown in turn (vsync), rebuilt on resize
- **Pipeline:** vertex + fragment shader; corners and colours are in the shader, the GPU blends them
- **Frame loop:** 2 frames in flight, fences + semaphores
- Vulkan 1.3 **dynamic rendering** (no render pass objects)
- **Validation layer** in Debug: no errors or warnings

---

# Code structure

Each part is a small class, so later passes plug in without touching the rest.

| File | Job |
| --- | --- |
| `window.*` | GLFW window, Vulkan surface, resize events |
| `vulkan_context.*` | Instance, validation, GPU, device, queue |
| `swapchain.*` | Images shown on screen; rebuilt on resize |
| `renderer.*` | Frame loop: wait, acquire image, record, submit, present |
| `triangle_pass.*` | Pipeline + draw commands. **Template for every later pass** |
| `tests/vector_add.cpp` | Compute check from milestone 1 (GPU result = CPU result) |

New pass (mesh, G-buffer, lighting, neural) = new class with a constructor that builds the pipeline and a
`record()` method; the renderer calls it each frame.

Full walkthrough for learning: `docs/how_the_code_works.md`

---

# How to run

Needs: Vulkan SDK, CMake 3.19+, Visual Studio 2022 (GLFW is downloaded by CMake).

```
git clone https://github.com/mahdyfalah/VulkanNR
cd VulkanNR
cmake -S . -B build
cmake --build build --config Debug
build\Debug\vulkannr.exe          # window with the triangle (validation on)
build\Debug\vector_add_test.exe   # compute check, prints "OK"
```

`--config Release` builds without the validation layer.

---

# Supervisor feedback (1 Dec) in the plan

| Note | Where it goes |
| --- | --- |
| Follow the Khronos Vulkan tutorial | Triangle done; holidays: buffers, textures, depth, models |
| Keep the ViennaVulkanEngine in mind | Reference for how a larger engine splits its passes; not built on |
| Subsurface scattering | Main skin effect, and the target of the neural skin shader (Track A) |
| Global illumination | Ground truth in Blender Cycles renders used as training data |
| Rendering trees etc. | Not needed for faces; left out |

---

# Loading a 3D model (the head)

**When:** last week of the holiday milestone, after vertex buffers, uniforms, textures and depth.
Before that, a hard-coded cube is enough to test the camera.

**Format: glTF 2.0 (`.glb`), loaded with tinygltf**
- One file with mesh, normals, UVs, textures and materials
- Blender and Sketchfab export it; the scanned head and FLAME fits can be converted to it
- OBJ (tinyobjloader, used in the tutorial) has no proper materials; fine for a first test only

**What the renderer needs from the model:** positions, normals, UVs, albedo texture.
These later become the G-buffer, which is the network's input.

---

# Next milestones

| When | Milestone | Shown at the end |
| --- | --- | --- |
| 14 Dec – 3 Jan (3 weeks) | Learn the triangle code with the tutorial; vertex/index buffers, uniform buffer, camera (GLM), depth buffer, textures; **load a head in glTF** | Camera orbiting a textured head |
| 4 – 17 Jan (2 weeks) | **G-buffer** (albedo, normal, depth, mask) in offscreen images; **lighting pass** (Lambert / Blinn-Phong); compute pass that reads the G-buffer and writes the screen | Lit head + a view of each G-buffer channel |
| 18 – 31 Jan (2 weeks) | **First neural pass end to end:** tiny per-pixel MLP in PyTorch (G-buffer → colour; first learns the Phong result), export weights, run it in a compute shader, compare GPU vs. PyTorch | **End-of-semester demo:** classic vs. neural shading side by side |

Reading along the way: skin subsurface scattering (GPU Gems 3 ch. 14, separable SSS by Jimenez et al.).

---

# Next semester

| Step | Content |
| --- | --- |
| Track A: neural skin shader | Train on Blender Cycles renders of the head with subsurface scattering and GI |
| Track B: face enhancer | Small U-Net: CG face → photo look, trained on FFHQ / CelebA-HQ + FLAME fits |
| Speed | Tensor Cores (cooperative matrix), fp16 |
| Evaluation | PSNR, SSIM, LPIPS; GPU time per pass |
| Thesis | Writing |
