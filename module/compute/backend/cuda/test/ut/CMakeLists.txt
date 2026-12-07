sight_add_target(module_compute_cuda_ut TYPE TEST)

add_dependencies(module_compute_cuda_ut module_compute_cuda module_compute)

target_link_libraries(${SIGHT_TARGET} PUBLIC compute_image core)
target_include_directories(${SIGHT_TARGET} PRIVATE "${CMAKE_SOURCE_DIR}")
sight_compute_add_registered_kernel_tests(${SIGHT_TARGET} cuda)

if(TARGET compute_resource_manager_ut)
    add_dependencies(compute_resource_manager_ut module_compute_cuda)
endif()
