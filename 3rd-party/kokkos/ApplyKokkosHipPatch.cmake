if(NOT DEFINED KOKKOS_SOURCE_DIR OR NOT DEFINED KOKKOS_PATCH_FILE)
    message(FATAL_ERROR "[3rd-party/kokkos] KOKKOS_SOURCE_DIR and KOKKOS_PATCH_FILE are required.")
endif()

set(hip_instance_header "${KOKKOS_SOURCE_DIR}/core/src/HIP/Kokkos_HIP_Instance.hpp")
if(NOT EXISTS "${hip_instance_header}")
    message(FATAL_ERROR "[3rd-party/kokkos] HIP instance header not found: ${hip_instance_header}")
endif()

file(READ "${hip_instance_header}" hip_instance_contents)
string(FIND "${hip_instance_contents}" "KOKKOS_IMPL_EXPORT static hipDeviceProp_t m_deviceProp;" patch_position)
if(NOT patch_position EQUAL -1)
    return()
endif()

string(FIND "${hip_instance_contents}" "  static hipDeviceProp_t m_deviceProp;" declaration_position)
if(declaration_position EQUAL -1)
    message(FATAL_ERROR "[3rd-party/kokkos] Could not find HIPInternal::m_deviceProp declaration to patch.")
endif()

find_package(Git REQUIRED)
execute_process(
    COMMAND "${GIT_EXECUTABLE}" apply --whitespace=nowarn "${KOKKOS_PATCH_FILE}"
    WORKING_DIRECTORY "${KOKKOS_SOURCE_DIR}"
    RESULT_VARIABLE patch_result
    OUTPUT_VARIABLE patch_output
    ERROR_VARIABLE patch_error
)
if(NOT patch_result EQUAL 0)
    message(FATAL_ERROR "[3rd-party/kokkos] Failed to apply HIP export patch: ${patch_error}${patch_output}")
endif()
