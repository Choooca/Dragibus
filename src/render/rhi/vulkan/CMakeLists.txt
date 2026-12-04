add_subdirectory(RenderPass)

target_sources(Dragibus
	PRIVATE
		renderer.cpp
		swap_chain_resources.cpp
		frame_resources.cpp
		command_utils.cpp
		resource_utils.cpp
		model.cpp
		context.cpp
		pipeline_utils.cpp
		descriptor_utils.cpp
)

