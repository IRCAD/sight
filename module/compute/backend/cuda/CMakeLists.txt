sight_compute_generate_builtin_backend_plugin(cuda)
sight_add_target(module_compute_cuda TYPE MODULE)
get_property(cuda_device_kernel_source GLOBAL PROPERTY SIGHT_COMPUTE_CUDA_DEVICE_SOURCE)
get_property(cuda_threads_kernel_source GLOBAL PROPERTY SIGHT_COMPUTE_CUDA_THREADS_SOURCE)
set_source_files_properties("${cuda_device_kernel_source}" PROPERTIES LANGUAGE CUDA)
set_source_files_properties("${cuda_threads_kernel_source}" PROPERTIES LANGUAGE CUDA)
target_sources(module_compute_cuda PRIVATE "${cuda_device_kernel_source}" "${cuda_threads_kernel_source}")
add_dependencies(module_compute_cuda module_compute_cpu)

find_package(CUDAToolkit REQUIRED)

add_library(sight_compute_cuda_probe SHARED ../../probe/cuda.cpp)
target_link_libraries(sight_compute_cuda_probe PRIVATE CUDA::cudart Boost::headers)
add_dependencies(module_compute_cuda sight_compute_cuda_probe)
install(TARGETS sight_compute_cuda_probe LIBRARY DESTINATION "${SIGHT_MODULE_LIB_PREFIX}"
        RUNTIME DESTINATION "${SIGHT_MODULE_LIB_PREFIX}"
)
sight_export_runtime_files(
    module_compute_cuda "${CMAKE_SHARED_LIBRARY_PREFIX}sight_compute_cuda_probe${CMAKE_SHARED_LIBRARY_SUFFIX}"
)

target_link_libraries(
    module_compute_cuda PUBLIC compute_image PRIVATE sight_compute_kokkos_cuda CUDA::cudart Threads::Threads
)
sight_compute_stage_kokkos_runtime(module_compute_cuda "${SIGHT_COMPUTE_KOKKOS_CUDA_PREFIX}" cuda)
target_compile_options(module_compute_cuda PRIVATE $<$<COMPILE_LANGUAGE:CUDA>:--extended-lambda>)
set_target_properties(module_compute_cuda PROPERTIES CUDA_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)

if(UNIX)
    target_link_options(module_compute_cuda PRIVATE "LINKER:--exclude-libs,ALL")
endif()

if(MSVC)
    target_compile_options(
        module_compute_cuda
        PRIVATE $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=/wd4267> $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=/wd4244>
                $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=/wd4324> $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=/wd4702>
    )
endif()

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif()
