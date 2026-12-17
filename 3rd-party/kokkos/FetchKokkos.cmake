if(CMAKE_VERSION VERSION_LESS 3.22)
    message(FATAL_ERROR "[3rd-party/kokkos] Pinned Kokkos requires CMake 3.22 or newer.")
endif()

include(FetchContent)
include(ExternalProject)

set(kokkos_patch_command)
if(WIN32 AND SIGHT_COMPUTE_ENABLE_HIP)
    list(
        APPEND
        kokkos_patch_command
        PATCH_COMMAND
        "${CMAKE_COMMAND}"
        "-DKOKKOS_SOURCE_DIR=<SOURCE_DIR>"
        "-DKOKKOS_PATCH_FILE=${CMAKE_CURRENT_LIST_DIR}/KokkosHipDevicePropExport.patch"
        -P
        "${CMAKE_CURRENT_LIST_DIR}/ApplyKokkosHipPatch.cmake"
    )
endif()

FetchContent_Declare(
    sight_compute_kokkos
    GIT_REPOSITORY https://github.com/kokkos/kokkos.git
    GIT_TAG 5.3.0
    SOURCE_SUBDIR sight_compute_source_only
    ${kokkos_patch_command}
)
FetchContent_MakeAvailable(sight_compute_kokkos)
