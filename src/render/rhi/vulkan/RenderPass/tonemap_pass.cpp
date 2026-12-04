#include "tonemap_pass.h"

#include <render/rhi/vulkan/context.h>
#include <render/rhi/vulkan/pipeline_utils.h>

Vulkan::ToneMapPass::ToneMapPass(const Context& context, vk::DescriptorSetLayout tonemap_descriptor_set_layout) : RenderPass(context)
{
	std::vector<vk::DescriptorSetLayout> tonemap_descriptor_set_layouts = {
		tonemap_descriptor_set_layout
	};

	vk::PushConstantRange exposure_push_constant_range = {
		.stageFlags = vk::ShaderStageFlagBits::eFragment,
		.offset = 0,
		.size = sizeof(float)
	};
	std::array<vk::PushConstantRange, 1> exposure_push_constant_ranges = {
		exposure_push_constant_range
	};

	vk::PipelineLayoutCreateInfo tonemap_pipeline_layout_info{
		.setLayoutCount = static_cast<uint32_t>(tonemap_descriptor_set_layouts.size()),
		.pSetLayouts = tonemap_descriptor_set_layouts.data(),
		.pushConstantRangeCount = static_cast<uint32_t>(exposure_push_constant_ranges.size()),
		.pPushConstantRanges = exposure_push_constant_ranges.data()
	};

	_pipeline_layout = vk::raii::PipelineLayout(_context.GetDevice(), tonemap_pipeline_layout_info);

	GraphicsPipelineDesc tonemap_pipeline_desc = {
		.pipeline_layout = _pipeline_layout,
		.attachment_format = context.GetSurfaceFormat().format,
		.depth_format = vk::Format::eUndefined,
		.vertex_input_attributes = {},
		.vertex_input_bindings = {},
		.cull_mode = vk::CullModeFlagBits::eNone,
		.file_name = "tonemap.spv"
	};

	_pipeline = CreateGraphicsPipeline(_context, tonemap_pipeline_desc);
}

void Vulkan::ToneMapPass::Record(vk::raii::CommandBuffer& command_buffer, const FrameContext& frame_context)
{
	vk::RenderingAttachmentInfo tonemap_attachment_info = {
		.imageView = frame_context.screen_view,
		.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
		.loadOp = vk::AttachmentLoadOp::eDontCare,
		.storeOp = vk::AttachmentStoreOp::eStore,
	};

	vk::RenderingInfo rendering_info = {
		.renderArea = { .offset = { 0, 0 }, .extent = frame_context.swap_chain_extent },
		.layerCount = 1,
		.colorAttachmentCount = 1,
		.pColorAttachments = &tonemap_attachment_info,
	};

	command_buffer.beginRendering(rendering_info);

	command_buffer.bindPipeline(vk::PipelineBindPoint::eGraphics, _pipeline);

	command_buffer.setViewport(0,
		vk::Viewport(
			0.0f, 0.0f,
			frame_context.swap_chain_extent.width, frame_context.swap_chain_extent.height,
			0.0f, 1.0f
		));
	command_buffer.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), frame_context.swap_chain_extent));

	command_buffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, _pipeline_layout, 0, frame_context.tonemap_descriptor_set, nullptr);
	float exposure = 0.6f;
	command_buffer.pushConstants(_pipeline_layout, vk::ShaderStageFlagBits::eFragment, 0, sizeof(float), &exposure);
	command_buffer.draw(3, 1, 0, 0);

	command_buffer.endRendering();
}
