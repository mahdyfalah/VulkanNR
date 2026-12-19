#include "window.hpp"

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <stdexcept>

Window::Window(uint32_t width, uint32_t height, const char* title) {
  glfwInitVulkanLoader(vkGetInstanceProcAddr);
  if (!glfwInit()) throw std::runtime_error("glfwInit failed");
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  window_ = glfwCreateWindow(static_cast<int>(width), static_cast<int>(height), title, nullptr, nullptr);
  if (!window_) {
    glfwTerminate();
    throw std::runtime_error("glfwCreateWindow failed");
  }
  glfwSetWindowUserPointer(window_, this);
  glfwSetFramebufferSizeCallback(window_, [](GLFWwindow* w, int, int) {
    static_cast<Window*>(glfwGetWindowUserPointer(w))->resized_ = true;
  });
}

Window::~Window() {
  glfwDestroyWindow(window_);
  glfwTerminate();
}

bool Window::shouldClose() const { return glfwWindowShouldClose(window_); }

void Window::pollEvents() const { glfwPollEvents(); }

vk::Extent2D Window::framebufferExtent() const {
  int width = 0, height = 0;
  glfwGetFramebufferSize(window_, &width, &height);
  while ((width == 0 || height == 0) && !glfwWindowShouldClose(window_)) {
    glfwWaitEvents();
    glfwGetFramebufferSize(window_, &width, &height);
  }
  return {static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
}

bool Window::takeResized() {
  bool resized = resized_;
  resized_ = false;
  return resized;
}

std::vector<const char*> Window::requiredInstanceExtensions() const {
  uint32_t count = 0;
  const char** names = glfwGetRequiredInstanceExtensions(&count);
  if (!names) throw std::runtime_error("GLFW found no Vulkan support");
  return {names, names + count};
}

vk::raii::SurfaceKHR Window::createSurface(const vk::raii::Instance& instance) const {
  VkSurfaceKHR surface;
  if (glfwCreateWindowSurface(*instance, window_, nullptr, &surface) != VK_SUCCESS)
    throw std::runtime_error("glfwCreateWindowSurface failed");
  return vk::raii::SurfaceKHR(instance, surface);
}
