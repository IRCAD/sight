# INTEL_GEN emits portable SPIR-V for runtime JIT; explicit architectures select ahead-of-time compilation.
include("${CMAKE_CURRENT_LIST_DIR}/SyclArchitecture.cmake")
sight_compute_resolve_sycl_architecture("${SIGHT_COMPUTE_SYCL_KOKKOS_ARCH}" sycl_arch intel_gpu_device)
list(
    APPEND
    kokkos_args
    -DKokkos_ENABLE_SYCL=ON
    -DKokkos_ENABLE_SYCL_RELOCATABLE_DEVICE_CODE=OFF
    -DKokkos_ENABLE_ONEDPL=OFF
    -UKokkos_ARCH_INTEL_*
    -DKokkos_ARCH_${sycl_arch}=ON
)
set(sycl_flags -fno-sycl-id-queries-fit-in-int -fsycl-dead-args-optimization)
set(sycl_compile_options -fsycl-unnamed-lambda -fno-sycl-rdc)
if(sycl_arch MATCHES "^INTEL_(GEN|PVC)$")
    list(APPEND kokkos_args -DKOKKOS_IMPL_HAVE_SYCL_EXT_ONEAPI_DEVICE_GLOBAL=ON)
    list(APPEND sycl_flags -DDESUL_SYCL_DEVICE_GLOBAL_SUPPORTED)
endif()
if(sycl_arch STREQUAL "INTEL_GEN")
    list(APPEND sycl_flags -fsycl-targets=spir64)
else()
    list(APPEND sycl_compile_options -fsycl-targets=spir64_gen -Xsycl-target-backend "-device ${intel_gpu_device}")
endif()
list(JOIN sycl_flags " " kokkos_sycl_flags)
set(kokkos_cxx_flags "${CMAKE_CXX_FLAGS} -fsycl ${kokkos_sycl_flags}")
if(WIN32 AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    string(APPEND kokkos_cxx_flags " /GR /EHsc")
endif()
list(APPEND kokkos_args "-DCMAKE_CXX_FLAGS=${kokkos_cxx_flags}")

set(backend_compile_options -fsycl ${sycl_flags} ${sycl_compile_options})
set(backend_link_options -fsycl ${sycl_flags})
# icpx supplies these paths implicitly; upstream clangd needs them in its editor-only commands.
get_filename_component(sycl_compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
set(backend_clangd_include_directories "${sycl_compiler_dir}/../include" "${sycl_compiler_dir}/../include/sycl")
