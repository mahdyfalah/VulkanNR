#include "renderer.hpp"

#include "vulkan_context.hpp"
#include "window.hpp"

#include <limits>
#include <stdexcept>

namespace {

void transitionImage(const vk::raii::CommandBuffer& cmd, vk::Image image, vk::ImageLayout oldLayout,
                     vk::ImageLayout newLayout, vk::PipelineStageFlags2 srcStage, vk::AccessFlags2 srcAccess,
                     vk::PipelineStageFlags2 dstStage, vk::AccessFlags2 dstAccess) {
  vk::ImageMemoryBarrier2 barrier{.srcStageMask = srcStage,
                                  .srcAccessMask = srcAccess,
                                  .dstStageMask = dstStage,
                                  .dstAccessMask = dstAccess,
                                  .oldLayout = oldLayout,
                                  .newLayout = newLayout,
                                  .srcQueueFamilyIndex = vk::QueueFamilyIgnored,
                                  .dstQueueFamilyIndex = vk::QueueFamilyIgnored,
                                  .image = image,
                                  .subresourceRange = {vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1}};
  cmd.pipelineBarrier2(vk::DependencyInfo{.imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &barrier});
}

}  // namespace

Renderer::Renderer(const VulkanContext& ctx, Window& window)
    : ctx_(ctx),
      window_(window),
      swapchain_(ctx, window.framebufferExtent()),
      trianglePass_(ctx.device, swapchain_.format) {
  commandPool_ = vk::raii::CommandPool(
      ctx.device, vk::CommandPoolCreateInfo{.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
                                            .queueFamilyIndex = ctx.queueFamily});
  commandBuffers_ = vk::raii::CommandBuffers(
      ctx.device, vk::CommandBufferAllocateInfo{.commandPool = *commandPool_,
                                                .level = vk::CommandBufferLevel::ePrimary,
                                                .commandBufferCount = kFramesInFlight});
  for (uint32_t i = 0; i < kFramesInFlight; ++i) {
    imageAvailable_.emplace_back(ctx.device, vk::SemaphoreCreateInfo{});
    inFlight_.emplace_back(ctx.device, vk::FenceCreateInfo{.flags = vk::FenceCreateFlagBits::eSignaled});
  }
  createRenderFinishedSemaphores();
}

Renderer::~Renderer() { ctx_.device.waitIdle(); }

void Renderer::drawFrame() {
  // Wait until the GPU is done with the previous use of this frame's command buffer.
  if (ctx_.device.waitForFences(*inFlight_[frame_], vk::True, std::numeric_limits<uint64_t>::max()) != vk::Result::eSuccess)
    throw std::runtime_error("waitForFences failed");

  auto [acquireResult, imageIndex] =
      swapchain_.swapchain.acquireNextImage(std::numeric_limits<uint64_t>::max(), *imageAvailable_[frame_], nullptr);
  if (acquireResult == vk::Result::eErrorOutOfDateKHR) {
    recreateSwapchain();
    return;
  }
  if (acquireResult != vk::Result::eSuccess && acquireResult != vk::Result::eSuboptimalKHR)
    throw std::runtime_error("acquireNextImage failed");

  // Reset only once we know we will submit, otherwise the next wait would never return.
  ctx_.device.resetFences(*inFlight_[frame_]);
  const vk::raii::CommandBuffer& cmd = commandBuffers_[frame_];
  cmd.reset();
  record(cmd, imageIndex);

  vk::SemaphoreSubmitInfo waitInfo{.semaphore = *imageAvailable_[frame_],
                                   .stageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput};
  vk::CommandBufferSubmitInfo cmdInfo{.commandBuffer = *cmd};
  vk::SemaphoreSubmitInfo signalInfo{.semaphore = *renderFinished_[imageIndex],
                                     .stageMask = vk::PipelineStageFlagBits2::eColorAttachmentOutput};
  ctx_.queue.submit2(vk::SubmitInfo2{.waitSemaphoreInfoCount = 1,
                                     .pWaitSemaphoreInfos = &waitInfo,
                                     .commandBufferInfoCount = 1,
                                     .pCommandBufferInfos = &cmdInfo,
                                     .signalSemaphoreInfoCount = 1,
                                     .pSignalSemaphoreInfos = &signalInfo},
                     *inFlight_[frame_]);

  vk::Semaphore renderFinished = *renderFinished_[imageIndex];
  vk::SwapchainKHR swapchain = *swapchain_.swapchain;
  vk::Result presentResult = ctx_.queue.presentKHR(vk::PresentInfoKHR{.waitSemaphoreCount = 1,
                                                                      .pWaitSemaphores = &renderFinished,
                                                                      .swapchainCount = 1,
                                                                      .pSwapchains = &swapchain,
                                                                      .pImageIndices = &imageIndex});
  bool resized = window_.takeResized();
  if (presentResult == vk::Result::eErrorOutOfDateKHR || presentResult == vk::Result::eSuboptimalKHR || resized)
    recreateSwapchain();
  else if (presentResult != vk::Result::eSuccess)
    throw std::runtime_error("presentKHR failed");

  frame_ = (frame_ + 1) % kFramesInFlight;
}

void Renderer::record(const vk::raii::CommandBuffer& cmd, uint32_t imageIndex) {
  vk::Image image = swapchain_.images[imageIndex];
  cmd.begin(vk::CommandBufferBeginInfo{.flags = vk::CommandBufferUsageFlagBits::eOneTimeSubmit});

  transitionImage(cmd, image, vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
                  vk::PipelineStageFlagBits2::eColorAttachmentOutput, {},
                  vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite);

  trianglePass_.record(cmd, *swapchain_.views[imageIndex], swapchain_.extent);

  transitionImage(cmd, image, vk::ImageLayout::eColorAttachmentOptimal, vk::ImageLayout::ePresentSrcKHR,
                  vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::AccessFlagBits2::eColorAttachmentWrite,
                  vk::PipelineStageFlagBits2::eBottomOfPipe, {});

  cmd.end();
}

void Renderer::recreateSwapchain() {
  vk::Extent2D extent = window_.framebufferExtent();
  if (extent.width == 0 || extent.height == 0) return;  // window closed while minimized
  ctx_.device.waitIdle();
  swapchain_.recreate(extent);
  createRenderFinishedSemaphores();
}

void Renderer::createRenderFinishedSemaphores() {
  renderFinished_.clear();
  for (size_t i = 0; i < swapchain_.images.size(); ++i) renderFinished_.emplace_back(ctx_.device, vk::SemaphoreCreateInfo{});
}
