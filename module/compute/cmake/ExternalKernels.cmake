# Keep Sight's plugin target in the parent; only the vendor-compiled kernel crosses this build boundary.
function(sight_compute_add_external_kernels backend compiler)
    if(backend STREQUAL "hip")
        list(LENGTH CMAKE_HIP_ARCHITECTURES architecture_count)
        if(NOT architecture_count EQUAL 1)
            message(FATAL_ERROR "[module/compute] Kokkos requires one HIP architecture; "
                                "set CMAKE_HIP_ARCHITECTURES to a single GPU architecture."
            )
        endif()
    endif()
    string(TOUPPER "${backend}" backend_upper)
    get_property(device_kernel_source GLOBAL PROPERTY "SIGHT_COMPUTE_${backend_upper}_DEVICE_SOURCE")
    get_property(threads_kernel_source GLOBAL PROPERTY "SIGHT_COMPUTE_${backend_upper}_THREADS_SOURCE")
    if(WIN32)
        set(generator Ninja)
    else()
        set(generator "${CMAKE_GENERATOR}")
    endif()
    set(target "sight_compute_${backend}_kernels")
    set(lib_dir "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}")
    set(bin_dir "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}")
    if(WIN32)
        set(location "${bin_dir}/${target}${CMAKE_SHARED_LIBRARY_SUFFIX}")
        set(import_library "${lib_dir}/${target}${CMAKE_IMPORT_LIBRARY_SUFFIX}")
    else()
        set(location "${lib_dir}/${CMAKE_SHARED_LIBRARY_PREFIX}${target}${CMAKE_SHARED_LIBRARY_SUFFIX}")
    endif()
    set(probe_target "sight_compute_${backend}_probe")
    string(REPLACE "${target}" "${probe_target}" probe_location "${location}")
    string(REPLACE "${target}" "${probe_target}" probe_import_library "${import_library}")
    set(child_args
        -DCMAKE_CXX_COMPILER:FILEPATH=${compiler}
        -DCMAKE_INSTALL_LIBDIR:STRING=${CMAKE_INSTALL_LIBDIR}
        -DCMAKE_INSTALL_BINDIR:STRING=${CMAKE_INSTALL_BINDIR}
        -DCMAKE_BUILD_TYPE:STRING=${SIGHT_KERNEL_BUILD_TYPE}
        -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=${CMAKE_EXPORT_COMPILE_COMMANDS}
        -DSIGHT_COMPUTE_BACKEND:STRING=${backend}
        -DSIGHT_COMPUTE_SOURCE_DIR:PATH=${CMAKE_SOURCE_DIR}
        -DSIGHT_COMPUTE_KOKKOS_SOURCE_DIR:PATH=${sight_compute_kokkos_SOURCE_DIR}
        -DSIGHT_COMPUTE_LIBRARY:FILEPATH=$<TARGET_LINKER_FILE:compute>
        -DSIGHT_COMPUTE_IMAGE_LIBRARY:FILEPATH=$<TARGET_LINKER_FILE:compute_image>
        -DSIGHT_COMPUTE_DATA_LIBRARY:FILEPATH=$<TARGET_LINKER_FILE:data>
        -DSIGHT_COMPUTE_CORE_LIBRARY:FILEPATH=$<TARGET_LINKER_FILE:core>
        -DSIGHT_COMPUTE_CORE_INCLUDE_DIR:PATH=${CMAKE_BINARY_DIR}/lib/__/core/include
        -DSIGHT_COMPUTE_LIBRARY_INCLUDE_DIR:PATH=${CMAKE_BINARY_DIR}/lib/compute/__/include
        -DSIGHT_COMPUTE_IMAGE_INCLUDE_DIR:PATH=${CMAKE_BINARY_DIR}/lib/compute/image/include
        -DSIGHT_COMPUTE_DATA_INCLUDE_DIR:PATH=${CMAKE_BINARY_DIR}/lib/__/data/include
        -DSIGHT_COMPUTE_MODULE_INCLUDE_DIR:PATH=${CMAKE_CURRENT_BINARY_DIR}/backend/${backend}/include
        -DSIGHT_COMPUTE_OUTPUT_LIB_DIR:PATH=${lib_dir}
        -DSIGHT_COMPUTE_OUTPUT_BIN_DIR:PATH=${bin_dir}
        -DSIGHT_COMPUTE_DEVICE_KERNEL_SOURCE:FILEPATH=${device_kernel_source}
        -DSIGHT_COMPUTE_THREADS_KERNEL_SOURCE:FILEPATH=${threads_kernel_source}
    )
    if(CMAKE_MSVC_RUNTIME_LIBRARY)
        list(APPEND child_args -DCMAKE_MSVC_RUNTIME_LIBRARY:STRING=${CMAKE_MSVC_RUNTIME_LIBRARY})
    endif()
    if(CMAKE_TOOLCHAIN_FILE)
        list(APPEND child_args -DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE})
    endif()
    set(child_prefix_path "${CMAKE_PREFIX_PATH}")
    if(backend STREQUAL "hip")
        list(APPEND child_args -DCMAKE_HIP_COMPILER:FILEPATH=${SIGHT_COMPUTE_HIP_COMPILER}
             -DCMAKE_HIP_ARCHITECTURES:STRING=${CMAKE_HIP_ARCHITECTURES}
        )
        get_filename_component(hip_compiler_dir "${SIGHT_COMPUTE_HIP_COMPILER}" DIRECTORY)
        if(hip_compiler_dir MATCHES "/llvm/bin$")
            get_filename_component(rocm_root "${hip_compiler_dir}/../.." ABSOLUTE)
        else()
            get_filename_component(rocm_root "${hip_compiler_dir}/.." ABSOLUTE)
        endif()
        list(PREPEND child_prefix_path "${rocm_root}")
        if(CMAKE_HIP_COMPILER_ROCM_ROOT)
            list(APPEND child_args -DCMAKE_HIP_COMPILER_ROCM_ROOT:PATH=${CMAKE_HIP_COMPILER_ROCM_ROOT})
        else()
            list(APPEND child_args -DCMAKE_HIP_COMPILER_ROCM_ROOT:PATH=${rocm_root})
        endif()
    else()
        list(APPEND child_args -DSIGHT_COMPUTE_SYCL_KOKKOS_ARCH:STRING=${SIGHT_COMPUTE_SYCL_KOKKOS_ARCH})
    endif()
    if(child_prefix_path)
        list(REMOVE_DUPLICATES child_prefix_path)
        list(JOIN child_prefix_path "|" child_prefix_path)
        list(APPEND child_args "-DCMAKE_PREFIX_PATH:STRING=${child_prefix_path}")
    endif()
    ExternalProject_Add(
        ${target}_build
        SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake"
        BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/${backend}_build"
        CMAKE_GENERATOR "${generator}"
        CMAKE_ARGS ${child_args}
        LIST_SEPARATOR |
        DEPENDS compute_image compute core
        BUILD_BYPRODUCTS "${location}" ${import_library} "${probe_location}" ${probe_import_library}
        BUILD_ALWAYS TRUE
        INSTALL_COMMAND ""
        UPDATE_COMMAND ""
        TEST_COMMAND ""
    )
    # Track child CMake files so edits rerun its configure step.
    ExternalProject_Add_Step(
        ${target}_build cmake_sources
        COMMAND "${CMAKE_COMMAND}" -E true
        DEPENDEES patch
        DEPENDERS configure
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CMakeLists.txt"
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Hip.cmake"
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Sycl.cmake"
                "${CMAKE_SOURCE_DIR}/3rd-party/kokkos/FetchKokkos.cmake"
                "${CMAKE_SOURCE_DIR}/3rd-party/kokkos/ApplyKokkosHipPatch.cmake"
                "${CMAKE_SOURCE_DIR}/3rd-party/kokkos/KokkosHipDevicePropExport.patch"
                "${CMAKE_SOURCE_DIR}/3rd-party/kokkos/SetKokkosSharedLibraryNames.cmake"
    )
    add_library(${target} SHARED IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${location}")
    if(WIN32)
        set_target_properties(${target} PROPERTIES IMPORTED_IMPLIB "${import_library}")
    endif()
    add_dependencies(${target} ${target}_build)

    add_library(${probe_target} SHARED IMPORTED GLOBAL)
    set_target_properties(${probe_target} PROPERTIES IMPORTED_LOCATION "${probe_location}")
    if(WIN32)
        set_target_properties(${probe_target} PROPERTIES IMPORTED_IMPLIB "${probe_import_library}")
    endif()
    add_dependencies(${probe_target} ${target}_build)
    install(FILES "${probe_location}" DESTINATION "${SIGHT_MODULE_LIB_PREFIX}")

    set(kokkos_prefix "${CMAKE_CURRENT_BINARY_DIR}/${backend}_build/kokkos_install")
    set(SIGHT_COMPUTE_KOKKOS_${backend_upper}_PREFIX "${kokkos_prefix}" PARENT_SCOPE)
    sight_compute_install_kokkos("${kokkos_prefix}" "${backend}")
endfunction()
