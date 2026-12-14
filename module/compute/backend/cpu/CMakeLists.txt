sight_compute_generate_builtin_backend_plugin(cpu OPERATION_EXTENSION_POINT)
sight_add_target(module_compute_cpu TYPE MODULE)
set(cpu_kernel_source "${CMAKE_CURRENT_BINARY_DIR}/generated/cpu_kernel_registration.cpp")
sight_compute_generate_cpu_source(OUTPUT "${cpu_kernel_source}" NAMESPACE sight::module::compute::cpu)
target_sources(module_compute_cpu PRIVATE "${cpu_kernel_source}")

target_link_libraries(module_compute_cpu PUBLIC compute_image)

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif(SIGHT_BUILD_TESTS)
