# Generate backend implementations and tests from the library-owned operation registry.
# cmake-lint does not recognize the valid file(CONFIGURE) signature.
# cmake-lint: disable=E1126
include_guard(GLOBAL)
if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/register.cmake")
    include("${CMAKE_CURRENT_LIST_DIR}/register.cmake")
    set(SIGHT_COMPUTE_KERNEL_TEST_TEMPLATE "${CMAKE_CURRENT_LIST_DIR}/kernel_test.cpp.in")
else()
    include("${CMAKE_CURRENT_LIST_DIR}/../../../lib/compute/__/cmake/register.cmake")
    set(SIGHT_COMPUTE_KERNEL_TEST_TEMPLATE "${CMAKE_CURRENT_LIST_DIR}/../../../lib/compute/__/cmake/kernel_test.cpp.in")
endif()

# CMake functions for registering and generating Kokkos kernels and their associated plugins
function(sight_compute_register_kokkos_kernel)
    cmake_parse_arguments(KERNEL "" "NAME" "" ${ARGN})
    if(NOT KERNEL_NAME)
        message(FATAL_ERROR "sight_compute_register_kokkos_kernel requires NAME")
    endif()
    sight_compute_get_operation_metadata("${KERNEL_NAME}" entry)
    string(REPLACE "|" ";" fields "${entry}")
    list(GET fields 0 name)
    get_property(kernels GLOBAL PROPERTY SIGHT_COMPUTE_KOKKOS_KERNELS)
    foreach(kernel IN LISTS kernels)
        string(REPLACE "|" ";" existing_fields "${kernel}")
        list(GET existing_fields 0 existing_name)
        if(existing_name STREQUAL name)
            message(FATAL_ERROR "Kokkos kernel '${name}' is already registered")
        endif()
    endforeach()
    set_property(GLOBAL APPEND PROPERTY SIGHT_COMPUTE_KOKKOS_KERNELS "${entry}")
endfunction()

# Add the fixed-name operation tests to each backend test executable. Each executable
# has its own process, which keeps Kokkos runtime initialization isolated.
function(sight_compute_add_registered_kernel_tests TARGET BACKEND)
    cmake_parse_arguments(TEST "RESTART_MODULE" "MODULE_PREFIX;OUTPUT_SOURCES" "" ${ARGN})
    if(NOT TEST_MODULE_PREFIX)
        set(TEST_MODULE_PREFIX sight)
    endif()
    set(test_suite_backend "${BACKEND}")
    if(BACKEND STREQUAL "threads")
        set(test_suite_backend "cpu_parallel")
    endif()
    set(backend_module "${TEST_MODULE_PREFIX}::module::compute::${test_suite_backend}")
    set(SIGHT_COMPUTE_TEST_RUNTIME_MODULE "sight::module::compute::${test_suite_backend}")
    set(SIGHT_COMPUTE_TEST_RESTART_MODULE "${TEST_RESTART_MODULE}")
    set(skip_message "")
    if(BACKEND MATCHES "^(cuda|hip|sycl)$")
        string(TOUPPER "${BACKEND}" backend_upper)
        set(skip_message "SKIP_${backend_upper}_TEST: no usable ${backend_upper} device is available")
    endif()
    set(SIGHT_COMPUTE_TEST_BACKEND "sight::compute::backend_t::${BACKEND}")
    set(SIGHT_COMPUTE_TEST_SUITE "${backend_module}")
    set(SIGHT_COMPUTE_TEST_MODULE "${backend_module}")
    set(SIGHT_COMPUTE_TEST_SKIP_MESSAGE "${skip_message}")

    sight_compute_get_registered_operations(operations)
    set(test_directory "${CMAKE_CURRENT_BINARY_DIR}/generated_kernel_tests/${TARGET}")
    file(MAKE_DIRECTORY "${test_directory}")
    if(BACKEND MATCHES "^(cuda|hip|sycl)$")
        set(skip_properties "${test_directory}/ctest_properties.cmake")
        string(CONCAT skip_content "if(${TARGET}_TESTS)\n" "    set_tests_properties(\${${TARGET}_TESTS}\n"
                      "        PROPERTIES SKIP_REGULAR_EXPRESSION \"SKIP_${backend_upper}_TEST:\")\n" "endif()\n"
        )
        file(CONFIGURE OUTPUT "${skip_properties}" CONTENT "${skip_content}" @ONLY)
        if(NOT TEST_OUTPUT_SOURCES)
            set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${skip_properties}")
        else()
            set(${TEST_OUTPUT_SOURCES}_CTEST_PROPERTIES "${skip_properties}" PARENT_SCOPE)
        endif()
    endif()
    set(test_sources)
    foreach(operation IN LISTS operations)
        string(REPLACE "|" ";" fields "${operation}")
        list(GET fields 0 name)
        list(GET fields 8 SIGHT_COMPUTE_TEST_HEADER)
        if(SIGHT_COMPUTE_TEST_HEADER STREQUAL "-")
            message(FATAL_ERROR "Registered operation '${name}' needs TEST_HEADER to generate backend tests")
        endif()
        set(test_header "${CMAKE_SOURCE_DIR}/lib/${SIGHT_COMPUTE_TEST_HEADER}")
        if(NOT EXISTS "${test_header}")
            message(FATAL_ERROR "Missing test header for registered operation '${name}': ${test_header}")
        endif()
        set(SIGHT_COMPUTE_TEST_NAME "${name}")
        set(test_source "${test_directory}/${name}_test.cpp")
        configure_file("${SIGHT_COMPUTE_KERNEL_TEST_TEMPLATE}" "${test_source}" @ONLY)
        list(APPEND test_sources "${test_source}")
    endforeach()
    if(TEST_OUTPUT_SOURCES)
        set(${TEST_OUTPUT_SOURCES} "${test_sources}" PARENT_SCOPE)
    else()
        target_sources(${TARGET} PRIVATE ${test_sources})
    endif()
endfunction()

# Generate the CPU factories from the same operation inventory as Kokkos factories.
function(sight_compute_generate_cpu_source)
    set(options)
    set(one_value_args OUTPUT NAMESPACE REGISTRATION_FUNCTION)
    cmake_parse_arguments(GENERATE "${options}" "${one_value_args}" "" ${ARGN})
    if(NOT GENERATE_OUTPUT OR NOT GENERATE_NAMESPACE)
        message(FATAL_ERROR "sight_compute_generate_cpu_source requires OUTPUT and NAMESPACE")
    endif()
    get_property(kernels GLOBAL PROPERTY SIGHT_COMPUTE_KOKKOS_KERNELS)
    set(content "#include <memory>\n#include <compute/__/macros.hpp>\n")
    set(registrations "")
    foreach(kernel ${kernels})
        string(REPLACE "|" ";" fields "${kernel}")
        list(GET fields 0 name)
        list(GET fields 4 cpu_kernel)
        list(GET fields 7 cpu_kernel_header)
        string(APPEND content "#include <${cpu_kernel_header}>\n")
        if(GENERATE_REGISTRATION_FUNCTION)
            string(APPEND registrations "        sight::compute::extension::kernel::add_factory(\n"
                   "            \"${GENERATE_NAMESPACE}::${name}_kernel\",\n"
                   "            [] { return std::make_shared<${cpu_kernel}>(); }\n" "        );\n"
            )
        else()
            string(APPEND registrations "SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(\n"
                   "    ${GENERATE_NAMESPACE}::${name}_kernel,\n"
                   "    [] { return std::make_shared<${cpu_kernel}>(); }\n" ");\n"
            )
        endif()
    endforeach()
    if(NOT registrations)
        message(FATAL_ERROR "No CPU kernels were registered for generated CPU source '${GENERATE_OUTPUT}'")
    endif()
    if(GENERATE_REGISTRATION_FUNCTION)
        sight_compute_registration_function(
            "${GENERATE_REGISTRATION_FUNCTION}" "${registrations}" registration_function
        )
        string(APPEND content "\n${registration_function}")
    else()
        string(APPEND content "\n${registrations}")
    endif()
    get_filename_component(output_dir "${GENERATE_OUTPUT}" DIRECTORY)
    file(MAKE_DIRECTORY "${output_dir}")
    file(CONFIGURE OUTPUT "${GENERATE_OUTPUT}" CONTENT "${content}" @ONLY)
endfunction()

# CMake functions for generating operation and backend plugins
function(sight_compute_generate_operation_plugin)
    set(options NO_EXTENSION_POINT)
    set(one_value_args OUTPUT PLUGIN_ID REQUIREMENT)
    cmake_parse_arguments(PLUGIN "${options}" "${one_value_args}" "" ${ARGN})
    foreach(required OUTPUT PLUGIN_ID REQUIREMENT)
        if(NOT PLUGIN_${required})
            message(FATAL_ERROR "sight_compute_generate_operation_plugin requires ${required}")
        endif()
    endforeach()

    set(content "<plugin id=\"${PLUGIN_PLUGIN_ID}\">\n    <requirement id=\"${PLUGIN_REQUIREMENT}\" />\n")
    if(NOT PLUGIN_NO_EXTENSION_POINT)
        string(APPEND content "    <extension-point id=\"sight::compute::extension::operation\" "
               "schema=\"module_compute/kernel.xsd\" />\n"
        )
    endif()
    get_property(kernels GLOBAL PROPERTY SIGHT_COMPUTE_KOKKOS_KERNELS)
    foreach(kernel ${kernels})
        string(REPLACE "|" ";" fields "${kernel}")
        list(GET fields 1 id)
        string(APPEND content "    <extension implements=\"sight::compute::extension::operation\">\n"
               "        <type>${id}</type>\n" "    </extension>\n"
        )
    endforeach()
    string(APPEND content "</plugin>\n")
    get_filename_component(output_dir "${PLUGIN_OUTPUT}" DIRECTORY)
    file(MAKE_DIRECTORY "${output_dir}")
    file(CONFIGURE OUTPUT "${PLUGIN_OUTPUT}" CONTENT "${content}" @ONLY)
    set(SIGHT_PLUGIN_XML "${PLUGIN_OUTPUT}" PARENT_SCOPE)
endfunction()

# Generate operation implementation declarations for the selected backend/runtime variants.
function(sight_compute_generate_backend_plugin)
    set(options OPERATION_EXTENSION_POINT)
    set(one_value_args OUTPUT PLUGIN_ID REQUIREMENT)
    set(multi_value_args IMPLEMENTATIONS)
    cmake_parse_arguments(PLUGIN "${options}" "${one_value_args}" "${multi_value_args}" ${ARGN})
    foreach(required OUTPUT PLUGIN_ID IMPLEMENTATIONS)
        if(NOT PLUGIN_${required})
            message(FATAL_ERROR "sight_compute_generate_backend_plugin requires ${required}")
        endif()
    endforeach()

    set(content "<plugin id=\"${PLUGIN_PLUGIN_ID}\" library=\"true\">\n")
    if(PLUGIN_REQUIREMENT)
        string(APPEND content "    <requirement id=\"${PLUGIN_REQUIREMENT}\" />\n")
    endif()
    if(PLUGIN_OPERATION_EXTENSION_POINT)
        string(APPEND content "    <extension-point id=\"sight::compute::extension::operation\" "
               "schema=\"module_compute/kernel.xsd\" />\n"
        )
    endif()
    get_property(kernels GLOBAL PROPERTY SIGHT_COMPUTE_KOKKOS_KERNELS)
    foreach(implementation IN LISTS PLUGIN_IMPLEMENTATIONS)
        string(REPLACE ":" ";" fields "${implementation}")
        list(LENGTH fields field_count)
        if(field_count LESS 1 OR field_count GREATER 2)
            message(FATAL_ERROR "Each implementation must be specified as backend or backend:runtime")
        endif()
        list(GET fields 0 backend)
        set(runtime "")
        if(field_count EQUAL 2)
            list(GET fields 1 runtime)
        endif()
        foreach(kernel IN LISTS kernels)
            string(REPLACE "|" ";" kernel_fields "${kernel}")
            list(GET kernel_fields 0 name)
            list(GET kernel_fields 1 type)
            set(implementation_name "${name}_kernel")
            if(backend STREQUAL "threads" AND NOT "${runtime}" STREQUAL "host")
                set(implementation_name "threads_${name}")
            endif()
            string(APPEND content "    <extension implements=\"sight::compute::extension::operation\">\n"
                   "        <class>${PLUGIN_PLUGIN_ID}::${implementation_name}</class>\n"
                   "        <type>${type}</type>\n" "        <backend>${backend}</backend>\n"
            )
            if(runtime)
                string(APPEND content "        <runtime>${runtime}</runtime>\n")
            endif()
            string(APPEND content "    </extension>\n")
        endforeach()
    endforeach()
    string(APPEND content "</plugin>\n")
    get_filename_component(output_dir "${PLUGIN_OUTPUT}" DIRECTORY)
    file(MAKE_DIRECTORY "${output_dir}")
    file(CONFIGURE OUTPUT "${PLUGIN_OUTPUT}" CONTENT "${content}" @ONLY)
    set(SIGHT_PLUGIN_XML "${PLUGIN_OUTPUT}" PARENT_SCOPE)
endfunction()

# Generate the standard backend manifest for a compute backend module.
function(sight_compute_generate_builtin_backend_plugin BACKEND)
    if(NOT BACKEND MATCHES "^(cpu|cpu_parallel|cuda|hip|sycl)$")
        message(FATAL_ERROR "Unsupported compute backend '${BACKEND}'")
    endif()
    set(options OPERATION_EXTENSION_POINT)
    set(one_value_args PLUGIN_NAMESPACE REQUIREMENT OUTPUT)
    set(multi_value_args IMPLEMENTATIONS)
    cmake_parse_arguments(PLUGIN "${options}" "${one_value_args}" "${multi_value_args}" ${ARGN})
    if(PLUGIN_UNPARSED_ARGUMENTS OR PLUGIN_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR "Invalid arguments to sight_compute_generate_builtin_backend_plugin")
    endif()

    if(NOT PLUGIN_PLUGIN_NAMESPACE)
        set(PLUGIN_PLUGIN_NAMESPACE "sight::module::compute")
    endif()
    if(NOT PLUGIN_OUTPUT)
        set(PLUGIN_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated_rc/plugin.xml")
    endif()

    set(plugin_args OUTPUT "${PLUGIN_OUTPUT}" PLUGIN_ID "${PLUGIN_PLUGIN_NAMESPACE}::${BACKEND}")
    if(PLUGIN_OPERATION_EXTENSION_POINT)
        list(APPEND plugin_args OPERATION_EXTENSION_POINT)
    endif()
    if(PLUGIN_REQUIREMENT)
        list(APPEND plugin_args REQUIREMENT "${PLUGIN_REQUIREMENT}")
    endif()
    if(PLUGIN_IMPLEMENTATIONS)
        list(APPEND plugin_args IMPLEMENTATIONS ${PLUGIN_IMPLEMENTATIONS})
    elseif(BACKEND STREQUAL "cpu")
        list(APPEND plugin_args IMPLEMENTATIONS cpu)
    elseif(BACKEND STREQUAL "cpu_parallel")
        if(NOT PLUGIN_REQUIREMENT)
            list(APPEND plugin_args REQUIREMENT sight::module::compute)
        endif()
        list(APPEND plugin_args IMPLEMENTATIONS threads:host)
    elseif(BACKEND MATCHES "^(cuda|hip|sycl)$")
        if(NOT PLUGIN_REQUIREMENT)
            list(APPEND plugin_args REQUIREMENT sight::module::compute)
        endif()
        list(APPEND plugin_args IMPLEMENTATIONS "${BACKEND}:${BACKEND}" "threads:${BACKEND}")
    else()
        message(FATAL_ERROR "Unsupported built-in compute backend '${BACKEND}'")
    endif()

    sight_compute_generate_backend_plugin(${plugin_args})
    set(SIGHT_PLUGIN_XML "${PLUGIN_OUTPUT}" PARENT_SCOPE)
    set(SIGHT_PLUGIN_XML "${SIGHT_PLUGIN_XML}" PARENT_SCOPE)
endfunction()

# CMake function for generating Kokkos backend sources for registered kernels
function(
    sight_compute_generate_kokkos_source
    OUTPUT
    EXEC_SPACE
    RUNTIME
    NAMESPACE
    SUFFIX
    USE_SYCL_ARGUMENTS
)
    cmake_parse_arguments(GENERATE "" "REGISTRATION_FUNCTION" "" ${ARGN})
    get_property(kernels GLOBAL PROPERTY SIGHT_COMPUTE_KOKKOS_KERNELS)
    set(content "#include <Kokkos_Core.hpp>\n#include <memory>\n#include <compute/__/macros.hpp>\n")
    set(declarations "")
    set(registrations "")
    foreach(kernel ${kernels})
        string(REPLACE "|" ";" fields "${kernel}")
        list(GET fields 0 name)
        list(GET fields 2 adapter)
        list(GET fields 3 sycl_arguments)
        list(GET fields 5 supports_float64)
        list(GET fields 6 kernel_header)
        string(APPEND content "#include <${kernel_header}>\n")
        set(adapter_arguments "${EXEC_SPACE}")
        if(USE_SYCL_ARGUMENTS AND NOT sycl_arguments STREQUAL "")
            string(APPEND adapter_arguments ", ${sycl_arguments}")
        elseif(NOT USE_SYCL_ARGUMENTS AND supports_float64)
            string(APPEND adapter_arguments ", true")
        endif()
        set(implementation "${name}_kernel")
        if(SUFFIX STREQUAL "threads")
            set(implementation "threads_${name}")
        endif()
        string(APPEND declarations "using ${implementation} = ${adapter}<${adapter_arguments}>;\n")
        if(GENERATE_REGISTRATION_FUNCTION)
            string(APPEND registrations "        sight::compute::extension::kernel::add_factory(\n"
                   "            \"${NAMESPACE}::${implementation}\",\n"
                   "            [] { return std::make_shared<${NAMESPACE}::${implementation}>(); }\n" "        );\n"
            )
        else()
            string(APPEND registrations "SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(\n"
                   "    ${NAMESPACE}::${implementation},\n"
                   "    [] { return std::make_shared<${implementation}>(); }\n" ");\n"
            )
        endif()
    endforeach()
    if(GENERATE_REGISTRATION_FUNCTION)
        sight_compute_registration_function(
            "${GENERATE_REGISTRATION_FUNCTION}" "${registrations}" registration_function
        )
        string(APPEND content "namespace ${NAMESPACE}\n{\n${declarations}}\n${registration_function}")
    else()
        string(APPEND content "namespace ${NAMESPACE}\n{\n${declarations}${registrations}}\n")
    endif()
    get_filename_component(output_dir "${OUTPUT}" DIRECTORY)
    if(output_dir)
        file(MAKE_DIRECTORY "${output_dir}")
    endif()
    file(CONFIGURE OUTPUT "${OUTPUT}" CONTENT "${content}" @ONLY)
endfunction()

# Generate an exported function that registers compute kernel factories.
function(sight_compute_registration_function NAME BODY OUTPUT)
    string(
        CONCAT content
               "#if defined(__HIP_DEVICE_COMPILE__)\n#define SIGHT_KERNEL_EXPORT\n"
               "#elif defined(_WIN32)\n#define SIGHT_KERNEL_EXPORT __declspec(dllexport)\n"
               "#else\n#define SIGHT_KERNEL_EXPORT __attribute__((visibility(\"default\")))\n#endif\n"
               "extern \"C\" SIGHT_KERNEL_EXPORT void ${NAME}();\n\n"
               "extern \"C\" void ${NAME}()\n{\n"
               "    [[maybe_unused]] static const bool registered = []\n    {\n${BODY}"
               "        return true;\n    }();\n}\n"
    )
    set(${OUTPUT} "${content}" PARENT_SCOPE)
endfunction()

# CMake function for generating Kokkos backend sources for registered kernels
function(sight_compute_generate_kokkos_backend_sources)
    set(options)
    set(one_value_args OUTPUT_DIR BACKEND)
    cmake_parse_arguments(GENERATE "${options}" "${one_value_args}" "" ${ARGN})
    file(MAKE_DIRECTORY "${GENERATE_OUTPUT_DIR}")
    set(namespace "sight::module::compute::${GENERATE_BACKEND}")
    string(TOUPPER "${GENERATE_BACKEND}" backend_upper)

    if(GENERATE_BACKEND STREQUAL "cuda")
        set(device_space Kokkos::Cuda)
        set(device_suffix cu)
        set(threads_runtime cuda)
    elseif(GENERATE_BACKEND STREQUAL "hip")
        set(device_space Kokkos::HIP)
        set(device_suffix hip)
        set(threads_runtime hip)
    elseif(GENERATE_BACKEND STREQUAL "sycl")
        set(device_space Kokkos::SYCL)
        set(device_suffix cpp)
        set(threads_runtime sycl)
    else()
        message(FATAL_ERROR "Unsupported Kokkos GPU backend '${GENERATE_BACKEND}'")
    endif()

    set(device_source "${GENERATE_OUTPUT_DIR}/${GENERATE_BACKEND}_device_kernel_registration.${device_suffix}")
    set(use_sycl_arguments FALSE)
    if(GENERATE_BACKEND STREQUAL "sycl")
        set(use_sycl_arguments TRUE)
    endif()
    sight_compute_generate_kokkos_source(
        "${device_source}" "${device_space}" "${GENERATE_BACKEND}" "${namespace}" device "${use_sycl_arguments}"
    )
    set_property(GLOBAL PROPERTY "SIGHT_COMPUTE_${backend_upper}_DEVICE_SOURCE" "${device_source}")

    set(threads_extension cpp)
    if(GENERATE_BACKEND STREQUAL "cuda")
        set(threads_extension cu)
    endif()
    set(threads_source "${GENERATE_OUTPUT_DIR}/${GENERATE_BACKEND}_threads_kernel_registration.${threads_extension}")
    sight_compute_generate_kokkos_source(
        "${threads_source}" Kokkos::Threads "${threads_runtime}" "${namespace}" threads FALSE
    )
    set_property(GLOBAL PROPERTY "SIGHT_COMPUTE_${backend_upper}_THREADS_SOURCE" "${threads_source}")
endfunction()

# CMake function for generating Kokkos source files for the Threads backend
function(sight_compute_generate_threads_source OUTPUT)
    sight_compute_generate_kokkos_source(
        "${OUTPUT}" Kokkos::Threads host sight::module::compute::cpu_parallel device FALSE
    )
    set_property(GLOBAL PROPERTY SIGHT_COMPUTE_THREADS_KERNEL_SOURCE "${OUTPUT}")
endfunction()
