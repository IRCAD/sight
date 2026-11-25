sight_add_target(module_compute_cpu_ut TYPE TEST)

add_dependencies(module_compute_cpu_ut module_compute_cpu module_compute)

target_link_libraries(${SIGHT_TARGET} PUBLIC compute_image core)
sight_compute_add_registered_kernel_tests(${SIGHT_TARGET} cpu)
