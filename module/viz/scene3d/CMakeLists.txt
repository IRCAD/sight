sight_add_target(module_viz_scene3d TYPE MODULE)

target_link_libraries(module_viz_scene3d PUBLIC viz_scene3d geometry_data)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif()
