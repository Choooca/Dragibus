#pragma once

#include "render_pass.h"

#include <vulkan/vulkan_raii.hpp>

#include <glm/glm.hpp>
#include <render/rhi/vulkan/descriptor_utils.h>
#include <render/rhi/vulkan/resource_utils.h>

namespace Vulkan {

	struct Node;
	struct Mesh;
	struct Scene;

	struct DirectionalLight {
		alignas(16) glm::vec3 direction;
		alignas(16) glm::vec4 color;
	};

	struct PointLight {
		alignas(16) glm::vec3 position;
		alignas(16) glm::vec3 color;
		alignas(4) float intensity;
	};

	class GeometryPass : public RenderPass {
	public :

		GeometryPass(const Vulkan::Context& context, vk::DescriptorSetLayout scn_descriptor_set_layout, vk::DescriptorSetLayout inflight_descriptor_set_layout, vk::DescriptorSetLayout mat_descriptor_set_layout);

		void Record(vk::raii::CommandBuffer& command_buffer, const FrameContext& frame_context) override;

	private:

		DescriptorSetGroup _light_descriptor_sets;
		DeviceLocalBuffer _dir_light_buffer;
		DeviceLocalBuffer _point_light_buffer;

		void RenderModel(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model);
		void RenderScene(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model, const Vulkan::Scene& scene);
		void RenderNode(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model, const Vulkan::Node& node, const glm::mat4& parent_model_mat);
		void RenderMesh(vk::raii::CommandBuffer& command_buffer, const Vulkan::Model& model, const Vulkan::Mesh& mesh);
	};
}