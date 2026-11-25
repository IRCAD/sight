sight_compute_generate_builtin_backend_plugin(sycl)
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/init.cpp" PROPERTIES HEADER_FILE_ONLY TRUE)
sight_add_target(module_compute_sycl TYPE MODULE)
add_dependencies(module_compute_sycl module_compute_cpu)

target_link_libraries(module_compute_sycl PUBLIC compute_image PRIVATE sight_compute_sycl_kernels)
sight_compute_stage_kokkos_runtime(module_compute_sycl "${SIGHT_COMPUTE_KOKKOS_SYCL_PREFIX}" sycl)

get_target_property(sycl_kernels_library sight_compute_sycl_kernels IMPORTED_LOCATION)
install(FILES "${sycl_kernels_library}" DESTINATION "${SIGHT_MODULE_LIB_PREFIX}")

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif()
