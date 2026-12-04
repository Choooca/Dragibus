#pragma once 

#include <span>

#include <vulkan/vulkan_raii.hpp>

namespace Vulkan {

	class Context;
	class Model;

	struct FrameContext {
		std::span<const Vulkan::Model> models;
		vk::ImageView off_screen_view;
		vk::ImageView depth_view;
		vk::ImageView screen_view;
		vk::Extent2D swap_chain_extent;
		vk::DescriptorSet inflight_descriptor_set;
		vk::DescriptorSet tonemap_descriptor_set;
	};

	class RenderPass {

	public:

		RenderPass(const Vulkan::Context &context);
		virtual ~RenderPass() = default;
		RenderPass(const RenderPass& other) = delete;
		RenderPass(RenderPass&& other) = delete;
		RenderPass& operator=(const RenderPass& other) = delete;
		RenderPass& operator=(RenderPass&& other) = delete;

		virtual void Record(vk::raii::CommandBuffer& command_buffer, const FrameContext &frame_context) = 0;

	protected:

		const Vulkan::Context& _context;

		vk::raii::Pipeline _pipeline = nullptr;
		vk::raii::PipelineLayout _pipeline_layout = nullptr;

	};

}

