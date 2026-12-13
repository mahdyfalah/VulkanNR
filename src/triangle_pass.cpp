#include "triangle_pass.hpp"

#include "shader.hpp"

#include <array>

TrianglePass::TrianglePass(const vk::raii::Device& device, vk::Format colorFormat) {
  vk::raii::ShaderModule vert = loadShader(device, "triangle.vert");
  vk::raii::ShaderModule frag = loadShader(device, "triangle.frag");
  std::array stages{
      vk::PipelineShaderStageCreateInfo{.stage = vk::ShaderStageFlagBits::eVertex, .module = *vert, .pName = "main"},
      vk::PipelineShaderStageCreateInfo{.stage = vk::ShaderStageFlagBits::eFragment, .module = *frag, .pName = "main"}};

  vk::PipelineVertexInputStateCreateInfo vertexInput{};  // no vertex buffers yet
  vk::PipelineInputAssemblyStateCreateInfo inputAssembly{.topology = vk::PrimitiveTopology::eTriangleList};
  vk::PipelineViewportStateCreateInfo viewport{.viewportCount = 1, .scissorCount = 1};
  vk::PipelineRasterizationStateCreateInfo rasterization{.polygonMode = vk::PolygonMode::eFill,
                                                         .cullMode = vk::CullModeFlagBits::eBack,
                                                         .frontFace = vk::FrontFace::eClockwise,
                                                         .lineWidth = 1.0f};
  vk::PipelineMultisampleStateCreateInfo multisample{.rasterizationSamples = vk::SampleCountFlagBits::e1};
  vk::PipelineColorBlendAttachmentState blendAttachment{
      .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
                        vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA};
  vk::PipelineColorBlendStateCreateInfo blend{.attachmentCount = 1, .pAttachments = &blendAttachment};
  // Viewport and scissor are set per frame, so a window resize does not need a new pipeline.
  std::array dynamicStates{vk::DynamicState::eViewport, vk::DynamicState::eScissor};
  vk::PipelineDynamicStateCreateInfo dynamic{.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
                                             .pDynamicStates = dynamicStates.data()};

  layout_ = vk::raii::PipelineLayout(device, vk::PipelineLayoutCreateInfo{});

  // Dynamic rendering: the pipeline only needs the attachment formats, not a render pass object.
  vk::PipelineRenderingCreateInfo rendering{.colorAttachmentCount = 1, .pColorAttachmentFormats = &colorFormat};
  vk::GraphicsPipelineCreateInfo info{.pNext = &rendering,
                                      .stageCount = static_cast<uint32_t>(stages.size()),
                                      .pStages = stages.data(),
                                      .pVertexInputState = &vertexInput,
                                      .pInputAssemblyState = &inputAssembly,
                                      .pViewportState = &viewport,
                                      .pRasterizationState = &rasterization,
                                      .pMultisampleState = &multisample,
                                      .pColorBlendState = &blend,
                                      .pDynamicState = &dynamic,
                                      .layout = *layout_};
  pipeline_ = vk::raii::Pipeline(device, nullptr, info);
}

void TrianglePass::record(const vk::raii::CommandBuffer& cmd, vk::ImageView target, vk::Extent2D extent) const {
  vk::RenderingAttachmentInfo color{.imageView = target,
                                    .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
                                    .loadOp = vk::AttachmentLoadOp::eClear,
                                    .storeOp = vk::AttachmentStoreOp::eStore,
                                    .clearValue = vk::ClearColorValue(0.02f, 0.02f, 0.03f, 1.0f)};
  vk::RenderingInfo renderingInfo{.renderArea = {{0, 0}, extent},
                                  .layerCount = 1,
                                  .colorAttachmentCount = 1,
                                  .pColorAttachments = &color};

  cmd.beginRendering(renderingInfo);
  cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *pipeline_);
  cmd.setViewport(0, vk::Viewport{0.0f, 0.0f, static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f});
  cmd.setScissor(0, vk::Rect2D{{0, 0}, extent});
  cmd.draw(3, 1, 0, 0);
  cmd.endRendering();
}
