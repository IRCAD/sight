sight_add_target(module_compute TYPE MODULE)

# add_dependencies() is what makes Sight build these modules AND list them (recursively) in the generated
# profile.xml of any app that depends on module_compute. It does not force them to start.
add_dependencies(module_compute module_compute_cpu)
target_link_libraries(module_compute PUBLIC compute core data service)

# Optional backends: available to the runtime selector, but not started by this module.
foreach(backend cpu_parallel cuda sycl hip)
    if(TARGET module_compute_${backend})
        add_dependencies(module_compute module_compute_${backend})
    endif()
endforeach()

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif()
