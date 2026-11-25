sight_add_target(module_compute_selector TYPE MODULE)

add_dependencies(module_compute_selector module_compute module_ui)

# The selector module registers its entrypoint and service; apps start the selector only when configured.
target_link_libraries(module_compute_selector PUBLIC compute core service ui)

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif()
