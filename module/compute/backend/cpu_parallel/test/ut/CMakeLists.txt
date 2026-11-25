sight_add_target(module_compute_cpu_parallel_ut TYPE TEST)

add_dependencies(module_compute_cpu_parallel_ut module_compute module_compute_cpu_parallel)

target_link_libraries(${SIGHT_TARGET} PUBLIC compute_image core PRIVATE sight_compute_kokkos_threads)
target_include_directories(${SIGHT_TARGET} PRIVATE "${CMAKE_SOURCE_DIR}")
sight_compute_add_registered_kernel_tests(${SIGHT_TARGET} threads)
