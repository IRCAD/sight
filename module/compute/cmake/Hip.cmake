enable_language(HIP)
find_package(hip CONFIG REQUIRED)
get_filename_component(rocm_root "${hip_DIR}/../../.." ABSOLUTE)
# hipcc supplies ROCm's headers implicitly; make the SDK path explicit for clangd.
set(backend_clangd_include_directories "${rocm_root}/include")
set(kokkos_prefix_path "${CMAKE_PREFIX_PATH}")
list(PREPEND kokkos_prefix_path "${rocm_root}")
list(REMOVE_DUPLICATES kokkos_prefix_path)
list(JOIN kokkos_prefix_path "|" kokkos_prefix_path)
list(
    APPEND
    kokkos_args
    -DKokkos_ENABLE_COMPILE_AS_CMAKE_LANGUAGE=ON
    -DKokkos_ENABLE_CUDA=OFF
    -DKokkos_ENABLE_HIP=ON
    -DCMAKE_HIP_COMPILER=${CMAKE_HIP_COMPILER}
    -DCMAKE_HIP_ARCHITECTURES=${CMAKE_HIP_ARCHITECTURES}
    -Dhip_DIR=${hip_DIR}
    "-DCMAKE_PREFIX_PATH:STRING=${kokkos_prefix_path}"
    -UKokkos_ARCH_AMD_GFX*
)
if(CMAKE_HIP_COMPILER_ROCM_ROOT)
    list(APPEND kokkos_args -DCMAKE_HIP_COMPILER_ROCM_ROOT=${CMAKE_HIP_COMPILER_ROCM_ROOT})
endif()
if(WIN32)
    list(APPEND kokkos_args "-DCMAKE_MSVC_RUNTIME_LIBRARY=${CMAKE_MSVC_RUNTIME_LIBRARY}")
endif()
if(POLICY CMP0219)
    list(APPEND kokkos_args -DCMAKE_POLICY_DEFAULT_CMP0219=NEW)
endif()
foreach(hip_arch IN LISTS CMAKE_HIP_ARCHITECTURES)
    string(REGEX REPLACE "^gfx" "AMD_GFX" kokkos_hip_arch "${hip_arch}")
    string(TOUPPER "${kokkos_hip_arch}" kokkos_hip_arch)
    list(APPEND kokkos_args -DKokkos_ARCH_${kokkos_hip_arch}=ON)
endforeach()

set(backend_libraries hip::host)
