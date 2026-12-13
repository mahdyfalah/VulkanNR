#include "swapchain.hpp"

#include "vulkan_context.hpp"

#include <algorithm>
#include <limits>

Swapchain::Swapchain(const VulkanContext& ctx, vk::Extent2D windowExtent) : ctx_(ctx) { recreate(windowExtent); }

void Swapchain::recreate(vk::Extent2D windowExtent) {
  const auto& gpu = ctx_.physicalDevice;
  auto caps = gpu.getSurfaceCapabilitiesKHR(*ctx_.surface);

  // 8-bit sRGB if available, so the GPU converts linear shader output to sRGB on write.
  auto formats = gpu.getSurfaceFormatsKHR(*ctx_.surface);
  vk::SurfaceFormatKHR surfaceFormat = formats[0];
  for (const auto& f : formats)
    if (f.format == vk::Format::eB8G8R8A8Srgb && f.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear) surfaceFormat = f;
  format = surfaceFormat.format;

  if (caps.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
    extent = caps.currentExtent;
  } else {
    extent = vk::Extent2D{std::clamp(windowExtent.width, caps.minImageExtent.width, caps.maxImageExtent.width),
                          std::clamp(windowExtent.height, caps.minImageExtent.height, caps.maxImageExtent.height)};
  }

  uint32_t imageCount = std::max(3u, caps.minImageCount);
  if (caps.maxImageCount > 0) imageCount = std::min(imageCount, caps.maxImageCount);

  vk::SwapchainCreateInfoKHR info{.surface = *ctx_.surface,
                                  .minImageCount = imageCount,
                                  .imageFormat = format,
                                  .imageColorSpace = surfaceFormat.colorSpace,
                                  .imageExtent = extent,
                                  .imageArrayLayers = 1,
                                  .imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
                                  .imageSharingMode = vk::SharingMode::eExclusive,
                                  .preTransform = caps.currentTransform,
                                  .compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
                                  .presentMode = vk::PresentModeKHR::eFifo,  // vsync, always supported
                                  .clipped = vk::True,
                                  .oldSwapchain = *swapchain};
  vk::raii::SwapchainKHR next(ctx_.device, info);

  views.clear();
  swapchain = std::move(next);
  images = swapchain.getImages();
  for (vk::Image image : images) {
    views.emplace_back(ctx_.device, vk::ImageViewCreateInfo{.image = image,
                                                            .viewType = vk::ImageViewType::e2D,
                                                            .format = format,
                                                            .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}});
  }
}
