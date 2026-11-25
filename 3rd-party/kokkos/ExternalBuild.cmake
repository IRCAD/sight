set(prefix "${CMAKE_CURRENT_BINARY_DIR}/kokkos_install")
set(kokkos_shared_library_names_file
    "${SIGHT_COMPUTE_SOURCE_DIR}/3rd-party/kokkos/SetKokkosSharedLibraryNames.cmake"
)
file(MAKE_DIRECTORY "${prefix}/include")

set(kokkos_libraries)
set(kokkos_byproducts)
set(kokkos_shared_libraries containers core)
foreach(kokkos_library containers algorithms simd core)
    set(kokkos_library_name "kokkos${kokkos_library}")
    if(kokkos_library IN_LIST kokkos_shared_libraries)
        string(APPEND kokkos_library_name "_${backend}")
        if(WIN32)
            set(kokkos_import_library_name
                "${CMAKE_IMPORT_LIBRARY_PREFIX}${kokkos_library_name}${CMAKE_IMPORT_LIBRARY_SUFFIX}"
            )
            set(kokkos_library_path "${prefix}/${CMAKE_INSTALL_LIBDIR}/${kokkos_import_library_name}")
            set(kokkos_runtime_library_name
                "${CMAKE_SHARED_LIBRARY_PREFIX}${kokkos_library_name}${CMAKE_SHARED_LIBRARY_SUFFIX}"
            )
            list(APPEND kokkos_byproducts "${prefix}/${CMAKE_INSTALL_BINDIR}/${kokkos_runtime_library_name}")
        else()
            set(kokkos_shared_library_name
                "${CMAKE_SHARED_LIBRARY_PREFIX}${kokkos_library_name}${CMAKE_SHARED_LIBRARY_SUFFIX}"
            )
            set(kokkos_library_path "${prefix}/${CMAKE_INSTALL_LIBDIR}/${kokkos_shared_library_name}")
        endif()
    else()
        set(kokkos_static_library_name
            "${CMAKE_STATIC_LIBRARY_PREFIX}${kokkos_library_name}${CMAKE_STATIC_LIBRARY_SUFFIX}"
        )
        set(kokkos_library_path "${prefix}/${CMAKE_INSTALL_LIBDIR}/${kokkos_static_library_name}")
    endif()

    list(APPEND kokkos_libraries "${kokkos_library_path}")
    list(APPEND kokkos_byproducts "${kokkos_library_path}")
endforeach()

set(kokkos_args
    -DCMAKE_INSTALL_PREFIX=${prefix}
    -DCMAKE_INSTALL_LIBDIR=${CMAKE_INSTALL_LIBDIR}
    -DCMAKE_INSTALL_BINDIR=${CMAKE_INSTALL_BINDIR}
    -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
    -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
    -DCMAKE_CXX_STANDARD=20
    -DCMAKE_CXX_EXTENSIONS=OFF
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DBUILD_SHARED_LIBS=ON
    -DCMAKE_PROJECT_Kokkos_INCLUDE:FILEPATH=${kokkos_shared_library_names_file}
    -DSIGHT_KOKKOS_LIBRARY_SUFFIX:STRING=${backend}
    -DKokkos_ENABLE_TESTS=OFF
    -DKokkos_ENABLE_OPENMP=OFF
    -DKokkos_ENABLE_THREADS=ON
)

function(sight_kokkos_add_external_build)
    cmake_parse_arguments(
        ARG
        ""
        "SOURCE_DIR;BINARY_DIR;SHARED_LIBRARY_NAMES_FILE"
        "CMAKE_ARGS;BUILD_BYPRODUCTS"
        ${ARGN}
    )

    include(ExternalProject)
    ExternalProject_Add(
        sight_compute_kokkos_build
        SOURCE_DIR "${ARG_SOURCE_DIR}"
        BINARY_DIR "${ARG_BINARY_DIR}"
        CMAKE_ARGS ${ARG_CMAKE_ARGS}
        LIST_SEPARATOR |
        BUILD_BYPRODUCTS ${ARG_BUILD_BYPRODUCTS}
        UPDATE_COMMAND ""
        TEST_COMMAND ""
    )
    ExternalProject_Add_StepDependencies(
        sight_compute_kokkos_build configure "${ARG_SHARED_LIBRARY_NAMES_FILE}"
    )
endfunction()
