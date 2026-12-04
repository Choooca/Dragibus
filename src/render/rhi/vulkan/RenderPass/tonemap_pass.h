#pragma once

#include "render_pass.h"

namespace Vulkan {

	class Context;
	class Renderer;

	class ToneMapPass : public RenderPass {
	public:

		ToneMapPass(const Context &context, vk::DescriptorSetLayout tonemap_descriptor_set_layout);

		void Record(vk::raii::CommandBuffer& command_buffer, const FrameContext& frame_context) override;
	};
}

