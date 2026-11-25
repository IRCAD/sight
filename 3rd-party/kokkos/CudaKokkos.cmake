# Match the architecture options supported by the pinned Kokkos version.
function(sight_compute_cuda_architecture_options output)
    # Clear cached selections so Kokkos can autodetect again when no architecture is specified.
    set(${output} "-UKokkos_ARCH_*" PARENT_SCOPE)
    if(NOT SIGHT_COMPUTE_CUDA_ARCHITECTURES OR SIGHT_COMPUTE_CUDA_ARCHITECTURES STREQUAL "native")
        return()
    endif()

    # Use the lowest requested capability as Kokkos's forward-compatible PTX baseline.
    string(REGEX REPLACE "-(real|virtual)" "" cuda_architectures "${SIGHT_COMPUTE_CUDA_ARCHITECTURES}")
    list(SORT cuda_architectures COMPARE NATURAL)
    list(GET cuda_architectures 0 cuda_architecture)
    foreach(kokkos_architecture IN ITEMS
            MAXWELL50 MAXWELL52 MAXWELL53 PASCAL60 PASCAL61 VOLTA70 VOLTA72 TURING75 AMPERE80 AMPERE86 AMPERE87
            ADA89 HOPPER90 BLACKWELL100 BLACKWELL103 BLACKWELL120 BLACKWELL121
    )
        if(kokkos_architecture MATCHES "^[A-Z]+${cuda_architecture}$")
            set(${output} "-UKokkos_ARCH_*;-DKokkos_ARCH_${kokkos_architecture}:BOOL=ON" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "[module/compute] CUDA architecture '${cuda_architecture}' is not supported by "
                        "the pinned Kokkos version."
    )
endfunction()

# Configure a private CUDA-enabled Kokkos build and expose it to the CUDA backend.
function(sight_compute_add_cuda_kokkos)
    sight_compute_cuda_architecture_options(architecture_options)
    set(prefix "${CMAKE_CURRENT_BINARY_DIR}/kokkos_threads_cuda_host")
    if(CMAKE_CUDA_HOST_COMPILER)
        set(kokkos_cxx_compiler "${CMAKE_CUDA_HOST_COMPILER}")
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(kokkos_cxx_compiler "${CMAKE_CXX_COMPILER}")
    elseif(WIN32)
        set(kokkos_cxx_compiler "${CMAKE_CXX_COMPILER}")
    else()
        find_program(kokkos_cxx_compiler NAMES g++ REQUIRED)
    endif()
    file(MAKE_DIRECTORY "${prefix}/include")
    set(kokkos_library_paths)
    set(kokkos_byproducts)
    set(kokkos_shared_libraries containers core)
    foreach(kokkos_library containers algorithms simd core)
        set(kokkos_library_name "kokkos${kokkos_library}")
        if(kokkos_library IN_LIST kokkos_shared_libraries)
            string(APPEND kokkos_library_name "_cuda")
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

    # Kokkos keeps algorithms and SIMD static; its runtime-bearing core and containers are shared.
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
        -DSIGHT_KOKKOS_LIBRARY_SUFFIX:STRING=cuda
        -DKokkos_ENABLE_TESTS=OFF
        -DCMAKE_CXX_COMPILER=${kokkos_cxx_compiler}
        -DCMAKE_CUDA_HOST_COMPILER=${kokkos_cxx_compiler}
        -DCMAKE_CUDA_RUNTIME_LIBRARY=Shared
        -DKokkos_ENABLE_COMPILE_AS_CMAKE_LANGUAGE=ON
        -DKokkos_ENABLE_CUDA=ON
        -DKokkos_ENABLE_HIP=OFF
        -DKokkos_ENABLE_OPENMP=OFF
        -DKokkos_ENABLE_THREADS=ON
        -DCMAKE_CUDA_COMPILER=${CMAKE_CUDA_COMPILER}
        ${architecture_options}
    )
    ExternalProject_Add(
        sight_compute_kokkos_threads_cuda_build
        SOURCE_DIR "${sight_compute_kokkos_SOURCE_DIR}"
        BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/kokkos_threads_cuda_host_private_build"
        CMAKE_ARGS ${kokkos_args}
        BUILD_BYPRODUCTS ${kokkos_byproducts}
        BUILD_ALWAYS TRUE
        UPDATE_COMMAND ""
        TEST_COMMAND ""
    )
    ExternalProject_Add_StepDependencies(
        sight_compute_kokkos_threads_cuda_build configure
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/SetKokkosSharedLibraryNames.cmake"
    )
    add_library(sight_compute_kokkos_cuda INTERFACE)
    add_dependencies(sight_compute_kokkos_cuda sight_compute_kokkos_threads_cuda_build)
    target_include_directories(sight_compute_kokkos_cuda SYSTEM INTERFACE "${prefix}/include")
    target_link_libraries(
        sight_compute_kokkos_cuda INTERFACE ${kokkos_library_paths} CUDA::cuda_driver Threads::Threads
    )

    set(SIGHT_COMPUTE_KOKKOS_CUDA_PREFIX "${prefix}" PARENT_SCOPE)
    sight_compute_install_kokkos("${prefix}" cuda)
endfunction()
