if(NOT DEFINED SIGHT_KOKKOS_LIBRARY_SUFFIX OR SIGHT_KOKKOS_LIBRARY_SUFFIX STREQUAL "")
    message(FATAL_ERROR "SIGHT_KOKKOS_LIBRARY_SUFFIX must identify the Kokkos backend")
endif()

foreach(kokkos_runtime_library kokkoscore kokkoscontainers)
    set(kokkos_output_name "${kokkos_runtime_library}_${SIGHT_KOKKOS_LIBRARY_SUFFIX}")
    # Kokkos creates these targets in subdirectories after this project include hook runs.
    string(CONCAT kokkos_rename_command "cmake_language(DEFER CALL set_target_properties ${kokkos_runtime_library}"
                  " PROPERTIES OUTPUT_NAME ${kokkos_output_name})"
    )
    cmake_language(EVAL CODE "${kokkos_rename_command}")
endforeach()
