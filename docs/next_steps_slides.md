---
marp: true
theme: default
paginate: true
style: |
  section { font-size: 24px; }
  table { font-size: 20px; }
---

# Neural Face Rendering in Vulkan
### Next steps

Mahdi Falah · Supervisor: Prof. Hlavacs · November 2026

**Goal:** make a computer-generated face look more like a real photo, in real time, using small neural networks
that I train myself on public face data.

---

# Related work: what I take over

| Link | What it is | Take over | Leave out |
| --- | --- | --- | --- |
| [Utsubo cheetah](https://utsubo-neural.utsubo.io/) | Network trained on offline renders of one asset, 60 fps in WebGPU | Train on offline renders of one asset (my head) | WebGPU / browser |
| [Grassi clouds](https://charlesgrassi.dev/blog/neural-volumetric-clouds/) | Tiny MLP replaces one lighting term, checked against a path tracer | Replace one part only; measure error + GPU cost | Clouds, Unity/HLSL |
| [NVIDIA blog](https://developer.nvidia.com/blog/how-to-get-started-with-neural-shading-for-your-game-or-application/) | Neural shading: Slang, cooperative vectors, neural materials | Neural material idea; Slang; Tensor Cores | Full RTXNS SDK |
| [SIGGRAPH course](https://research.nvidia.com/labs/rtr/publication/duca2025neural/) | From MLP training basics to Tensor-Core deployment | Training tricks; cooperative matrix | Neural texture compression |
| [Vienna engine](https://github.com/hlavacs/Vienna-WebGPU-Engine) | Supervisor's WebGPU engine with a deferred renderer | G-buffer / pass structure as reference | The engine itself (I use Vulkan) |

---

# Decision: Vulkan instead of WebGPU

| | Vulkan | WebGPU |
| --- | --- | --- |
| Industry use | Standard for games and engines | Mainly browser and teaching |
| Tensor Cores (cooperative matrix) | Yes | No (only experimental) |
| fp16, subgroups, GPU profiling | Yes, full control | Optional, limited |
| Neural shading tools (Slang, RTXNS, NVIDIA course) | Built for Vulkan / D3D12 | Not supported |
| Browser and Mac | Mac via MoltenVK, no browser | Yes |
| Ready-made renderer | No, I write my own | Yes (Vienna engine) |

**Why:** faster networks through Tensor Cores, and Vulkan is a skill I want to learn properly.
**Cost:** about 1–2 extra months to write a small renderer myself.

---

# Stack and training data

**Runtime (repo `VulkanNR`):** C++20, Vulkan 1.3, GLSL / Slang, SDL3, ImGui, tinygltf, VMA
**Training (repo `neural-face-training`):** Python, PyTorch; exports weights as `.bin` + `.json`

**Data, all trained by me:**
- Public face photos: FFHQ, CelebA-HQ (research use only)
- 3D face fits of those photos (FLAME with DECA / EMOCA)
- A scanned head rendered in Blender Cycles (CC BY)
- **My own photos:** a small personal set as test data, or to fine-tune for one face.
  No licence problems, but too few photos to train on alone.

Two tasks: **A** neural skin shader on one head, **B** face enhancer (CG face → photo look)

---

# Next steps

| When | Step |
| --- | --- |
| Dec | Learn Vulkan graphics: window, swapchain, sync, triangle, mesh, camera |
| Jan | G-buffer + simple lighting; first training runs in PyTorch (learning) |
| Feb | Load my weights in Vulkan; GPU vs. PyTorch tests; Track A |
| Mar – Apr | Track B face enhancer; Tensor Cores (cooperative matrix) |
| May – Jun | Evaluation (quality, speed), thesis writing |

**First step now:** open a window and draw a triangle in `VulkanNR`.
