# Configure a private host-only Kokkos build for the CPU Threads provider.
function(sight_compute_add_threads_kokkos)
    set(prefix "${CMAKE_CURRENT_BINARY_DIR}/kokkos_threads")
    file(MAKE_DIRECTORY "${prefix}/include")
    set(kokkos_library_paths)
    set(kokkos_byproducts)
    set(kokkos_shared_libraries containers core)
    foreach(kokkos_library containers algorithms simd core)
        set(kokkos_library_name "kokkos${kokkos_library}")
        if(kokkos_library IN_LIST kokkos_shared_libraries)
            string(APPEND kokkos_library_name "_threads")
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

        list(APPEND kokkos_library_paths "${kokkos_library_path}")
        list(APPEND kokkos_byproducts "${kokkos_library_path}")
    endforeach()
    set(kokkos_args
        -DCMAKE_INSTALL_PREFIX=${prefix}
        -DCMAKE_INSTALL_LIBDIR=${CMAKE_INSTALL_LIBDIR}
        -DCMAKE_INSTALL_BINDIR=${CMAKE_INSTALL_BINDIR}
        -DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}
        -DCMAKE_CXX_STANDARD=20
        -DCMAKE_CXX_EXTENSIONS=OFF
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON
        -DBUILD_SHARED_LIBS=ON
        -DCMAKE_PROJECT_Kokkos_INCLUDE:FILEPATH=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/SetKokkosSharedLibraryNames.cmake
        -DSIGHT_KOKKOS_LIBRARY_SUFFIX:STRING=threads
        -DKokkos_ENABLE_TESTS=OFF
        -DKokkos_ENABLE_CUDA=OFF
        -DKokkos_ENABLE_HIP=OFF
        -DKokkos_ENABLE_SYCL=OFF
        -DKokkos_ENABLE_OPENMP=OFF
        -DKokkos_ENABLE_THREADS=ON
        -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
    )
    ExternalProject_Add(
        sight_compute_kokkos_threads_build
        SOURCE_DIR "${sight_compute_kokkos_SOURCE_DIR}"
        BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/kokkos_threads_private_build"
        CMAKE_ARGS ${kokkos_args}
        BUILD_BYPRODUCTS ${kokkos_byproducts}
        BUILD_ALWAYS TRUE
        UPDATE_COMMAND ""
        TEST_COMMAND ""
    )
    ExternalProject_Add_StepDependencies(
        sight_compute_kokkos_threads_build configure
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/SetKokkosSharedLibraryNames.cmake"
    )
    add_library(sight_compute_kokkos_threads INTERFACE)
    add_dependencies(sight_compute_kokkos_threads sight_compute_kokkos_threads_build)
    target_include_directories(sight_compute_kokkos_threads SYSTEM INTERFACE "${prefix}/include")
    target_link_libraries(sight_compute_kokkos_threads INTERFACE ${kokkos_library_paths} Threads::Threads)

    set(SIGHT_COMPUTE_KOKKOS_THREADS_PREFIX "${prefix}" PARENT_SCOPE)
    sight_compute_install_kokkos("${prefix}" threads)
endfunction()
