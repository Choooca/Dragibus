#include "geometry_pass.h"

#include <render/rhi/vulkan/descriptor_layouts.h>
#include <render/rhi/vulkan/pipeline_utils.h>
#include <render/rhi/vulkan/swap_chain_resources.h>
#include <render/rhi/vulkan/model.h>

Vulkan::GeometryPass::GeometryPass(const Vulkan::Context& context, vk::DescriptorSetLayout scn_descriptor_set_layout, vk::DescriptorSetLayout inflight_descriptor_set_layout, vk::DescriptorSetLayout mat_descriptor_set_layout) : RenderPass(context)
{
	DirectionalLight dir_light = {
		.direction = glm::normalize(glm::vec3({ -.2, -.9, -.5 })),
		.color = glm::vec4(5.0, 5.0, 5.0, 1.0)
	};

	_dir_light_buffer = CreateDeviceLocalBuffer(context, dir_light, vk::BufferUsageFlagBits::eUniformBuffer);

	vk::DescriptorBufferInfo dir_light_info = {
		.buffer = _dir_light_buffer.GetBuffer(),
		.offset = 0,
		.range = sizeof(DirectionalLight)
	};

	PointLight point_light = {
		.position = { 1.0, 3.0, 3.0 },
		.color = { 20.0, 10.0, 0.0 },
		.intensity = 3
	};

	PointLight point_light_2 = {
	.position = { 1.0, 3.0, -3.0 },
	.color = { 10.0, 20.0, 0.0 },
	.intensity = 3
	};

	std::vector<PointLight> point_lights = { point_light, point_light_2 };

	_point_light_buffer = CreateDeviceLocalBuffer(_context, point_lights, vk::BufferUsageFlagBits::eStorageBuffer);

	vk::DescriptorBufferInfo point_light_info = {
		.buffer = _point_light_buffer.GetBuffer(),
		.offset = 0,
		.range = sizeof(PointLight) * point_lights.size()
	};

	_light_descriptor_sets = CreateDescriptorSetGroup(_context,
		{
			.descriptor_set_layout = scn_descriptor_set_layout,
			.bindings = SCN_BINDINGS,
			.resources = { { {
					std::vector{ dir_light_info },
					std::vector{ point_light_info }
			} } }
		}
	);

	vk::PushConstantRange node_push_constant_range = {
		.stageFlags = vk::ShaderStageFlagBits::eVertex,
		.offset = 0,
		.size = sizeof(Render::NodeTransformation)
	};
	std::array<vk::PushConstantRange, 1> push_constant_ranges = {
		node_push_constant_range
	};

	std::array<vk::DescriptorSetLayout, 3> descriptor_set_layout{
		scn_descriptor_set_layout,
		inflight_descriptor_set_layout,
		mat_descriptor_set_layout
	};

	vk::PipelineLayoutCreateInfo graphics_pipeline_layout_info{
		.setLayoutCount = static_cast<uint32_t>(descriptor_set_layout.size()),
		.pSetLayouts = descriptor_set_layout.data(),
		.pushConstantRangeCount = push_constant_ranges.size(),
		.pPushConstantRanges = push_constant_ranges.data()
	};

	_pipeline_layout = vk::raii::PipelineLayout(_context.GetDevice(), graphics_pipeline_layout_info);
	std::vector<vk::VertexInputAttributeDescription> vertex_input_attribute = Vertex::GetAttributeDescription();
	std::vector<vk::VertexInputBindingDescription> vertex_input_binding = { Vertex::GetBindingDescription() };

	GraphicsPipelineDesc graphics_pipeline_desc = {
		.pipeline_layout = _pipeline_layout,
		.attachment_format = HDR_FORMAT,
		.depth_format = _context.GetDepthFormat(),
		.vertex_input_attributes = vertex_input_attribute,
		.vertex_input_bindings = vertex_input_binding,
		.cull_mode = vk::CullModeFlagBits::eBack,
		.file_name = "simple_shader.spv"
	};

	_pipeline = CreateGraphicsPipeline(_context, graphics_pipeline_desc);
}

void Vulkan::GeometryPass::Record(vk::raii::CommandBuffer& command_buffer, const FrameContext& frame_context)
{
	vk::ClearValue clear_color = vk::ClearColorValue{ 0.0f, 0.0f, 0.0f, 1.0f };
	vk::ClearValue clear_depth = vk::ClearDepthStencilValue{ 1.0, 0 };

	vk::RenderingAttachmentInfo offscreen_attachment_info = {
		.imageView = frame_context.off_screen_view,
		.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
		.loadOp = vk::AttachmentLoadOp::eClear,
		.storeOp = vk::AttachmentStoreOp::eStore,
		.clearValue = clear_color
	};

	vk::RenderingAttachmentInfo offscreen_depth_attachment_info = {
		.imageView = frame_context.depth_view,
		.imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
		.loadOp = vk::AttachmentLoadOp::eClear,
		.storeOp = vk::AttachmentStoreOp::eDontCare,
		.clearValue = clear_depth
	};

	vk::RenderingInfo offscreen_rendering_info = {
		.renderArea = { .offset = { 0, 0 }, .extent = frame_context.swap_chain_extent },
		.layerCount = 1,
		.colorAttachmentCount = 1,
		.pColorAttachments = &offscreen_attachment_info,
		.pDepthAttachment = &offscreen_depth_attachment_info
	};

	command_buffer.beginRendering(offscreen_rendering_info);

	command_buffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *_pipeline);

	command_buffer.setViewport(0,
		vk::Viewport(
			0.0f, static_cast<float>(frame_context.swap_chain_extent.height),
			static_cast<float>(frame_context.swap_chain_extent.width), -static_cast<float>(frame_context.swap_chain_extent.height),
			0.0f, 1.0f
		));
	command_buffer.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), frame_context.swap_chain_extent));

	vk::DescriptorSet light_descriptor_set = _light_descriptor_sets.sets[0];
	command_buffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, _pipeline_layout, 0, light_descriptor_set, nullptr);
	command_buffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, _pipeline_layout, 1, frame_context.inflight_descriptor_set, nullptr);

	for (const Vulkan::Model& model : frame_context.models) {
		RenderModel(command_buffer, model);
	}

	command_buffer.endRendering();
}

void Vulkan::GeometryPass::RenderModel(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model)
{
	RenderScene(command_buffer, model, model.GetDefaultScene());
}

void Vulkan::GeometryPass::RenderScene(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model, const Vulkan::Scene& scene)
{
	for (const auto& node : scene.nodes) {
		RenderNode(command_buffer, model, model.GetNode(node), glm::mat4(1));
	}
}

void Vulkan::GeometryPass::RenderNode(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model, const Vulkan::Node& node, const glm::mat4& parent_model_mat)
{
	glm::mat4 model_matrix = parent_model_mat * node.model_matrix;

	if (node.mesh != -1) {

		Render::NodeTransformation node_transform = {
			.model = model_matrix,
			.normal = glm::transpose(glm::inverse(model_matrix))
		};

		command_buffer.pushConstants(
			_pipeline_layout,
			vk::ShaderStageFlagBits::eVertex,
			0,
			sizeof(Render::NodeTransformation),
			&node_transform
		);

		RenderMesh(command_buffer, model, model.GetMesh(node.mesh));
	}

	for (const auto& child : node.children) {
		RenderNode(command_buffer, model, model.GetNode(child), model_matrix);
	}
}

void Vulkan::GeometryPass::RenderMesh(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model, const Vulkan::Mesh& mesh)
{
	for (const auto& primitive : mesh.primitives) {
		vk::DescriptorSet descriptor_set = primitive.GetMaterialIndex() != -1 ? model.GetMaterialDescriptor(primitive.GetMaterialIndex()) : model.GetDefaultMaterialDescriptor();
		command_buffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, _pipeline_layout, 2, descriptor_set, nullptr);

		vk::DeviceSize offset = { 0 };
		command_buffer.bindVertexBuffers(0, primitive.GetVertexBuffer().GetBuffer(), offset);
		command_buffer.bindIndexBuffer(primitive.GetIndexBuffer().GetBuffer(), 0, vk::IndexType::eUint32);
		command_buffer.drawIndexed(primitive.GetIndexCount(), 1, 0, 0, 0);
	}
}
