#pragma once

#include "swapchain.hpp"
#include "triangle_pass.hpp"

#include <vulkan/vulkan_raii.hpp>

#include <cstdint>
#include <vector>

struct VulkanContext;
class Window;

// The frame loop: acquire a swapchain image, record the passes, submit, present.
// New passes are added as members and recorded in record().
class Renderer {
public:
  Renderer(const VulkanContext& ctx, Window& window);
  ~Renderer();  // waits for the GPU so members can be destroyed safely
  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;

  void drawFrame();

private:
  static constexpr uint32_t kFramesInFlight = 2;

  void record(const vk::raii::CommandBuffer& cmd, uint32_t imageIndex);
  void recreateSwapchain();
  void createRenderFinishedSemaphores();

  const VulkanContext& ctx_;
  Window& window_;
  Swapchain swapchain_;
  TrianglePass trianglePass_;

  vk::raii::CommandPool commandPool_ = nullptr;
  std::vector<vk::raii::CommandBuffer> commandBuffers_;  // one per frame in flight
  std::vector<vk::raii::Semaphore> imageAvailable_;       // one per frame in flight
  std::vector<vk::raii::Fence> inFlight_;                 // one per frame in flight
  std::vector<vk::raii::Semaphore> renderFinished_;       // one per swapchain image
  uint32_t frame_ = 0;
};
