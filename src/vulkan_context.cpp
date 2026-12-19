#include "vulkan_context.hpp"

#include "window.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <vector>

namespace {

#ifdef NDEBUG
constexpr bool kWantValidation = false;
#else
constexpr bool kWantValidation = true;
#endif

constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";
const std::vector<const char*> kDeviceExtensions = {vk::KHRSwapchainExtensionName};

VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
                                               vk::DebugUtilsMessageTypeFlagsEXT,
                                               const vk::DebugUtilsMessengerCallbackDataEXT* data, void*) {
  std::fprintf(stderr, "[vulkan %s] %s\n", vk::to_string(severity).c_str(), data->pMessage);
  return vk::False;
}

bool hasLayer(const vk::raii::Context& context, const char* name) {
  auto layers = context.enumerateInstanceLayerProperties();
  return std::any_of(layers.begin(), layers.end(),
                     [&](const vk::LayerProperties& l) { return std::strcmp(l.layerName, name) == 0; });
}

bool hasInstanceExtension(const vk::raii::Context& context, const char* name) {
  auto extensions = context.enumerateInstanceExtensionProperties();
  return std::any_of(extensions.begin(), extensions.end(),
                     [&](const vk::ExtensionProperties& e) { return std::strcmp(e.extensionName, name) == 0; });
}

bool hasDeviceExtensions(const vk::raii::PhysicalDevice& gpu) {
  auto available = gpu.enumerateDeviceExtensionProperties();
  return std::all_of(kDeviceExtensions.begin(), kDeviceExtensions.end(), [&](const char* name) {
    return std::any_of(available.begin(), available.end(),
                       [&](const vk::ExtensionProperties& e) { return std::strcmp(e.extensionName, name) == 0; });
  });
}

bool hasDeviceExtension(const vk::raii::PhysicalDevice& gpu, const char* name) {
  auto extensions = gpu.enumerateDeviceExtensionProperties();
  return std::any_of(extensions.begin(), extensions.end(),
                     [&](const vk::ExtensionProperties& e) { return std::strcmp(e.extensionName, name) == 0; });
}

std::optional<uint32_t> findQueueFamily(const vk::raii::PhysicalDevice& gpu, const vk::raii::SurfaceKHR& surface) {
  auto families = gpu.getQueueFamilyProperties();
  for (uint32_t i = 0; i < families.size(); ++i) {
    auto flags = families[i].queueFlags;
    if ((flags & vk::QueueFlagBits::eGraphics) && (flags & vk::QueueFlagBits::eCompute) &&
        gpu.getSurfaceSupportKHR(i, *surface))
      return i;
  }
  return std::nullopt;
}

}  // namespace

VulkanContext::VulkanContext(const Window& window) {
  bool validation = kWantValidation && hasLayer(context, kValidationLayer);
  if (kWantValidation && !validation) std::fprintf(stderr, "validation layer not found, running without it\n");

  vk::ApplicationInfo appInfo{.pApplicationName = "VulkanNR", .pEngineName = "VulkanNR", .apiVersion = vk::ApiVersion13};
  std::vector<const char*> layers;
  std::vector<const char*> extensions = window.requiredInstanceExtensions();
  vk::InstanceCreateFlags instanceFlags{};
  if (hasInstanceExtension(context, vk::KHRPortabilityEnumerationExtensionName)) {
    extensions.push_back(vk::KHRPortabilityEnumerationExtensionName);
    instanceFlags |= vk::InstanceCreateFlagBits::eEnumeratePortabilityKHR;
  }
  if (validation) {
    layers.push_back(kValidationLayer);
    extensions.push_back(vk::EXTDebugUtilsExtensionName);
  }
  vk::InstanceCreateInfo instanceInfo{.flags = instanceFlags,
                                      .pApplicationInfo = &appInfo,
                                      .enabledLayerCount = static_cast<uint32_t>(layers.size()),
                                      .ppEnabledLayerNames = layers.data(),
                                      .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
                                      .ppEnabledExtensionNames = extensions.data()};
  try {
    instance = vk::raii::Instance(context, instanceInfo);
  } catch (const vk::SystemError& error) {
    if (!validation || error.code() != vk::make_error_code(vk::Result::eErrorLayerNotPresent)) throw;
    std::fprintf(stderr, "validation layer could not be loaded (%s), running without it\n", error.what());
    validation = false;
    layers.clear();
    extensions.pop_back();
    instanceInfo.enabledLayerCount = 0;
    instanceInfo.ppEnabledLayerNames = nullptr;
    instanceInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
    instanceInfo.ppEnabledExtensionNames = extensions.data();
    instance = vk::raii::Instance(context, instanceInfo);
  }

  if (validation) {
    using Severity = vk::DebugUtilsMessageSeverityFlagBitsEXT;
    using Type = vk::DebugUtilsMessageTypeFlagBitsEXT;
    debugMessenger = instance.createDebugUtilsMessengerEXT(
        {.messageSeverity = Severity::eWarning | Severity::eError,
         .messageType = Type::eGeneral | Type::eValidation | Type::ePerformance,
         .pfnUserCallback = &debugCallback});
  }

  surface = window.createSurface(instance);

  // Pick a Vulkan 1.3 GPU that can draw to the surface; prefer a discrete one.
  auto gpus = instance.enumeratePhysicalDevices();
  std::optional<size_t> best;
  for (size_t i = 0; i < gpus.size(); ++i) {
    if (gpus[i].getProperties().apiVersion < vk::ApiVersion13 || !hasDeviceExtensions(gpus[i])) continue;
    auto family = findQueueFamily(gpus[i], surface);
    if (!family) continue;
    bool discrete = gpus[i].getProperties().deviceType == vk::PhysicalDeviceType::eDiscreteGpu;
    if (!best || discrete) {
      best = i;
      queueFamily = *family;
      if (discrete) break;
    }
  }
  if (!best) throw std::runtime_error("no GPU with Vulkan 1.3 and presentation support");
  physicalDevice = gpus[*best];
  std::printf("GPU: %s\n", physicalDevice.getProperties().deviceName.data());

  std::vector<const char*> deviceExtensions = kDeviceExtensions;
  if (hasDeviceExtension(physicalDevice, "VK_KHR_portability_subset"))
    deviceExtensions.push_back("VK_KHR_portability_subset");

  // Vulkan 1.3 core features: render without render pass objects, and the simpler barrier/submit API.
  vk::StructureChain<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features> features{
      {}, {.synchronization2 = vk::True, .dynamicRendering = vk::True}};
  float priority = 1.0f;
  vk::DeviceQueueCreateInfo queueInfo{.queueFamilyIndex = queueFamily, .queueCount = 1, .pQueuePriorities = &priority};
  vk::DeviceCreateInfo deviceInfo{.pNext = &features.get<vk::PhysicalDeviceFeatures2>(),
                                  .queueCreateInfoCount = 1,
                                  .pQueueCreateInfos = &queueInfo,
                                  .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
                                  .ppEnabledExtensionNames = deviceExtensions.data()};
  device = vk::raii::Device(physicalDevice, deviceInfo);
  queue = vk::raii::Queue(device, queueFamily, 0);
}
