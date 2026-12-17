# cmake-lint does not recognize the valid file(CONFIGURE) signature.
# cmake-lint: disable=E1126
include_guard(GLOBAL)
include(ExternalProject)

# Reuse build-tree exports so the child sees the same target usage requirements as the host.
function(sight_compute_export_operation_targets OUTPUT)
    sight_compute_get_operation_targets(targets)
    if(NOT targets)
        message(FATAL_ERROR "External kernels require operation libraries registered with TARGET")
    endif()
    set(content "")
    set(export_files)
    foreach(target IN LISTS targets)
        get_target_property(export_file "${target}" SIGHT_BUILD_EXPORT_FILE)
        if(NOT export_file)
            message(FATAL_ERROR "Operation target '${target}' has no Sight build-tree export")
        endif()
    endforeach()
    set(visited)
    while(targets)
        list(POP_FRONT targets target)
        if(NOT TARGET "${target}" OR target IN_LIST visited)
            continue()
        endif()
        list(APPEND visited "${target}")
        get_target_property(export_file "${target}" SIGHT_BUILD_EXPORT_FILE)
        if(export_file)
            list(APPEND export_files "${export_file}")
            get_target_property(dependencies "${target}" LINK_LIBRARIES)
            if(dependencies)
                list(APPEND targets ${dependencies})
            endif()
        endif()
    endwhile()
    list(REVERSE export_files)
    foreach(export_file IN LISTS export_files)
        string(APPEND content "include(\"${export_file}\")\n")
    endforeach()
    file(CONFIGURE OUTPUT "${OUTPUT}" CONTENT "${content}" @ONLY)
endfunction()

# Add a HIP or SYCL kernel library using a vendor-compiler child build.
function(sight_compute_add_consumer_kernels)
    cmake_parse_arguments(
        KERNEL "" "TARGET;BACKEND;COMPILER;HIP_COMPILER;SOURCE;OPERATIONS_FILE;SYCL_ARCHITECTURE"
        "OPERATION_TARGETS;HIP_ARCHITECTURES" ${ARGN}
    )
    foreach(required TARGET BACKEND COMPILER SOURCE OPERATIONS_FILE OPERATION_TARGETS)
        if(NOT KERNEL_${required})
            message(FATAL_ERROR "sight_compute_add_consumer_kernels requires ${required}")
        endif()
    endforeach()
    if(NOT KERNEL_BACKEND MATCHES "^(hip|sycl)$")
        message(FATAL_ERROR "Consumer kernel child builds support only HIP and SYCL")
    endif()
    set(target "${KERNEL_TARGET}")
    set(lib_dir "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}")
    set(bin_dir "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}")
    if(WIN32)
        set(generator Ninja)
        set(location "${bin_dir}/${target}${CMAKE_SHARED_LIBRARY_SUFFIX}")
        set(import_library "${lib_dir}/${target}${CMAKE_IMPORT_LIBRARY_SUFFIX}")
    else()
        set(generator "${CMAKE_GENERATOR}")
        set(location "${lib_dir}/${CMAKE_SHARED_LIBRARY_PREFIX}${target}${CMAKE_SHARED_LIBRARY_SUFFIX}")
    endif()
    set(imported_targets)
    foreach(operation_target IN LISTS KERNEL_OPERATION_TARGETS)
        list(APPEND imported_targets "${PROJECT_NAME}::${operation_target}")
    endforeach()
    list(JOIN imported_targets "|" imported_targets)
    list(JOIN KERNEL_HIP_ARCHITECTURES "|" hip_architectures)
    set(child_prefix_path "${CMAKE_PREFIX_PATH}")
    set(child_args
        "-DBACKEND:STRING=${KERNEL_BACKEND}"
        "-DKERNEL_TARGET:STRING=${target}"
        "-DSOURCE_FILE:FILEPATH=${KERNEL_SOURCE}"
        "-DOPERATIONS_FILE:FILEPATH=${KERNEL_OPERATIONS_FILE}"
        "-DOPERATION_TARGETS:STRING=${imported_targets}"
        "-Dsight_DIR:PATH=${sight_DIR}"
        "-DKokkosBackends_DIR:PATH=${KokkosBackends_DIR}"
        "-DCMAKE_CXX_COMPILER:FILEPATH=${KERNEL_COMPILER}"
        "-DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}"
        "-DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=${CMAKE_EXPORT_COMPILE_COMMANDS}"
        "-DKERNEL_LIBRARY_DIRECTORY:PATH=${lib_dir}"
        "-DKERNEL_RUNTIME_DIRECTORY:PATH=${bin_dir}"
    )
    if(KERNEL_BACKEND STREQUAL "hip")
        if(NOT KERNEL_HIP_COMPILER OR NOT KERNEL_HIP_ARCHITECTURES)
            message(FATAL_ERROR "HIP kernels require HIP_COMPILER and HIP_ARCHITECTURES")
        endif()
        set(rocm_root "${CMAKE_HIP_COMPILER_ROCM_ROOT}")
        if(NOT rocm_root)
            get_filename_component(compiler_dir "${KERNEL_HIP_COMPILER}" DIRECTORY)
            if(compiler_dir MATCHES "/llvm/bin$")
                get_filename_component(rocm_root "${compiler_dir}/../.." ABSOLUTE)
            else()
                get_filename_component(rocm_root "${compiler_dir}/.." ABSOLUTE)
            endif()
        endif()
        list(PREPEND child_prefix_path "${rocm_root}")
        list(APPEND child_args "-DCMAKE_HIP_COMPILER:FILEPATH=${KERNEL_HIP_COMPILER}"
             "-DCMAKE_HIP_ARCHITECTURES:STRING=${hip_architectures}" "-DCMAKE_HIP_COMPILER_ROCM_ROOT:PATH=${rocm_root}"
        )
    else()
        list(APPEND child_args "-DSYCL_ARCHITECTURE:STRING=${KERNEL_SYCL_ARCHITECTURE}")
    endif()
    foreach(variable CMAKE_TOOLCHAIN_FILE CMAKE_MSVC_RUNTIME_LIBRARY)
        if(${variable})
            list(APPEND child_args "-D${variable}:STRING=${${variable}}")
        endif()
    endforeach()
    list(JOIN child_prefix_path "|" child_prefix_path)
    list(APPEND child_args "-DCMAKE_PREFIX_PATH:STRING=${child_prefix_path}")
    ExternalProject_Add(
        "${target}_build"
        SOURCE_DIR "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/consumer"
        BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/${target}-build"
        CMAKE_GENERATOR "${generator}"
        CMAKE_ARGS ${child_args}
        LIST_SEPARATOR |
        DEPENDS ${KERNEL_OPERATION_TARGETS}
        BUILD_BYPRODUCTS "${location}" ${import_library}
        BUILD_ALWAYS TRUE
        INSTALL_COMMAND ""
        UPDATE_COMMAND ""
        TEST_COMMAND ""
    )
    add_library("${target}" SHARED IMPORTED GLOBAL)
    set_target_properties("${target}" PROPERTIES IMPORTED_LOCATION "${location}")
    if(WIN32)
        set_target_properties("${target}" PROPERTIES IMPORTED_IMPLIB "${import_library}")
    endif()
    add_dependencies("${target}" "${target}_build")
    install(FILES "${location}" DESTINATION "${SIGHT_MODULE_LIB_PREFIX}")
endfunction()
