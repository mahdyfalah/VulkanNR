#pragma once

#include <vulkan/vulkan_raii.hpp>

// Draws one hard-coded triangle into a color image.
// Every later pass (mesh, G-buffer, lighting, neural) has the same shape:
// build the pipeline once in the constructor, then record() its commands each frame.
class TrianglePass {
public:
  TrianglePass(const vk::raii::Device& device, vk::Format colorFormat);
  // `target` must be in eColorAttachmentOptimal layout.
  void record(const vk::raii::CommandBuffer& cmd, vk::ImageView target, vk::Extent2D extent) const;

private:
  vk::raii::PipelineLayout layout_ = nullptr;
  vk::raii::Pipeline pipeline_ = nullptr;
};
