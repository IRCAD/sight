if(CMAKE_VERSION VERSION_LESS 3.22)
    message(FATAL_ERROR "[3rd-party/kokkos] Pinned Kokkos requires CMake 3.22 or newer.")
endif()

include(FetchContent)
include(ExternalProject)

FetchContent_Declare(
    sight_compute_kokkos
    GIT_REPOSITORY https://github.com/kokkos/kokkos.git
    GIT_TAG 5.3.0
    SOURCE_SUBDIR sight_compute_source_only
)
FetchContent_MakeAvailable(sight_compute_kokkos)
