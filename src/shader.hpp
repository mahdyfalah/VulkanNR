#pragma once

#include <vulkan/vulkan_raii.hpp>

#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

// Loads SHADER_DIR/<name>.spv, which CMake compiles from shaders/<name> (e.g. "triangle.vert").
inline vk::raii::ShaderModule loadShader(const vk::raii::Device& device, const std::string& name) {
  std::string path = std::string(SHADER_DIR) + "/" + name + ".spv";
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file) throw std::runtime_error("cannot open " + path);
  std::vector<uint32_t> code(static_cast<size_t>(file.tellg()) / sizeof(uint32_t));
  file.seekg(0);
  file.read(reinterpret_cast<char*>(code.data()), static_cast<std::streamsize>(code.size() * sizeof(uint32_t)));
  return vk::raii::ShaderModule(device, vk::ShaderModuleCreateInfo{.codeSize = code.size() * sizeof(uint32_t), .pCode = code.data()});
}
