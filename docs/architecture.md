# Architecture

Two repos: training in Python, runtime in Vulkan. They only share the exported weight files.

```mermaid
flowchart LR
    subgraph Training["neural-face-training (Python)"]
        D[Public face data<br/>+ own photos] --> T[PyTorch training]
        T --> W[Weights<br/>.bin + .json]
    end
    subgraph Runtime["VulkanNR (C++ / Vulkan)"]
        G[G-buffer pass<br/>albedo, normal, depth, mask] --> L[Lighting pass]
        G --> N[Neural pass<br/>compute shader]
        L --> N
        N --> O[Screen]
    end
    W --> N
```

## Runtime parts

- **Renderer:** window, swapchain, mesh and camera, G-buffer, simple lighting.
- **Weight loader:** reads `.bin` + `.json` into GPU buffers.
- **Neural pass:** compute shaders for dense layers, convolutions and activations. Later with cooperative matrices
  (Tensor Cores) and fp16.

## Two tasks

- **A: neural skin shader.** Per-pixel MLP that shades a scanned head, trained on Blender Cycles renders.
- **B: face enhancer.** Small U-Net on the face region that turns a CG face into a more photo-like one, trained on
  public face photos (FFHQ, CelebA-HQ) paired with 3D face fits.

## Testing

- GPU output vs. PyTorch on the same inputs.
- Image quality: PSNR, SSIM, LPIPS.
- GPU time per pass, with and without Tensor Cores.
