# CPU support is always built; GPU backends are optional.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/KokkosKernels.cmake")
install(
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/cmake/KokkosKernels.cmake"
          "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Compilers.cmake"
          "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SyclArchitecture.cmake"
          "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ConsumerKernels.cmake"
          "${CMAKE_CURRENT_SOURCE_DIR}/cmake/HipBoostCompatibility.cmake"
          "${CMAKE_CURRENT_SOURCE_DIR}/cmake/boost_interlocked_hip_compat.hpp"
    DESTINATION "${FWCONFIG_PACKAGE_LOCATION}/compute"
    COMPONENT dev
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/cmake/consumer" DESTINATION "${FWCONFIG_PACKAGE_LOCATION}/compute"
        COMPONENT dev
)

sight_compute_get_registered_operations(compute_operations)
foreach(operation IN LISTS compute_operations)
    string(REPLACE "|" ";" fields "${operation}")
    list(GET fields 0 operation_name)
    sight_compute_register_kokkos_kernel(NAME "${operation_name}")
endforeach()

add_subdirectory(backend/cpu)

if(DEFINED ENV{ROCM_PATH})
    list(PREPEND CMAKE_PREFIX_PATH "$ENV{ROCM_PATH}")
endif()
if(DEFINED ENV{HIP_PATH})
    list(PREPEND CMAKE_PREFIX_PATH "$ENV{HIP_PATH}")
endif()

option(SIGHT_COMPUTE_ENABLE_CUDA "Build CUDA compute when its SDK is available" ON)
option(SIGHT_COMPUTE_ENABLE_HIP "Build HIP compute when its SDK is available" ON)
option(SIGHT_COMPUTE_ENABLE_SYCL "Build SYCL compute when the Intel oneAPI DPC++ compiler is available" ON)
option(SIGHT_COMPUTE_ENABLE_THREADS "Build the host-only Threads compute provider" ON)
set(SIGHT_KERNEL_BUILD_TYPE "Release" CACHE STRING "Build type for the external HIP and SYCL kernels")
set_property(CACHE SIGHT_KERNEL_BUILD_TYPE PROPERTY STRINGS "Debug;Release;RelWithDebInfo")
if(NOT SIGHT_KERNEL_BUILD_TYPE MATCHES "^(Debug|Release|RelWithDebInfo)$")
    message(FATAL_ERROR "Invalid value for SIGHT_KERNEL_BUILD_TYPE: '${SIGHT_KERNEL_BUILD_TYPE}' "
                        "(required Debug, Release, RelWithDebInfo)"
    )
endif()
set(SIGHT_COMPUTE_SYCL_KOKKOS_ARCH ""
    CACHE STRING "Kokkos Intel GPU architecture for SYCL (e.g. INTEL_DG2); empty uses INTEL_GEN JIT"
)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/FindCompilers.cmake")
include("${CMAKE_SOURCE_DIR}/3rd-party/kokkos/KokkosInstall.cmake")

# Fetch one pinned Kokkos source tree; each GPU backend builds its own configuration.
if(SIGHT_COMPUTE_ENABLE_THREADS
   OR SIGHT_COMPUTE_ENABLE_CUDA
   OR SIGHT_COMPUTE_ENABLE_HIP
   OR SIGHT_COMPUTE_ENABLE_SYCL
)
    include("${CMAKE_SOURCE_DIR}/3rd-party/kokkos/FetchKokkos.cmake")

    find_package(Threads REQUIRED)

    if(SIGHT_COMPUTE_ENABLE_THREADS)
        include("${CMAKE_SOURCE_DIR}/3rd-party/kokkos/ThreadsKokkos.cmake")
        sight_compute_add_threads_kokkos()
        set(threads_kernel_source "${CMAKE_CURRENT_BINARY_DIR}/generated/threads_kernel_registration.cpp")
        sight_compute_generate_threads_source("${threads_kernel_source}")
        add_subdirectory(backend/cpu_parallel)
    endif()

    # CUDA uses CMake's CUDA language in the parent build, with a private Kokkos installation.
    if(SIGHT_COMPUTE_ENABLE_CUDA)
        set(SIGHT_COMPUTE_CUDA_ARCHITECTURES "${CMAKE_CUDA_ARCHITECTURES}")
        if(NOT SIGHT_COMPUTE_CUDA_ARCHITECTURES AND DEFINED ENV{CUDAARCHS})
            set(SIGHT_COMPUTE_CUDA_ARCHITECTURES "$ENV{CUDAARCHS}")
        endif()
        if(NOT CMAKE_CUDA_ARCHITECTURES)
            if(SIGHT_COMPUTE_CUDA_ARCHITECTURES)
                set(CMAKE_CUDA_ARCHITECTURES "${SIGHT_COMPUTE_CUDA_ARCHITECTURES}")
            else()
                set(CMAKE_CUDA_ARCHITECTURES native)
            endif()
        endif()
        enable_language(CUDA)
        include("${CMAKE_SOURCE_DIR}/3rd-party/kokkos/CudaKokkos.cmake")
        sight_compute_add_cuda_kokkos()
        sight_compute_generate_kokkos_backend_sources(OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated" BACKEND cuda)
        add_subdirectory(backend/cuda)
    endif()
endif()

# HIP and SYCL kernels use separate vendor-compiler builds; their plugins stay in the parent build.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ExternalKernels.cmake")

if(SIGHT_COMPUTE_ENABLE_HIP)
    sight_compute_generate_kokkos_backend_sources(OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated" BACKEND hip)
    sight_compute_add_external_kernels(hip "${SIGHT_COMPUTE_HIP_CXX_COMPILER}")
    add_subdirectory(backend/hip)
endif()
if(SIGHT_COMPUTE_ENABLE_SYCL)
    sight_compute_generate_kokkos_backend_sources(OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated" BACKEND sycl)
    sight_compute_add_external_kernels(sycl "${SIGHT_COMPUTE_SYCL_CXX_COMPILER}")
    add_subdirectory(backend/sycl)
endif()

if(SIGHT_COMPUTE_ENABLE_THREADS
   OR SIGHT_COMPUTE_ENABLE_CUDA
   OR SIGHT_COMPUTE_ENABLE_HIP
   OR SIGHT_COMPUTE_ENABLE_SYCL
)
    sight_compute_install_kokkos_backends_config()
endif()

add_subdirectory(__)

# Keep clangd's database synchronized with the current parent and external backend builds.
if(CMAKE_EXPORT_COMPILE_COMMANDS)
    set(clangd_dependencies)
    set(clangd_databases)
    foreach(backend hip sycl)
        string(TOUPPER "${backend}" backend_upper)
        if(SIGHT_COMPUTE_ENABLE_${backend_upper})
            list(APPEND clangd_dependencies sight_compute_${backend}_kernels_build)
            list(APPEND clangd_databases "${CMAKE_CURRENT_BINARY_DIR}/${backend}_build/compile_commands.json")
        endif()
    endforeach()
    if(SIGHT_COMPUTE_ENABLE_CUDA)
        list(APPEND clangd_dependencies sight_compute_kokkos_threads_cuda_build)
    endif()
    if(SIGHT_COMPUTE_ENABLE_THREADS)
        list(APPEND clangd_dependencies sight_compute_kokkos_threads_build)
    endif()
    list(JOIN clangd_databases "|" clangd_databases)
    set(clangd_header_files)
    if(SIGHT_COMPUTE_ENABLE_THREADS
       OR SIGHT_COMPUTE_ENABLE_CUDA
       OR SIGHT_COMPUTE_ENABLE_HIP
       OR SIGHT_COMPUTE_ENABLE_SYCL
    )
        list(APPEND clangd_header_files "${CMAKE_SOURCE_DIR}/lib/compute/__/host_device_buffer.hxx")
        foreach(operation IN LISTS compute_operations)
            string(REPLACE "|" ";" fields "${operation}")
            list(GET fields 6 kernel_header)
            list(APPEND clangd_header_files "${CMAKE_SOURCE_DIR}/lib/${kernel_header}")
        endforeach()
    endif()
    list(JOIN clangd_header_files "|" clangd_header_files)
    set(clangd_host_header_files)
    # Backend API headers are host C++; use their plugin.cpp commands instead of device-kernel commands.
    foreach(backend cuda hip sycl)
        string(TOUPPER "${backend}" backend_upper)
        if(SIGHT_COMPUTE_ENABLE_${backend_upper})
            list(APPEND clangd_host_header_files "${CMAKE_SOURCE_DIR}/module/compute/backend/${backend}/init.hpp")
        endif()
    endforeach()
    list(JOIN clangd_host_header_files "|" clangd_host_header_files)
    # Wait for enabled backend prerequisites so the database points to installed Kokkos headers.
    add_custom_target(
        sight_compute_clangd
        COMMAND
            "${CMAKE_COMMAND}" "-DPARENT_DATABASE=${CMAKE_BINARY_DIR}/compile_commands.json"
            "-DCHILD_DATABASES=${clangd_databases}" "-DHEADER_FILES=${clangd_header_files}"
            "-DHOST_HEADER_FILES=${clangd_host_header_files}"
            "-DOUTPUT_DATABASE=${CMAKE_SOURCE_DIR}/.cache/clangd/compute/compile_commands.json" -P
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ClangdDatabase.cmake"
        DEPENDS ${clangd_dependencies}
        COMMENT "Generating the compute clangd compilation database"
        VERBATIM
    )
endif()
