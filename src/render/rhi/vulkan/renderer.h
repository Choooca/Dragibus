#pragma once

#include <memory>
#include <vector>
#include <span>

#include <GLFW/glfw3.h>
#include <vulkan/vulkan_raii.hpp>

#include <utils/custom_type.h>
#include <render/primitives.h>
#include <render/rhi/vulkan/resource_utils.h>
#include <render/rhi/vulkan/descriptor_utils.h>

class Camera;

namespace Vulkan {

	class Renderer;
	class Context;
	class FrameResources;
	class SwapChainResources;
	class Model;
	class ToneMapPass;
	class GeometryPass;

	class Renderer {

	public:

		Renderer(const Vulkan::Context& context);
		~Renderer();

		void Init();
		void Loop(Camera* camera);
		void UpdateScene(const std::vector<Render::Model>& models);

		vk::DescriptorSetLayout GetInFlightDescriptorSetLayout() const;
		vk::DescriptorSetLayout GetMatDescriptorSetLayout() const;

		bool _frame_buffer_resized = false;

	private:

		uint32_t _current_frame = 0;

		const Context &_context;

		vk::raii::DescriptorSetLayout _scn_descriptor_set_layout = nullptr;
		vk::raii::DescriptorSetLayout _inflight_descriptor_set_layout = nullptr;
		vk::raii::DescriptorSetLayout _mat_descriptor_set_layout = nullptr;
		vk::raii::DescriptorSetLayout _tonemap_descriptor_set_layout = nullptr;
		std::unique_ptr<SwapChainResources> _swap_chain_ressources;
		std::unique_ptr<FrameResources> _frame_resources;

		std::vector<Vulkan::Model> _models;

		std::unique_ptr<GeometryPass> _geometry_pass;
		std::unique_ptr<ToneMapPass> _tonemap_pass;

		vk::raii::Sampler _post_process_sampler = nullptr;

		void RecreateSwapChainResources();
		static void FramebufferResizedCallback(GLFWwindow* window, int width, int height);

		void UpdateUniformBuffer(uint32_t current_frame, Camera *renderer);
		void RecordCommandBuffer(uint32_t current_frame, uint32_t image_index);

		vk::raii::DescriptorSetLayout CreateDescriptorSetLayout(std::span<const vk::DescriptorSetLayoutBinding> bindings);
	};
}