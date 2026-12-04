#include "renderer.h"

#include <ranges>
#include <set>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <spdlog/spdlog.h>

#include <utils/files.h>
#include <utils/build_macro.h>
#include <utils/debug_macro.h>
#include <behavior/camera.h>
#include <render/primitives.h>
#include <render/rhi/vulkan/resource_utils.h>
#include <render/rhi/shader_constants.h>
#include <render/rhi/vulkan/command_utils.h>
#include <render/rhi/vulkan/context.h>
#include <render/rhi/vulkan/frame_resources.h>
#include <render/rhi/vulkan/swap_chain_resources.h>
#include <render/rhi/vulkan/model.h>
#include <render/rhi/vulkan/pipeline_utils.h>
#include <render/rhi/vulkan/descriptor_utils.h>
#include <render/rhi/vulkan/descriptor_layouts.h>
#include <render/rhi/vulkan/RenderPass/render_pass.h>
#include <render/rhi/vulkan/RenderPass/geometry_pass.h>
#include <render/rhi/vulkan/RenderPass/tonemap_pass.h>

 Vulkan::Renderer::Renderer(const Vulkan::Context& context)
	: _context(context)
{
	// ----------------- Descriptor Set -----------------
	
	_scn_descriptor_set_layout = CreateDescriptorSetLayout(SCN_BINDINGS);
	_inflight_descriptor_set_layout = CreateDescriptorSetLayout(INFLIGHT_BINDINGS);
	_mat_descriptor_set_layout = CreateDescriptorSetLayout(MAT_BINDINGS);
	_tonemap_descriptor_set_layout = CreateDescriptorSetLayout(TONEMAPPING_BINDINGS);

	_post_process_sampler = CreateSampler(_context, vk::SamplerAddressMode::eClampToEdge, vk::False);

	_swap_chain_ressources = std::make_unique<SwapChainResources>(context, _post_process_sampler, _tonemap_descriptor_set_layout);

	_frame_resources = std::make_unique<FrameResources>(context, *this);

	_geometry_pass  = std::make_unique<GeometryPass>(context, _scn_descriptor_set_layout, _inflight_descriptor_set_layout, _mat_descriptor_set_layout);
	_tonemap_pass = std::make_unique<ToneMapPass>(context, _tonemap_descriptor_set_layout);

	glfwSetWindowUserPointer(_context.GetWindow(), this);
	glfwSetFramebufferSizeCallback(_context.GetWindow(), FramebufferResizedCallback);
}

Vulkan::Renderer::~Renderer()
{

}

void Vulkan::Renderer::RecreateSwapChainResources()
{
	int width = 0, height = 0;
	glfwGetFramebufferSize(_context.GetWindow(), &width, &height);
	while (width == 0 || height == 0) {
		glfwGetFramebufferSize(_context.GetWindow(), &width, &height);
		glfwWaitEvents();
	}

	_context.GetDevice().waitIdle();

	_swap_chain_ressources = std::make_unique<SwapChainResources>(_context, _post_process_sampler, _tonemap_descriptor_set_layout, _swap_chain_ressources->GetSwapchain());
}

void Vulkan::Renderer::FramebufferResizedCallback(GLFWwindow* window, int width, int height)
{
	Vulkan::Renderer* renderer = reinterpret_cast<Vulkan::Renderer*>(glfwGetWindowUserPointer(window));
	renderer->_frame_buffer_resized = true;
}

void Vulkan::Renderer::UpdateUniformBuffer(uint32_t current_frame, Camera* camera)
{
	Render::GlobalTransformation global_transform{};
	global_transform.view = glm::lookAt(camera->GetPosition(), camera->GetPosition() + camera->GetForward(), glm::vec3(0, 1, 0));
	global_transform.perspective = glm::perspective(glm::radians(45.0f), _swap_chain_ressources->GetSwapChainExtent().width / (float)_swap_chain_ressources->GetSwapChainExtent().height, 0.001f, 1000.0f);
	global_transform.view_pos = camera->GetPosition();

	memcpy(_frame_resources->GetUniformBufferMappedMemory(current_frame), &global_transform, sizeof(Render::GlobalTransformation));
}

void Vulkan::Renderer::RecordCommandBuffer(uint32_t current_frame, uint32_t swap_chain_image_index)
{
	FrameContext frame_context{
		.models = _models,
		.off_screen_view = _swap_chain_ressources->GetOffScreenImageView(),
		.depth_view = _swap_chain_ressources->GetDepthImageView(),
		.screen_view = _swap_chain_ressources->GetSwapChainImageView(swap_chain_image_index),
		.swap_chain_extent = _swap_chain_ressources->GetSwapChainExtent(),
		.inflight_descriptor_set = _frame_resources->GetDescriptorSet(current_frame),
		.tonemap_descriptor_set = _swap_chain_ressources->GetTonemapDescriptorSet()
	};

	vk::raii::CommandBuffer& command_buffer = _frame_resources->GetCommandBuffer(current_frame);
	command_buffer.begin({});

	Vulkan::CommandUtils::TransitionImageLayout(
		command_buffer, _swap_chain_ressources->GetOffScreenImage(),
		vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
		{}, vk::AccessFlagBits2::eColorAttachmentWrite,
		vk::PipelineStageFlagBits2::eColorAttachmentOutput | vk::PipelineStageFlagBits2::eFragmentShader, vk::PipelineStageFlagBits2::eColorAttachmentOutput,
		vk::ImageAspectFlagBits::eColor);

	Vulkan::CommandUtils::TransitionImageLayout(
		command_buffer, _swap_chain_ressources->GetDepthImage(),
		vk::ImageLayout::eUndefined, vk::ImageLayout::eDepthAttachmentOptimal,
		vk::AccessFlagBits2::eDepthStencilAttachmentWrite, vk::AccessFlagBits2::eDepthStencilAttachmentRead | vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
		vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests, vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
		vk::ImageAspectFlagBits::eDepth);

	_geometry_pass->Record(command_buffer, frame_context);

	Vulkan::CommandUtils::TransitionImageLayout(
		command_buffer, _swap_chain_ressources->GetOffScreenImage(),
		vk::ImageLayout::eColorAttachmentOptimal, vk::ImageLayout::eShaderReadOnlyOptimal,
		vk::AccessFlagBits2::eColorAttachmentWrite, vk::AccessFlagBits2::eShaderRead,
		vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::PipelineStageFlagBits2::eFragmentShader
		, vk::ImageAspectFlagBits::eColor);

	CommandUtils::TransitionImageLayout(
		command_buffer, _swap_chain_ressources->GetSwapChainImage(swap_chain_image_index),
		vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
		{}, vk::AccessFlagBits2::eColorAttachmentWrite,
		vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::PipelineStageFlagBits2::eColorAttachmentOutput,
		vk::ImageAspectFlagBits::eColor);

	_tonemap_pass->Record(command_buffer, frame_context);

	CommandUtils::TransitionImageLayout(
		command_buffer, _swap_chain_ressources->GetSwapChainImage(swap_chain_image_index),
		vk::ImageLayout::eColorAttachmentOptimal, vk::ImageLayout::ePresentSrcKHR,
		vk::AccessFlagBits2::eColorAttachmentWrite, {},
		vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::PipelineStageFlagBits2::eNone,
		vk::ImageAspectFlagBits::eColor);

	command_buffer.end();
}

vk::raii::DescriptorSetLayout Vulkan::Renderer::CreateDescriptorSetLayout(std::span<const vk::DescriptorSetLayoutBinding> bindings)
{
	vk::DescriptorSetLayoutCreateInfo mat_descriptor_set_layout_create_info = {
		.bindingCount = static_cast<uint32_t>(bindings.size()),
		.pBindings = bindings.data()
	};
	return vk::raii::DescriptorSetLayout(_context.GetDevice(), mat_descriptor_set_layout_create_info);
}

void Vulkan::Renderer::Loop(Camera* camera)
{
	vk::Fence in_flight_fence = _frame_resources->GetInFlightFence(_current_frame);
	auto fence_result = _context.GetDevice().waitForFences(in_flight_fence, VK_TRUE, UINT64_MAX);
	if (fence_result != vk::Result::eSuccess) {
		THROW_RUNTIME_ERROR("Failed to wait for fence");
	}

	auto [result, swap_chain_image_index] = _swap_chain_ressources->GetSwapchain().acquireNextImage(UINT64_MAX, _frame_resources->GetImageAvailableSemaphore(_current_frame), nullptr);

	if (result == vk::Result::eErrorOutOfDateKHR) {
		RecreateSwapChainResources();
		return;
	}
	else if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
		THROW_RUNTIME_ERROR("Failed to acquire swap chain image");
	}

	_context.GetDevice().resetFences(in_flight_fence);

	UpdateUniformBuffer(_current_frame, camera);

	vk::CommandBuffer command_buffer = _frame_resources->GetCommandBuffer(_current_frame);
	RecordCommandBuffer(_current_frame, swap_chain_image_index);

	vk::Semaphore wait_semaphore[] = { _frame_resources->GetImageAvailableSemaphore(_current_frame) };
	vk::PipelineStageFlags wait_stages = { vk::PipelineStageFlagBits::eColorAttachmentOutput };
	vk::Semaphore signal_semaphore[] = { _swap_chain_ressources->GetRenderFinishSemaphore(swap_chain_image_index) };

	const vk::SubmitInfo submit_info{
		.waitSemaphoreCount = 1,
		.pWaitSemaphores = wait_semaphore,
		.pWaitDstStageMask = &wait_stages,
		.commandBufferCount = 1,
		.pCommandBuffers = &command_buffer,
		.signalSemaphoreCount = 1,
		.pSignalSemaphores = signal_semaphore
	};

	_context.GetGraphicsQueue().submit(submit_info, in_flight_fence);

	vk::SwapchainKHR swap_chains[] = { _swap_chain_ressources->GetSwapchain() };

	vk::PresentInfoKHR present_info{
		.waitSemaphoreCount = 1,
		.pWaitSemaphores = signal_semaphore,
		.swapchainCount = 1,
		.pSwapchains = swap_chains,
		.pImageIndices = &swap_chain_image_index
	};

	result = _context.GetGraphicsQueue().presentKHR(present_info);

	if (result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR || _frame_buffer_resized) {
		_frame_buffer_resized = false;
		RecreateSwapChainResources();
	}
	else if (result != vk::Result::eSuccess){
		THROW_RUNTIME_ERROR("Failed to present swap chain image");
	}

	_current_frame = (_current_frame + 1) % _frame_resources->FRAME_IN_FLIGHT;
}

void Vulkan::Renderer::UpdateScene(const std::vector<Render::Model>& models)
{
	_context.GetDevice().waitIdle();

	_models.clear();

	_models.reserve(models.size());
	for (const auto& model : models) {
		_models.emplace_back(_context, *this, model);
	}
}

vk::DescriptorSetLayout Vulkan::Renderer::GetInFlightDescriptorSetLayout() const { return _inflight_descriptor_set_layout; }
vk::DescriptorSetLayout Vulkan::Renderer::GetMatDescriptorSetLayout() const { return _mat_descriptor_set_layout; }