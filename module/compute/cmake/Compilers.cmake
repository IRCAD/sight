include_guard(GLOBAL)

# Find the C++ and HIP compilers used to build HIP compute kernels.
function(sight_compute_find_hip_compilers)
    if(WIN32)
        set(cxx_names clang-cl)
        set(hip_names clang-cl)
    else()
        set(cxx_names hipcc)
        set(hip_names clang++)
    endif()
    find_program(
        SIGHT_COMPUTE_HIP_CXX_COMPILER
        NAMES ${cxx_names}
        HINTS "$ENV{ROCM_PATH}/bin" "$ENV{ROCM_PATH}/llvm/bin" "$ENV{HIP_PATH}/bin"
        PATHS /opt/rocm/bin /opt/rocm/llvm/bin
        DOC "C++ compiler for the HIP compute backend"
    )
    find_program(
        SIGHT_COMPUTE_HIP_COMPILER
        NAMES ${hip_names}
        HINTS "$ENV{ROCM_PATH}/llvm/bin" "$ENV{HIP_PATH}/llvm/bin" "$ENV{ROCM_PATH}/bin"
        PATHS /opt/rocm/llvm/bin /opt/rocm/bin
        DOC "HIP compiler for the compute child project"
    )
    set(SIGHT_COMPUTE_HIP_CXX_COMPILER "${SIGHT_COMPUTE_HIP_CXX_COMPILER}" PARENT_SCOPE)
    set(SIGHT_COMPUTE_HIP_COMPILER "${SIGHT_COMPUTE_HIP_COMPILER}" PARENT_SCOPE)
endfunction()

# Find the oneAPI DPC++ compiler used to build SYCL compute kernels.
function(sight_compute_find_sycl_compiler)
    if(WIN32)
        set(cxx_names icx-cl)
    else()
        set(cxx_names icpx)
    endif()
    find_program(
        SIGHT_COMPUTE_SYCL_CXX_COMPILER
        NAMES ${cxx_names}
        HINTS ENV CMPLR_ROOT ENV ONEAPI_ROOT
        PATH_SUFFIXES bin compiler/latest/bin
        PATHS /opt/intel/oneapi "$ENV{ProgramFiles\(x86\)}/Intel/oneAPI"
        DOC "Intel oneAPI DPC++ compiler for the SYCL compute backend"
    )
    set(SIGHT_COMPUTE_SYCL_CXX_COMPILER "${SIGHT_COMPUTE_SYCL_CXX_COMPILER}" PARENT_SCOPE)
endfunction()
