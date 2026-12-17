cmake_minimum_required(VERSION 3.22)
project(sight_compute_consumer_kernels LANGUAGES CXX)

if(BACKEND STREQUAL "sycl")
    # oneAPI's device linker records temporary objects that are removed after the link.
    set(CMAKE_LINK_DEPENDS_USE_LINKER FALSE)
endif()

if(NOT BACKEND MATCHES "^(hip|sycl)$")
    message(FATAL_ERROR "Consumer kernel child builds support only HIP and SYCL")
endif()

if(BACKEND STREQUAL "hip")
    enable_language(HIP)
    set_source_files_properties("${SOURCE_FILE}" PROPERTIES LANGUAGE HIP)
endif()

find_package(sight CONFIG REQUIRED COMPONENTS compute)
find_package(KokkosBackends CONFIG REQUIRED COMPONENTS "${BACKEND}")
include("${OPERATIONS_FILE}")

add_library("${KERNEL_TARGET}" SHARED "${SOURCE_FILE}")
target_compile_features("${KERNEL_TARGET}" PRIVATE cxx_std_20)
target_link_libraries("${KERNEL_TARGET}" PRIVATE ${OPERATION_TARGETS} "Kokkos::${BACKEND}::kokkos")
set_target_properties(
    "${KERNEL_TARGET}"
    PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${KERNEL_LIBRARY_DIRECTORY}"
               ARCHIVE_OUTPUT_DIRECTORY "${KERNEL_LIBRARY_DIRECTORY}"
               RUNTIME_OUTPUT_DIRECTORY "${KERNEL_RUNTIME_DIRECTORY}"
               BUILD_WITH_INSTALL_RPATH TRUE
)
if(MSVC)
    target_compile_options("${KERNEL_TARGET}" PRIVATE /EHsc /GR)
endif()

if(BACKEND STREQUAL "hip")
    include("${CMAKE_CURRENT_LIST_DIR}/../HipBoostCompatibility.cmake")
    sight_compute_apply_hip_boost_compatibility("${KERNEL_TARGET}")
else()
    include("${CMAKE_CURRENT_LIST_DIR}/../SyclArchitecture.cmake")
    sight_compute_resolve_sycl_architecture("${SYCL_ARCHITECTURE}" architecture device)
    set(sycl_options -fsycl -fno-sycl-id-queries-fit-in-int -fsycl-dead-args-optimization)
    if(architecture MATCHES "^INTEL_(GEN|PVC)$")
        list(APPEND sycl_options -DDESUL_SYCL_DEVICE_GLOBAL_SUPPORTED)
    endif()
    if(architecture STREQUAL "INTEL_GEN")
        list(APPEND sycl_options -fsycl-targets=spir64)
    else()
        list(APPEND sycl_options -fsycl-targets=spir64_gen -Xsycl-target-backend "-device ${device}")
    endif()
    target_compile_options("${KERNEL_TARGET}" PRIVATE ${sycl_options} -fsycl-unnamed-lambda -fno-sycl-rdc)
    target_link_options("${KERNEL_TARGET}" PRIVATE ${sycl_options})
endif()
