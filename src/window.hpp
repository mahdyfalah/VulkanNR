#pragma once

#include <vulkan/vulkan_raii.hpp>

#include <cstdint>
#include <vector>

struct GLFWwindow;

// The OS window (GLFW). Knows nothing about rendering except how to make a Vulkan surface.
class Window {
public:
  Window(uint32_t width, uint32_t height, const char* title);
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  bool shouldClose() const;
  void pollEvents() const;
  // Blocks while the window is minimized; returns {0, 0} only if the window is closed meanwhile.
  vk::Extent2D framebufferExtent() const;
  // True once after every resize.
  bool takeResized();

  std::vector<const char*> requiredInstanceExtensions() const;
  vk::raii::SurfaceKHR createSurface(const vk::raii::Instance& instance) const;

private:
  GLFWwindow* window_ = nullptr;
  bool resized_ = false;
};
