sight_compute_generate_builtin_backend_plugin(hip)
sight_add_target(module_compute_hip TYPE MODULE)
add_dependencies(module_compute_hip module_compute_cpu)

target_link_libraries(module_compute_hip PUBLIC compute_image PRIVATE sight_compute_hip_kernels)
sight_compute_stage_kokkos_runtime(module_compute_hip "${SIGHT_COMPUTE_KOKKOS_HIP_PREFIX}" hip)

get_target_property(hip_kernels_library sight_compute_hip_kernels IMPORTED_LOCATION)
install(FILES "${hip_kernels_library}" DESTINATION "${SIGHT_MODULE_LIB_PREFIX}")
sight_install_runtime_files(
    module_compute_hip SOURCE_DIR "$<TARGET_FILE_DIR:sight_compute_hip_probe>" FILES
    "${CMAKE_SHARED_LIBRARY_PREFIX}sight_compute_hip_probe${CMAKE_SHARED_LIBRARY_SUFFIX}"
)

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif()
