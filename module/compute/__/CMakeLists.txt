include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/KokkosKernels.cmake")
sight_compute_generate_operation_plugin(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated_rc/plugin.xml" PLUGIN_ID sight::module::compute REQUIREMENT
    sight::module::compute::cpu
)
sight_add_target(module_compute TYPE MODULE)

# add_dependencies() is what makes Sight build these modules AND list them (recursively) in the generated
# profile.xml of any app that depends on module_compute. It does not force them to start.
add_dependencies(module_compute module_compute_cpu)

# Optional backends: available to the runtime selector, but not started by this module.
foreach(backend cpu_parallel cuda sycl hip)
    if(TARGET module_compute_${backend})
        add_dependencies(module_compute module_compute_${backend})
    endif()
endforeach()
