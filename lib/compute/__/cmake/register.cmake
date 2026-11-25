# Registry for compute operations declared by libraries and consumed by backend modules.
include_guard(GLOBAL)

# Register an operation using Sight's namespace, provider, and header conventions.
function(sight_compute_register_operation OPERATION)
    set(options FLOAT64)
    set(one_value_args SYCL_ADAPTER_ARGUMENTS TARGET)
    cmake_parse_arguments(OP "${options}" "${one_value_args}" "" ${ARGN})
    if(OP_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "sight_compute_register_operation received unexpected arguments: ${OP_UNPARSED_ARGUMENTS}")
    endif()
    if(NOT OPERATION MATCHES "^([A-Za-z_][A-Za-z0-9_]*::compute)::[A-Za-z_][A-Za-z0-9_]*(::[A-Za-z_][A-Za-z0-9_]*)+$")
        message(FATAL_ERROR "sight_compute_register_operation requires <project>::compute::<folder>::<operation>")
    endif()
    set(operation_namespace "${CMAKE_MATCH_1}")

    string(REGEX REPLACE ".*::" "" operation_name "${OPERATION}")
    set(operation_path "${OPERATION}")
    string(REGEX REPLACE "^[A-Za-z_][A-Za-z0-9_]*::compute::" "" operation_path "${operation_path}")
    string(REPLACE "::" "/" operation_path "${operation_path}")
    string(REGEX REPLACE "/[^/]+$" "" operation_folder "${operation_path}")
    set(provider_classname "${OPERATION}_provider")
    get_property(operations GLOBAL PROPERTY SIGHT_COMPUTE_OPERATIONS)
    foreach(operation IN LISTS operations)
        string(REPLACE "|" ";" fields "${operation}")
        list(GET fields 0 registered_name)
        if(registered_name STREQUAL operation_name)
            message(FATAL_ERROR "Compute operation '${operation_name}' is already registered")
        endif()
    endforeach()

    set(supports_float64 false)
    if(OP_FLOAT64)
        set(supports_float64 true)
    endif()
    string(
        CONCAT entry
               "${operation_name}|${provider_classname}|"
               "${operation_namespace}::detail::parallel::${operation_name}_kernel|"
               "${OP_SYCL_ADAPTER_ARGUMENTS}|${operation_namespace}::detail::serial::${operation_name}_kernel|"
               "${supports_float64}|compute/${operation_folder}/parallel/${operation_name}.hxx|"
               "compute/${operation_folder}/serial/${operation_name}.hxx|"
               "compute/${operation_folder}/test/kernels/${operation_name}.hpp"
    )
    set_property(GLOBAL APPEND PROPERTY SIGHT_COMPUTE_OPERATIONS "${entry}")
    if(OP_TARGET)
        if(NOT TARGET "${OP_TARGET}")
            message(FATAL_ERROR "Unknown compute operation target '${OP_TARGET}'")
        endif()
        set_property(GLOBAL APPEND PROPERTY SIGHT_COMPUTE_OPERATION_TARGETS "${OP_TARGET}")
    endif()
endfunction()

# Retrieve the library targets associated with registered operations.
function(sight_compute_get_operation_targets OUTPUT)
    get_property(targets GLOBAL PROPERTY SIGHT_COMPUTE_OPERATION_TARGETS)
    list(REMOVE_DUPLICATES targets)
    set(${OUTPUT} "${targets}" PARENT_SCOPE)
endfunction()

# Retrieve the list of registered compute operations
function(sight_compute_get_registered_operations OUTPUT)
    get_property(operations GLOBAL PROPERTY SIGHT_COMPUTE_OPERATIONS)
    set(${OUTPUT} "${operations}" PARENT_SCOPE)
endfunction()

# Retrieve the metadata for a specific compute operation by name
function(sight_compute_get_operation_metadata NAME OUTPUT)
    get_property(operations GLOBAL PROPERTY SIGHT_COMPUTE_OPERATIONS)
    foreach(operation IN LISTS operations)
        string(REPLACE "|" ";" fields "${operation}")
        list(GET fields 0 name)
        if(name STREQUAL NAME)
            set(${OUTPUT} "${operation}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    message(FATAL_ERROR "Compute operation '${NAME}' is not registered")
endfunction()
