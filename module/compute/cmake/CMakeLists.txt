# Standalone HIP/SYCL kernel project, configured by the parent with its vendor compiler and Sight paths.
cmake_minimum_required(VERSION 3.22)
project(sight_compute_backend LANGUAGES CXX)

include(GNUInstallDirs)
find_package(Boost CONFIG REQUIRED)
find_package(Threads REQUIRED)

if(NOT SIGHT_COMPUTE_BACKEND MATCHES "^(hip|sycl)$")
    message(FATAL_ERROR "SIGHT_COMPUTE_BACKEND must be hip or sycl")
endif()

set(backend "${SIGHT_COMPUTE_BACKEND}")
if(backend STREQUAL "hip" AND WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

include("${SIGHT_COMPUTE_SOURCE_DIR}/3rd-party/kokkos/ExternalBuild.cmake")

# Keep a private Kokkos build per backend to isolate device runtime and compiler settings.
if(backend STREQUAL "hip")
    include("${CMAKE_CURRENT_LIST_DIR}/Hip.cmake")
else()
    include("${CMAKE_CURRENT_LIST_DIR}/Sycl.cmake")
endif()

# Export implicit SDK header paths for clangd without adding them to real compiler flags.
list(JOIN backend_clangd_include_directories "\n" clangd_include_directories)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/clangd_include_directories.txt"
     CONTENT "${clangd_include_directories}"
)

# Hardware enumeration must not pull in Kokkos or the compute kernels.
add_library(sight_compute_${backend}_probe SHARED "${SIGHT_COMPUTE_SOURCE_DIR}/module/compute/probe/${backend}.cpp")
target_link_libraries(sight_compute_${backend}_probe PRIVATE Boost::headers ${backend_libraries})
if(backend STREQUAL "sycl")
    target_compile_options(sight_compute_${backend}_probe PRIVATE -fsycl)
    target_link_options(sight_compute_${backend}_probe PRIVATE -fsycl)
    if(UNIX)
        set_target_properties(sight_compute_${backend}_probe PROPERTIES BUILD_RPATH "${sycl_compiler_dir}/../lib")
    endif()
endif()
set_target_properties(
    sight_compute_${backend}_probe
    PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${SIGHT_COMPUTE_OUTPUT_LIB_DIR}" RUNTIME_OUTPUT_DIRECTORY
                                                                          "${SIGHT_COMPUTE_OUTPUT_BIN_DIR}"
               ARCHIVE_OUTPUT_DIRECTORY "${SIGHT_COMPUTE_OUTPUT_LIB_DIR}"
)

sight_kokkos_add_external_build(
    SOURCE_DIR
    "${SIGHT_COMPUTE_KOKKOS_SOURCE_DIR}"
    BINARY_DIR
    "${CMAKE_CURRENT_BINARY_DIR}/kokkos_build"
    CMAKE_ARGS
    ${kokkos_args}
    BUILD_BYPRODUCTS
    ${kokkos_byproducts}
    SHARED_LIBRARY_NAMES_FILE
    "${kokkos_shared_library_names_file}"
)

if(backend STREQUAL "hip")
    set(kernel_source "${SIGHT_COMPUTE_SOURCE_DIR}/module/compute/backend/hip/init.hip")
    set_source_files_properties(
        "${kernel_source}" "${SIGHT_COMPUTE_DEVICE_KERNEL_SOURCE}" "${SIGHT_COMPUTE_THREADS_KERNEL_SOURCE}"
        PROPERTIES LANGUAGE HIP
    )
else()
    set(kernel_source "${SIGHT_COMPUTE_SOURCE_DIR}/module/compute/backend/sycl/init.cpp")
endif()

add_library(sight_compute_${backend}_kernels SHARED "${kernel_source}" "${SIGHT_COMPUTE_DEVICE_KERNEL_SOURCE}")
target_sources(sight_compute_${backend}_kernels PRIVATE "${SIGHT_COMPUTE_THREADS_KERNEL_SOURCE}")
add_dependencies(sight_compute_${backend}_kernels sight_compute_kokkos_build)
target_compile_features(sight_compute_${backend}_kernels PRIVATE cxx_std_20)
string(TOUPPER "${backend}" backend_upper)
target_compile_definitions(sight_compute_${backend}_kernels PRIVATE SIGHT_MODULE_COMPUTE_${backend_upper}_EXPORTS)
target_include_directories(
    sight_compute_${backend}_kernels
    PRIVATE "${SIGHT_COMPUTE_SOURCE_DIR}"
            "${SIGHT_COMPUTE_SOURCE_DIR}/lib"
            "${SIGHT_COMPUTE_SOURCE_DIR}/lib/__"
            "${SIGHT_COMPUTE_CORE_INCLUDE_DIR}"
            "${SIGHT_COMPUTE_LIBRARY_INCLUDE_DIR}"
            "${SIGHT_COMPUTE_IMAGE_INCLUDE_DIR}"
            "${SIGHT_COMPUTE_DATA_INCLUDE_DIR}"
            "${SIGHT_COMPUTE_MODULE_INCLUDE_DIR}"
            "${prefix}/include"
)
target_link_libraries(
    sight_compute_${backend}_kernels
    PRIVATE "${SIGHT_COMPUTE_IMAGE_LIBRARY}"
            "${SIGHT_COMPUTE_LIBRARY}"
            "${SIGHT_COMPUTE_DATA_LIBRARY}"
            "${SIGHT_COMPUTE_CORE_LIBRARY}"
            ${kokkos_libraries}
            Boost::headers
            Threads::Threads
)

target_link_libraries(sight_compute_${backend}_kernels PRIVATE ${backend_libraries})
target_compile_options(sight_compute_${backend}_kernels PRIVATE ${backend_compile_options})
target_link_options(sight_compute_${backend}_kernels PRIVATE ${backend_link_options})
if(backend STREQUAL "hip")
    include("${CMAKE_CURRENT_LIST_DIR}/HipBoostCompatibility.cmake")
    sight_compute_apply_hip_boost_compatibility(sight_compute_${backend}_kernels)
    if(WIN32)
        target_compile_options(sight_compute_${backend}_kernels PRIVATE "$<$<COMPILE_LANGUAGE:HIP>:/EHsc>")
    endif()
    set_target_properties(sight_compute_${backend}_kernels PROPERTIES HIP_ARCHITECTURES "${CMAKE_HIP_ARCHITECTURES}")
elseif(UNIX)
    get_filename_component(sycl_compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set_target_properties(sight_compute_${backend}_kernels PROPERTIES BUILD_RPATH "${sycl_compiler_dir}/../lib")
endif()

if(UNIX)
    # Keep this backend's private Kokkos symbols out of the shared library's export table.
    target_link_options(sight_compute_${backend}_kernels PRIVATE "LINKER:--exclude-libs,ALL")
endif()

set_target_properties(
    sight_compute_${backend}_kernels
    PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${SIGHT_COMPUTE_OUTPUT_LIB_DIR}" RUNTIME_OUTPUT_DIRECTORY
                                                                          "${SIGHT_COMPUTE_OUTPUT_BIN_DIR}"
               ARCHIVE_OUTPUT_DIRECTORY "${SIGHT_COMPUTE_OUTPUT_LIB_DIR}"
)
