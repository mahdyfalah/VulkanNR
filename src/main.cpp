// VulkanNR: opens a window and draws a triangle with Vulkan 1.3.
#include "renderer.hpp"
#include "vulkan_context.hpp"
#include "window.hpp"

#include <cstdio>
#include <exception>

int main() {
  try {
    Window window(1280, 720, "VulkanNR");
    VulkanContext context(window);
    Renderer renderer(context, window);
    while (!window.shouldClose()) {
      window.pollEvents();
      renderer.drawFrame();
    }
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
  }
  return 0;
}
