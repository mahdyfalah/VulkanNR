#pragma once

#include <vulkan/vulkan_raii.hpp>

#include <cstdint>

class Window;

// Everything that lives for the whole program: instance, validation, surface, GPU, device and queue.
// Members are destroyed in reverse order, so the device goes before the instance.
struct VulkanContext {
  explicit VulkanContext(const Window& window);

  vk::raii::Context context;
  vk::raii::Instance instance = nullptr;
  vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
  vk::raii::SurfaceKHR surface = nullptr;
  vk::raii::PhysicalDevice physicalDevice = nullptr;
  vk::raii::Device device = nullptr;
  uint32_t queueFamily = 0;  // one queue for graphics, compute and present
  vk::raii::Queue queue = nullptr;
};
