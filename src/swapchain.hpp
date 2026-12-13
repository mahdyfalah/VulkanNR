#pragma once

#include <vulkan/vulkan_raii.hpp>

#include <vector>

struct VulkanContext;

// The images shown in the window. Recreated when the window size changes.
class Swapchain {
public:
  Swapchain(const VulkanContext& ctx, vk::Extent2D windowExtent);
  // The caller must make sure the GPU no longer uses the old images.
  void recreate(vk::Extent2D windowExtent);

  vk::raii::SwapchainKHR swapchain = nullptr;
  vk::Format format = vk::Format::eUndefined;
  vk::Extent2D extent;
  std::vector<vk::Image> images;
  std::vector<vk::raii::ImageView> views;

private:
  const VulkanContext& ctx_;
};
