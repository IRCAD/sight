set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})

if(WIN32)
    # Do not automatically copy VCPKG dependencies into the output directory
    set(VCPKG_APPLOCAL_DEPS OFF)
endif()

# Define global definitions for some external libraries

# Boost

add_definitions(
    -DBOOST_ALL_DYN_LINK -DBOOST_THREAD_DONT_PROVIDE_DEPRECATED_FEATURES_SINCE_V3_0_0 -DBOOST_THREAD_PROVIDES_FUTURE
    -DBOOST_THREAD_VERSION=2 -DBOOST_SPIRIT_USE_PHOENIX_V3
)

#Fix error with BOOST_JOIN and qt moc
set(CMAKE_AUTOMOC_MOC_OPTIONS "-DBOOST_NO_TEMPLATE_PARTIAL_SPECIALIZATION")

set(SIGHT_APP_VENDOR "IRCAD" CACHE STRING "Name of your organization")
set(SIGHT_APP_VENDOR_URL "https://www.ircad.fr" CACHE STRING "URL of your organization")

# Define some paths whether we are building Sight or using it
if(FW_BUILD_EXTERNAL)
    set(FWCMAKE_BUILD_FILES_DIR ${CMAKE_CURRENT_LIST_DIR}/build)
    set(FWCMAKE_INSTALL_FILES_DIR ${CMAKE_CURRENT_LIST_DIR}/install)
    set(FWCMAKE_RESOURCE_PATH ${CMAKE_CURRENT_LIST_DIR})
else()
    set(FWCMAKE_BUILD_FILES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake/build/")
    set(FWCMAKE_INSTALL_FILES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/cmake/install/")
    # FWCMAKE_RESOURCE_PATH already set in main CMakeLists.txt
endif()

# Define the path 'FW_SIGHT_EXTERNAL_LIBRARIES_DIR' used to find external libraries required by our applications
macro(set_external_libraries_dir)
    if(FW_BUILD_EXTERNAL)
        if(WIN32)
            set(FW_SIGHT_EXTERNAL_LIBRARIES_DIR "${Sight_BINARY_DIR}")
        else()
            set(FW_SIGHT_EXTERNAL_LIBRARIES_DIR "${Sight_LIBRARY_DIR}/..")
        endif()
    endif()

    if(WIN32)
        if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
            set(SIGHT_VCPKG_RUNTIME_DIR "${_VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin")
        else()
            set(SIGHT_VCPKG_RUNTIME_DIR "${_VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
        endif()
    endif()
endmacro()

include(${FWCMAKE_INSTALL_FILES_DIR}/helper.cmake)
include(${FWCMAKE_BUILD_FILES_DIR}/plugin_config.cmake)
include(${FWCMAKE_BUILD_FILES_DIR}/doctest.cmake)
include(${FWCMAKE_BUILD_FILES_DIR}/profile_config.cmake)
include(${FWCMAKE_INSTALL_FILES_DIR}/generic_install.cmake)
include(${FWCMAKE_INSTALL_FILES_DIR}/get_git_rev.cmake)
if(UNIX)
    include(${FWCMAKE_BUILD_FILES_DIR}/linux/manpage.cmake)
endif()

# Get the privilege excalation string
macro(get_admin_request_string ADMIN_REQUEST)
    string(
        CONCAT ${ADMIN_REQUEST}
               "rem This executable was marked as requiring admin access.\n"
               "rem Check if we have elevated privileges\n"
               "whoami /all | findstr S-1-16-12288 > nul\n"
               "rem if we do not have those, restart the script as Admin\n"
               "if %errorlevel%==1 if not \"%~1\"==\"/noadmin\" "
               "(\n"
               "    if \"%~1\" == \"\" (\n"
               "        powershell Start-Process -verb runas '%~f0' & exit /b\n"
               "    ) else (\n"
               "        powershell Start-Process -verb runas -ArgumentList '%*' '%~f0' & exit /b\n"
               "    )\n"
               ")\n"
    )
endmacro()

# Create the target sources group
macro(group_maker SIGHT_TARGET)
    file(GLOB_RECURSE PRJ_SOURCES "${${SIGHT_TARGET}_DIR}/*")
    foreach(SRC ${PRJ_SOURCES})
        string(REGEX REPLACE ${${SIGHT_TARGET}_DIR} "" REL_DIR "${SRC}")
        string(REGEX REPLACE "[\\\\/][^\\\\/]*$" "" REL_DIR "${REL_DIR}")
        string(REGEX REPLACE "^[\\\\/]" "" REL_DIR "${REL_DIR}")
        string(REPLACE "/" "\\" REL_DIR "${REL_DIR}")
        source_group("${REL_DIR}" FILES ${SRC})
    endforeach()

    file(GLOB_RECURSE PRJ_BUILD_SOURCES "${${SIGHT_TARGET}_BUILD_DIR}/*.cpp" "${${SIGHT_TARGET}_BUILD_DIR}/*.hpp")
    foreach(SRC ${PRJ_BUILD_SOURCES})
        source_group("genFiles" FILES ${SRC})
    endforeach()
endmacro()

# Generate a custom license file if a repository-wide file exists
macro(gen_license_file)
    if(WIN32 AND EXISTS ${CMAKE_SOURCE_DIR}/cmake/license.rtf.in)
        configure_file(${CMAKE_SOURCE_DIR}/cmake/license.rtf.in ${CMAKE_CURRENT_BINARY_DIR}/NSIS/license.rtf @ONLY)
    endif()
endmacro()

# Set the header installation directory
function(get_header_file_install_destination)
    # Paths for config files are:
    # activity -> activity/theme/project/
    # apps -> project
    # example -> project
    # lib -> theme/project/ except for theme=main project
    # module -> module/theme/project/  except for theme=main module/project
    # tutorials -> project
    file(RELATIVE_PATH CURRENT_SOURCE_DIR_REL ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
    string(REPLACE "/" ";" CURRENT_SOURCE_DIRS ${CURRENT_SOURCE_DIR_REL})

    list(GET CURRENT_SOURCE_DIRS 0 ROOT)
    list(LENGTH CURRENT_SOURCE_DIRS CURRENT_SOURCE_DIRS_LEN)
    if(CURRENT_SOURCE_DIRS_LEN LESS 3)
        list(GET CURRENT_SOURCE_DIRS 1 PROJECT)
        set(PROJECT_PATH "${PROJECT}")
    else()
        list(GET CURRENT_SOURCE_DIRS 1 THEME)
        list(GET CURRENT_SOURCE_DIRS 2 PROJECT)
        string(REPLACE "__" "." THEME ${THEME})
        set(PROJECT_PATH "${THEME}/${PROJECT}")
    endif()
    if(CURRENT_SOURCE_DIRS_LEN GREATER 3)
        list(SUBLIST CURRENT_SOURCE_DIRS 3 -1 PROJECT_SUBDIRECTORIES)
        list(JOIN PROJECT_SUBDIRECTORIES "/" PROJECT_SUBDIRECTORIES)
        string(APPEND PROJECT_PATH "/${PROJECT_SUBDIRECTORIES}")
    endif()

    if("${ROOT}" STREQUAL "lib")
        set(HEADER_FILE_DESTINATION_REL "${PROJECT_PATH}")
    else()
        if("${ROOT}" STREQUAL "module" OR "${ROOT}" STREQUAL "activity")
            set(HEADER_FILE_DESTINATION_REL "${ROOT}/${PROJECT_PATH}")
        else()
            set(HEADER_FILE_DESTINATION_REL "${PROJECT}")
        endif()
    endif()
    set(HEADER_FILE_DESTINATION_REL "${HEADER_FILE_DESTINATION_REL}" PARENT_SCOPE)
    set(HEADER_FILE_DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/include/${PROJECT_NAME}/${HEADER_FILE_DESTINATION_REL}"
        PARENT_SCOPE
    )
endfunction()

# Configure header template
macro(configure_header_file SIGHT_TARGET FILENAME HEADER_FILE_DESTINATION HEADER_FILE_DESTINATION_REL)

    configure_file("${FWCMAKE_BUILD_FILES_DIR}/${FILENAME}.in" ${HEADER_FILE_DESTINATION}/${FILENAME} IMMEDIATE @ONLY)

    install(FILES ${HEADER_FILE_DESTINATION}/${FILENAME}
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${FW_INSTALL_PATH_SUFFIX}/${HEADER_FILE_DESTINATION_REL}
    )
endmacro()

# Initialize the project and set basic variables
macro(init_project PRJ_NAME PRJ_TYPE)
    set(SIGHT_TARGET ${PRJ_NAME})
    set(PRJ_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

    set(${SIGHT_TARGET}_HEADERS)
    set(${SIGHT_TARGET}_SOURCES)

    file(GLOB_RECURSE HEADERS "${PRJ_SOURCE_DIR}/*.hpp" "${PRJ_SOURCE_DIR}/*.h" "${PRJ_SOURCE_DIR}/*.hxx"
         "${PRJ_SOURCE_DIR}/*.cuh"
    )
    file(GLOB_RECURSE SOURCES "${PRJ_SOURCE_DIR}/*.cpp" "${PRJ_SOURCE_DIR}/*.c" "${PRJ_SOURCE_DIR}/*.cxx"
         "${PRJ_SOURCE_DIR}/*.cu"
    )

    if(NOT "${PRJ_TYPE}" STREQUAL "TEST" AND NOT "${PRJ_TYPE}" STREQUAL "GUI_TEST")
        list(FILTER SOURCES EXCLUDE REGEX "/test/detail")
        list(FILTER SOURCES EXCLUDE REGEX "/test/mut")
        list(FILTER SOURCES EXCLUDE REGEX "/test/uit")
        list(FILTER SOURCES EXCLUDE REGEX "/test/ut")
    endif()

    list(APPEND ${SIGHT_TARGET}_HEADERS ${HEADERS})
    list(APPEND ${SIGHT_TARGET}_SOURCES ${SOURCES})

    set(${SIGHT_TARGET}_DIR ${CMAKE_CURRENT_SOURCE_DIR})
    set(${SIGHT_TARGET}_DIR ${${SIGHT_TARGET}_DIR} PARENT_SCOPE)
    set(${SIGHT_TARGET}_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR})
    set(${SIGHT_TARGET}_BUILD_DIR ${CMAKE_CURRENT_BINARY_DIR} PARENT_SCOPE)

    set(${SIGHT_TARGET}_HEADERS ${${SIGHT_TARGET}_HEADERS} PARENT_SCOPE)
    set(${SIGHT_TARGET}_SOURCES ${${SIGHT_TARGET}_SOURCES} PARENT_SCOPE)

    file(GLOB_RECURSE ${SIGHT_TARGET}_RC_FILES "${PRJ_SOURCE_DIR}/rc/*" "${PRJ_SOURCE_DIR}/ut/rc/*"
         "${PRJ_SOURCE_DIR}/tu/rc/*"
    )
    set(${SIGHT_TARGET}_RC_FILES ${${SIGHT_TARGET}_RC_FILES} PARENT_SCOPE)
    set_source_files_properties(${${SIGHT_TARGET}_RC_FILES} PROPERTIES HEADER_FILE_ONLY TRUE)

    file(GLOB ${SIGHT_TARGET}_CMAKE_FILES "${PRJ_SOURCE_DIR}/*.txt" "${PRJ_SOURCE_DIR}/*.cmake")
    set(${SIGHT_TARGET}_CMAKE_FILES ${${SIGHT_TARGET}_CMAKE_FILES} PARENT_SCOPE)
    set_source_files_properties(${${SIGHT_TARGET}_CMAKE_FILES} PROPERTIES HEADER_FILE_ONLY TRUE)

    group_maker(${SIGHT_TARGET})
endmacro()

# Configure the project
macro(configure_project SIGHT_TARGET)
    string(TOUPPER ${PROJECT_NAME}_${SIGHT_TARGET} TARGET_NAME_UPCASE)

    if(TARGET_OBJECT_LIB)
        set(BUILD_TARGET_NAME ${TARGET_OBJECT_LIB})
    else()
        set(BUILD_TARGET_NAME ${SIGHT_TARGET})
    endif()

    target_compile_definitions(${BUILD_TARGET_NAME} PRIVATE "${TARGET_NAME_UPCASE}_EXPORTS")

    # Get CMake target type (not Sight one)
    get_target_property(TARGET_TYPE ${SIGHT_TARGET} TYPE)

    if(NOT ${TARGET_TYPE} MATCHES "EXECUTABLE")
        set(${SIGHT_TARGET}_LIBRARY "$<TARGET_FILE:${SIGHT_TARGET}>")
        set(${SIGHT_TARGET}_LIBRARY ${${SIGHT_TARGET}_LIBRARY} PARENT_SCOPE)
    endif()

endmacro()

# Create a target for the resources
macro(create_resources_target TARGET TARGET_RC RES_DIR TARGET_RC_DIR)
    file(GLOB_RECURSE RESOURCES_FILES "${RES_DIR}/*")
    set(CREATED_RESOURCES_LIST)
    foreach(RESOURCE_FILE ${RESOURCES_FILES})
        file(RELATIVE_PATH REL_PATH "${RES_DIR}" "${RESOURCE_FILE}")
        if("${TARGET_RC_DIR}/${REL_PATH}" MATCHES "^.*\\.(txt|xml|cfg)$")
            set(COPY_COMMAND
                ${CMAKE_COMMAND} -DIN_FILE="${RES_DIR}/${REL_PATH}" -DOUT_FILE="${TARGET_RC_DIR}/${REL_PATH}"
                -DFWPROJECT_NAME="${SIGHT_TARGET_RC}" -D${TARGET}_VERSION="${${TARGET}_VERSION}"
                -DPROJECT_VERSION="${PROJECT_VERSION}" -P ${FWCMAKE_RESOURCE_PATH}/build/configure_file.cmake
            )
            set(COPY_DEPENDS "${FWCMAKE_RESOURCE_PATH}/build/configure_file.cmake")
        else()

            set(COPY_COMMAND ${CMAKE_COMMAND} -E copy "${RES_DIR}/${REL_PATH}" "${TARGET_RC_DIR}/${REL_PATH}")
            set(COPY_DEPENDS)
        endif()

        add_custom_command(
            OUTPUT "${TARGET_RC_DIR}/${REL_PATH}"
            COMMAND ${COPY_COMMAND}
            DEPENDS "${RES_DIR}/${REL_PATH}" ${COPY_DEPENDS}
            COMMENT "Copy resource ${RESOURCE_FILE}"
        )
        list(APPEND CREATED_RESOURCES_LIST "${TARGET_RC_DIR}/${REL_PATH}")

    endforeach()

    add_custom_target("${TARGET_RC}" DEPENDS ${CREATED_RESOURCES_LIST} COMMENT "Copy resources")

    # Adds project into folder rc
    set_target_properties("${TARGET_RC}" PROPERTIES FOLDER "rc")

    unset(CREATED_RESOURCES_LIST)
endmacro()

# Create a resource installation target
macro(create_resources_install_target CONFIGURED_FILES_DIR DESTINATION)
    install(DIRECTORY "${CONFIGURED_FILES_DIR}/" DESTINATION "${DESTINATION}/")
endmacro()

# Create an executable target
macro(fw_exec SIGHT_TARGET)
    set(options CONSOLE REQUIRE_ADMIN)
    set(oneValueArgs)
    set(multiValueArgs)
    cmake_parse_arguments(FWEXEC "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(WIN32 AND NOT ${FWEXEC_CONSOLE})
        set(GUI_TYPE WIN32)
    else()
        add_definitions(-D_CONSOLE)
    endif()

    add_executable(
        ${SIGHT_TARGET} ${GUI_TYPE} ${${SIGHT_TARGET}_HEADERS} ${${SIGHT_TARGET}_SOURCES} ${${SIGHT_TARGET}_RC_FILES}
                        ${${SIGHT_TARGET}_CMAKE_FILES}
    )

    set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_TARGET_TYPE "EXECUTABLE")

    # On linux add ".bin" suffix, to distinguish executable (.bin) from launcher script(.sh).
    if(UNIX)
        set_target_properties(${SIGHT_TARGET} PROPERTIES SUFFIX ".bin")
    endif()

    configure_project(${SIGHT_TARGET})

    if(EXISTS "${PRJ_SOURCE_DIR}/rc")
        set(${SIGHT_TARGET}_RC_BUILD_DIR "${CMAKE_BINARY_DIR}/${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}")
        create_resources_target(
            ${SIGHT_TARGET} ${SIGHT_TARGET}_rc "${PRJ_SOURCE_DIR}/rc" "${${SIGHT_TARGET}_RC_BUILD_DIR}"
        )
        add_dependencies(${SIGHT_TARGET} ${SIGHT_TARGET}_rc)

        create_resources_install_target("${${SIGHT_TARGET}_RC_BUILD_DIR}" "${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}")
    endif()

    # Configure launcher script
    if(UNIX)

        string(TOLOWER ${SIGHT_TARGET} ${SIGHT_TARGET}_SCRIPT)
        set(PROJECT_EXECUTABLE "${SIGHT_TARGET}.bin")

        # Build the shell script from template_exe.sh.in
        configure_file(
            ${FWCMAKE_RESOURCE_PATH}/build/linux/template_exe.sh.in
            ${CMAKE_CURRENT_BINARY_DIR}/${${SIGHT_TARGET}_SCRIPT} @ONLY
        )

        file(
            COPY ${CMAKE_CURRENT_BINARY_DIR}/${${SIGHT_TARGET}_SCRIPT}
            DESTINATION ${CMAKE_BINARY_DIR}/bin
            FILE_PERMISSIONS
                OWNER_READ
                OWNER_WRITE
                OWNER_EXECUTE
                GROUP_READ
                GROUP_EXECUTE
                WORLD_READ
                WORLD_EXECUTE
        )

        add_man_page(${SIGHT_TARGET})

    elseif(WIN32)
        string(TOLOWER ${SIGHT_TARGET}.bat ${SIGHT_TARGET}_SCRIPT)
        set(PROJECT_EXECUTABLE ${SIGHT_TARGET})

        if(${FWEXEC_REQUIRE_ADMIN})
            get_admin_request_string(ADMIN_REQUEST)
        endif()

        configure_file(
            ${FWCMAKE_RESOURCE_PATH}/build/windows/template_exe.bat.in
            ${CMAKE_CURRENT_BINARY_DIR}/${${SIGHT_TARGET}_SCRIPT} @ONLY
        )
        configure_file(
            ${FWCMAKE_RESOURCE_PATH}/install/windows/template_exe.bat.in
            ${CMAKE_CURRENT_BINARY_DIR}/install/${${SIGHT_TARGET}_SCRIPT} @ONLY
        )
        install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/install/${${SIGHT_TARGET}_SCRIPT} DESTINATION bin)
        unset(ADMIN_REQUEST)
        file(
            COPY ${CMAKE_CURRENT_BINARY_DIR}/${${SIGHT_TARGET}_SCRIPT}
            DESTINATION ${CMAKE_BINARY_DIR}/bin
            FILE_PERMISSIONS
                OWNER_READ
                OWNER_WRITE
                OWNER_EXECUTE
                GROUP_READ
                GROUP_EXECUTE
                WORLD_READ
                WORLD_EXECUTE
        )
    endif()

    install(TARGETS ${SIGHT_TARGET} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

    # Adds project into folder exec
    set_target_properties(${SIGHT_TARGET} PROPERTIES FOLDER "exec")
endmacro()

# Generic operations shared by sight_test() and sight_gui_test(), both based on doctest
macro(sight_generic_test SIGHT_TARGET)
    set(options)
    set(oneValueArgs REQUIRE_X GUI)
    set(multiValueArgs)
    cmake_parse_arguments(SIGHT_GENERIC_TEST_ARG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    # Substituted into doctest_main.cpp.in: enables the self-supervision code path (re-executing
    # the binary once per test case when more than one is selected) for GUI tests only.
    if(SIGHT_GENERIC_TEST_ARG_GUI)
        set(SIGHT_IS_GUI_TEST 1)
    else()
        set(SIGHT_IS_GUI_TEST 0)
    endif()

    # Substituted there too: a test without a display must not open a window on the desktop of the user.
    if(SIGHT_GENERIC_TEST_ARG_REQUIRE_X)
        set(SIGHT_REQUIRES_DISPLAY 1)
    else()
        set(SIGHT_REQUIRES_DISPLAY 0)
    endif()

    if(SIGHT_ENABLE_PCH AND MSVC AND NOT ${SIGHT_TARGET}_DISABLE_PCH)
        set(${SIGHT_TARGET}_PCH_LIB $<TARGET_OBJECTS:${${SIGHT_TARGET}_PCH_TARGET}>)
    endif()

    string(REGEX REPLACE "_m?ui?t$" "" BASE_TARGET "${SIGHT_TARGET}")

    if(TARGET ${BASE_TARGET})
        get_target_property(TARGET_TYPE ${BASE_TARGET} SIGHT_TARGET_TYPE)
        if("${TARGET_TYPE}" STREQUAL "MODULE")
            string(REPLACE "_" "::" BASE_MODULE ${BASE_TARGET})

            # This variable is used in doctest_main.cpp to automatically load the module of the test
            set(TESTED_MODULE "${PROJECT_NAME}::${BASE_MODULE}")
            set(TESTED_MODULE_PATH "${SIGHT_MODULE_RC_PREFIX}")
        endif()
    else()
        cmake_path(
            RELATIVE_PATH CMAKE_CURRENT_SOURCE_DIR BASE_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE
            CURRENT_SOURCE_DIR_REL
        )

        if(${CURRENT_SOURCE_DIR_REL} MATCHES "module/")
            message(
                FATAL_ERROR "${CURRENT_SOURCE_DIR_REL} No matching module target '${BASE_TARGET}' for unit-test target "
                            "'${SIGHT_TARGET}'."
            )
        endif()
    endif()

    # Exported by doctest_main.cpp as the sight_test_target symbol, which core looks up to open the test logs
    set(SIGHT_TEST_TARGET_NAME "${SIGHT_TARGET}")

    configure_file(
        "${FWCMAKE_RESOURCE_PATH}/build/doctest_main.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/src/doctest_main.cpp"
        IMMEDIATE @ONLY
    )

    # Each CTest run starts with empty test logs, unless SIGHT_TEST_LOG_KEEP is set
    get_property(test_logs_cleaned GLOBAL PROPERTY SIGHT_TEST_LOGS_CLEANED)
    if(NOT test_logs_cleaned)
        set_property(GLOBAL PROPERTY SIGHT_TEST_LOGS_CLEANED ON)
        set(clean_command "\"${CMAKE_COMMAND}\" \"-DTEST_LOGS_DIR=${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/test-logs\"")
        string(APPEND clean_command " -P \"${FWCMAKE_RESOURCE_PATH}/build/clean_test_logs.cmake\"")
        string(REPLACE "\"" "\\\"" clean_command "${clean_command}")
        file(WRITE "${CMAKE_BINARY_DIR}/CTestCustom.cmake" "set(CTEST_CUSTOM_PRE_TEST \"${clean_command}\")\n")
    endif()

    add_executable(
        ${SIGHT_TARGET}
        ${${SIGHT_TARGET}_HEADERS} ${${SIGHT_TARGET}_SOURCES} ${CMAKE_CURRENT_BINARY_DIR}/src/doctest_main.cpp
        ${${SIGHT_TARGET}_RC_FILES} ${${SIGHT_TARGET}_CMAKE_FILES} ${${SIGHT_TARGET}_PCH_LIB}
    )

    if(SIGHT_ENABLE_COVERAGE)
        # GCC matches the file defining each function, including functions defined in headers.
        string(REGEX REPLACE [=[([][.^$*+?(){}|\\])]=] [=[\\\1]=] test_source_dir_regex "${CMAKE_CURRENT_SOURCE_DIR}")
        # A relative include can leave the test directory through a parent component.
        set(test_coverage_exclude "^${test_source_dir_regex}/([^./][^/]*/)*[^/]+$|(^|/)doctest_main[.]cpp$")
        target_compile_options(
            ${SIGHT_TARGET}
            PRIVATE "$<$<COMPILE_LANG_AND_ID:CXX,GNU>:-fprofile-exclude-files=${test_coverage_exclude}>"
        )
    endif()

    if(WIN32)
        # The export alone is needed, not an import library
        target_link_options(${SIGHT_TARGET} PRIVATE /NOIMPLIB /NOEXP)
    else()
        target_link_options(${SIGHT_TARGET} PRIVATE "LINKER:--export-dynamic-symbol=sight_test_target")
    endif()

    # Do it here because add ".bin" suffix change the ${SIGHT_TARGET} (!!!)
    if(UNIX)
        set(PROJECT_EXECUTABLE "${SIGHT_TARGET}.bin")
        string(TOLOWER "${SIGHT_TARGET}" SIGHT_TEST_SCRIPT)

        # On linux add ".bin" suffix, to distinguish executable (.bin) from launcher script(.sh).
        set_target_properties(${SIGHT_TARGET} PROPERTIES SUFFIX ".bin")
    else()
        set(PROJECT_EXECUTABLE "${SIGHT_TARGET}")
        string(TOLOWER "${SIGHT_TARGET}.exe" SIGHT_TEST_SCRIPT)
    endif()

    set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_TARGET_TYPE "TEST")

    configure_project(${SIGHT_TARGET})

    if(EXISTS "${PRJ_SOURCE_DIR}/ut/rc")
        set(TEST_RC_DIR "${PRJ_SOURCE_DIR}/ut/rc")
    elseif(EXISTS "${PRJ_SOURCE_DIR}/rc")
        set(TEST_RC_DIR "${PRJ_SOURCE_DIR}/rc")
    elseif(EXISTS "${PRJ_SOURCE_DIR}/rc")
        set(TEST_RC_DIR "${PRJ_SOURCE_DIR}/rc")
    endif()
    if(TEST_RC_DIR)
        set(${SIGHT_TARGET}_RC_BUILD_DIR "${CMAKE_BINARY_DIR}/${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}")

        create_resources_target(${SIGHT_TARGET} ${SIGHT_TARGET}_rc "${TEST_RC_DIR}" "${${SIGHT_TARGET}_RC_BUILD_DIR}")
        add_dependencies(${SIGHT_TARGET} ${SIGHT_TARGET}_rc)
    endif()

    # Configure launcher script
    if(UNIX)
        #fill the external modules
        set(SIGHT_EXTRA_MODULES_OPT "")
        foreach(MODULE ${SIGHT_EXTRA_MODULES})
            list(APPEND SIGHT_EXTRA_MODULES_OPT "-B \"${MODULE}\"")
        endforeach()

        # Build the shell script from template_test.sh.in
        configure_file(
            ${FWCMAKE_RESOURCE_PATH}/build/linux/template_test.sh.in ${CMAKE_CURRENT_BINARY_DIR}/${SIGHT_TEST_SCRIPT}
            @ONLY
        )

        # Copy launcher script
        file(
            COPY ${CMAKE_CURRENT_BINARY_DIR}/${SIGHT_TEST_SCRIPT}
            DESTINATION ${CMAKE_BINARY_DIR}/bin/
            FILE_PERMISSIONS
                OWNER_READ
                OWNER_WRITE
                OWNER_EXECUTE
                GROUP_READ
                GROUP_EXECUTE
                WORLD_READ
                WORLD_EXECUTE
        )
    endif()

    # Adds project into folder test
    set_target_properties(${SIGHT_TARGET} PROPERTIES FOLDER "test")

    if(SIGHT_ENABLE_PCH AND NOT ${SIGHT_TARGET}_DISABLE_PCH)
        target_precompile_headers(${SIGHT_TARGET} REUSE_FROM ${${SIGHT_TARGET}_PCH_TARGET})
        if(SIGHT_VERBOSE_PCH)
            message(STATUS "Use ${${SIGHT_TARGET}_PCH_TARGET} precompiled header")
        endif()
        if(UNIX)
            # CMAKE_POSITION_INDEPENDENT_CODE sets "-fPIE" but we also needs the "-fPIC" used in the PCH
            target_compile_options(${SIGHT_TARGET} PRIVATE "-fPIC")
        endif()
    endif()
endmacro()

# Create a GUI test.
# Identical to sight_test(), except that it requires a graphical environment and tags its tests
# with the "gui" CTest label. One CTest entry is generated per doctest test case, so each GUI
# scenario runs in its own process.
macro(sight_gui_test SIGHT_TARGET)
    set(options)
    set(oneValueArgs PROFILE TIMEOUT PREFIX)
    set(multiValueArgs)
    cmake_parse_arguments(SIGHT_GUI_TEST_ARG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    sight_generic_test(${SIGHT_TARGET} REQUIRE_X ON GUI ON)

    target_link_libraries(${SIGHT_TARGET} PRIVATE doctest::doctest)

    # A scenario sees the signals of Sight, and Qt would define emit and signals in them.
    target_compile_definitions(${SIGHT_TARGET} PRIVATE QT_NO_KEYWORDS)

    # The application under test, by default the target name without "_uit". Its profile is found relative to the
    # test executable (<bin>/../<rc prefix>/<app>/profile.xml), which holds in build trees and for downstream projects.
    # PROFILE NONE: real windows on an own display, but no application, as a test of the GUI test engine itself.
    if(NOT SIGHT_GUI_TEST_ARG_PROFILE)
        set(SIGHT_GUI_TEST_ARG_PROFILE "${BASE_TARGET}")
    endif()
    if("${SIGHT_GUI_TEST_ARG_PROFILE}" STREQUAL "NONE")
        # Nothing to check, nor to load.
    elseif(TARGET ${SIGHT_GUI_TEST_ARG_PROFILE})
        get_target_property(SIGHT_GUI_TEST_PROFILE_TYPE ${SIGHT_GUI_TEST_ARG_PROFILE} SIGHT_TARGET_TYPE)
        if(NOT "${SIGHT_GUI_TEST_PROFILE_TYPE}" STREQUAL "APP")
            message(
                FATAL_ERROR "${SIGHT_TARGET}: PROFILE '${SIGHT_GUI_TEST_ARG_PROFILE}' is not an application target."
            )
        endif()
    else()
        message(FATAL_ERROR "${SIGHT_TARGET}: PROFILE '${SIGHT_GUI_TEST_ARG_PROFILE}' is not a target of this project.")
    endif()
    if(NOT "${SIGHT_GUI_TEST_ARG_PROFILE}" STREQUAL "NONE")
        target_compile_definitions(
            ${SIGHT_TARGET}
            PRIVATE SIGHT_GUI_TEST_PROFILE="${SIGHT_MODULE_RC_PREFIX}/${SIGHT_GUI_TEST_ARG_PROFILE}/profile.xml"
                    SIGHT_GUI_TEST_PROFILE_NAME="${SIGHT_GUI_TEST_ARG_PROFILE}"
        )
    endif()

    if(NOT SIGHT_GUI_TEST_ARG_TIMEOUT)
        set(SIGHT_GUI_TEST_ARG_TIMEOUT 300)
    endif()

    # Mandatory for VSCode to trace the test location and debug it from the IDE.
    sight_doctest_discover_tests(
        ${SIGHT_TARGET}
        TEST_SCRIPT
        ${CMAKE_BINARY_DIR}/bin/${SIGHT_TEST_SCRIPT}
        WORKING_DIRECTORY
        ${CMAKE_BINARY_DIR}/bin
        TEST_ENV
        "${SIGHT_VCPKG_RUNTIME_DIR}"
        "${FW_SIGHT_EXTERNAL_LIBRARIES_DIR}"
        TEST_PREFIX
        "${SIGHT_GUI_TEST_ARG_PREFIX}"
        ADD_LABELS
        gui
        PROPERTIES
        TIMEOUT
        ${SIGHT_GUI_TEST_ARG_TIMEOUT}
    )
endmacro()

# Create a unit test
macro(sight_test SIGHT_TARGET)
    set(options)
    set(oneValueArgs
        TYPE
        PCH
        START
        PRIORITY
        CONSOLE
        OBJECT_LIBRARY
        WARNINGS_AS_ERRORS
        UNIQUE
        FAST_DEBUG
        REQUIRE_X
    )
    set(multiValueArgs)
    cmake_parse_arguments(SIGHT_TEST_ARG "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    if(EXISTS "${${SIGHT_TARGET}_DIR}/ui")
        list(FILTER ${SIGHT_TARGET}_HEADERS EXCLUDE REGEX "/ui/")
        list(FILTER ${SIGHT_TARGET}_SOURCES EXCLUDE REGEX "/ui/")
    endif()

    sight_generic_test(${SIGHT_TARGET} REQUIRE_X ${SIGHT_TEST_ARG_REQUIRE_X})

    target_link_libraries(${SIGHT_TARGET} PRIVATE doctest::doctest)

    # Labels let CI select tests by target, since test names no longer contain the target name
    set(SIGHT_TEST_LABELS)
    if(${SIGHT_TARGET} MATCHES "_mut$")
        list(APPEND SIGHT_TEST_LABELS manual)
    endif()
    if(${SIGHT_TARGET} MATCHES "dicom")
        list(APPEND SIGHT_TEST_LABELS dicom)
    endif()
    if(SIGHT_TEST_LABELS)
        set(SIGHT_TEST_LABELS ADD_LABELS ${SIGHT_TEST_LABELS})
    endif()

    # Mandatory for VSCode to trace the test location and debug it from the IDE
    sight_doctest_discover_tests(
        ${SIGHT_TARGET}
        TEST_SCRIPT
        ${CMAKE_BINARY_DIR}/bin/${SIGHT_TEST_SCRIPT}
        WORKING_DIRECTORY
        ${CMAKE_BINARY_DIR}/bin
        TEST_ENV
        "${SIGHT_VCPKG_RUNTIME_DIR}"
        "${FW_SIGHT_EXTERNAL_LIBRARIES_DIR}"
        ${SIGHT_TEST_LABELS}
    )
endmacro()

# Create a library target
macro(fw_lib SIGHT_TARGET OBJECT_LIBRARY)

    if(${OBJECT_LIBRARY})
        set(TARGET_OBJECT_LIB ${SIGHT_TARGET}_obj)
        set(TARGET_NAME ${TARGET_OBJECT_LIB})
    else()
        set(TARGET_NAME ${SIGHT_TARGET})
    endif()

    if(SIGHT_ENABLE_PCH AND MSVC AND NOT ${SIGHT_TARGET}_DISABLE_PCH)
        set(${TARGET_NAME}_PCH_LIB $<TARGET_OBJECTS:${${TARGET_NAME}_PCH_TARGET}>)
    endif()

    if(${OBJECT_LIBRARY})

        add_library(
            ${TARGET_OBJECT_LIB} OBJECT
            ${${SIGHT_TARGET}_HEADERS} ${${SIGHT_TARGET}_SOURCES} ${${SIGHT_TARGET}_RC_FILES}
            ${${SIGHT_TARGET}_CMAKE_FILES} $<BUILD_INTERFACE:${${SIGHT_TARGET}_PCH_LIB}>
        )

        add_library(
            ${SIGHT_TARGET} SHARED $<TARGET_OBJECTS:${TARGET_OBJECT_LIB}> $<BUILD_INTERFACE:${${TARGET_NAME}_PCH_LIB}>
        )

        target_include_directories(
            ${TARGET_OBJECT_LIB}
            PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include> $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/>
                   $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/__/>
        )
        target_include_directories(${SIGHT_TARGET} PUBLIC $<INSTALL_INTERFACE:include>)
        target_link_libraries(${SIGHT_TARGET} PUBLIC ${TARGET_OBJECT_LIB})
        # Preserve the object target for build-tree consumers without exporting it from the shared library.
        set_property(TARGET ${SIGHT_TARGET} PROPERTY INTERFACE_LINK_LIBRARIES "$<BUILD_INTERFACE:${TARGET_OBJECT_LIB}>")
    else()
        add_library(
            ${SIGHT_TARGET} SHARED ${${SIGHT_TARGET}_HEADERS} ${${SIGHT_TARGET}_SOURCES} ${${SIGHT_TARGET}_RC_FILES}
                                   ${${SIGHT_TARGET}_CMAKE_FILES} $<BUILD_INTERFACE:${${SIGHT_TARGET}_PCH_LIB}>
        )
        target_include_directories(
            ${SIGHT_TARGET}
            PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include/> $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/>
                   $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/__/> $<INSTALL_INTERFACE:include>
        )
    endif()

    set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_TARGET_TYPE "LIBRARY")

    configure_project(${SIGHT_TARGET})

    # Set version properties
    set_target_properties(
        ${SIGHT_TARGET} PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION
                                                              ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    )

    set_target_properties(${SIGHT_TARGET} PROPERTIES OUTPUT_NAME ${PROJECT_NAME}_${SIGHT_TARGET})

    if(EXISTS "${PRJ_SOURCE_DIR}/rc")
        set(${SIGHT_TARGET}_RC_BUILD_DIR "${CMAKE_BINARY_DIR}/${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}")
        create_resources_target(
            ${SIGHT_TARGET} ${SIGHT_TARGET}_rc "${PRJ_SOURCE_DIR}/rc" "${${SIGHT_TARGET}_RC_BUILD_DIR}"
        )
        add_dependencies(${SIGHT_TARGET} ${SIGHT_TARGET}_rc)

        create_resources_install_target("${${SIGHT_TARGET}_RC_BUILD_DIR}" "${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}")
        set_target_properties(
            ${SIGHT_TARGET} PROPERTIES SIGHT_MODULE_RC_DIR
                                       "\${_IMPORT_PREFIX}/${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}"
        )
    endif()

    # create the config.hpp for the current library
    get_header_file_install_destination()
    configure_header_file(${SIGHT_TARGET} "config.hpp" "${HEADER_FILE_DESTINATION}" "${HEADER_FILE_DESTINATION_REL}")

    # export and install target
    if(NOT ${SIGHT_TARGET} MATCHES "^pch.*")
        install(
            DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${FW_INSTALL_PATH_SUFFIX}/${HEADER_FILE_DESTINATION_REL}
            FILES_MATCHING
            PATTERN "*.h"
            PATTERN "*.hpp"
            PATTERN "*.hxx"
            PATTERN "*.cuh" # CUDA
            PATTERN "test/api*" EXCLUDE
            PATTERN "test/detail*" EXCLUDE
            PATTERN "test/mut*" EXCLUDE
            PATTERN "test/ui*" EXCLUDE
            PATTERN "test/uit*" EXCLUDE
            PATTERN "test/ut*" EXCLUDE
        )

        set(TARGETS_TO_EXPORT ${SIGHT_TARGET})

        if(${OBJECT_LIBRARY})
            set(TARGETS_TO_EXPORT ${SIGHT_TARGET} ${TARGET_OBJECT_LIB})
        endif()
        install(
            TARGETS ${TARGETS_TO_EXPORT}
            EXPORT ${PROJECT_NAME}_${SIGHT_TARGET}_Targets
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
            ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
            INCLUDES
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/${FW_INSTALL_PATH_SUFFIX}
        )

        if(WIN32)
            install(
                FILES $<TARGET_PDB_FILE:${SIGHT_TARGET}>
                DESTINATION ${CMAKE_INSTALL_BINDIR}
                CONFIGURATIONS Debug RelWithDebInfo
                OPTIONAL
            )
        endif()

        # Add all targets to the build-tree export set
        set_property(
            TARGET ${SIGHT_TARGET} PROPERTY SIGHT_BUILD_EXPORT_FILE
                                            "${CMAKE_BINARY_DIR}/cmake/${PROJECT_NAME}_${SIGHT_TARGET}_Targets.cmake"
        )
        export(EXPORT ${PROJECT_NAME}_${SIGHT_TARGET}_Targets
               FILE "${CMAKE_BINARY_DIR}/cmake/${PROJECT_NAME}_${SIGHT_TARGET}_Targets.cmake"
               NAMESPACE ${PROJECT_NAME}::
        )

        # Install sight_Project_Targets.cmake
        install(
            EXPORT ${PROJECT_NAME}_${SIGHT_TARGET}_Targets
            FILE ${PROJECT_NAME}_${SIGHT_TARGET}_Targets.cmake
            NAMESPACE ${PROJECT_NAME}::
            DESTINATION ${FWCONFIG_PACKAGE_LOCATION}
        )
        get_property(COMPONENTS GLOBAL PROPERTY ${PROJECT_NAME}_COMPONENTS)
        set_property(GLOBAL PROPERTY ${PROJECT_NAME}_COMPONENTS ${COMPONENTS};${SIGHT_TARGET})

        # Add Sight targets dependencies
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Dependencies.cmake")
            configure_file(
                "${CMAKE_CURRENT_SOURCE_DIR}/Dependencies.cmake" "${CMAKE_CURRENT_BINARY_DIR}/Dependencies.cmake"
                COPYONLY IMMEDIATE
            )
        else()
            # Create empty file
            file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/Dependencies.cmake" "")
        endif()

        # Install the sight_project_Dependencies.cmake
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/Dependencies.cmake"
                RENAME ${PROJECT_NAME}_${SIGHT_TARGET}_Dependencies.cmake DESTINATION ${FWCONFIG_PACKAGE_LOCATION}
        )

        # Adds project into folder lib
        set_target_properties(${SIGHT_TARGET} PROPERTIES FOLDER "lib")
        set_target_properties(${SIGHT_TARGET} PROPERTIES EXPORT_PROPERTIES "SIGHT_MODULE_RC_DIR")
    endif()

    if(SIGHT_ENABLE_PCH AND NOT ${SIGHT_TARGET}_DISABLE_PCH)
        target_precompile_headers(${TARGET_NAME} REUSE_FROM ${${TARGET_NAME}_PCH_TARGET})
        if(SIGHT_VERBOSE_PCH)
            message(STATUS "Use ${${SIGHT_TARGET}_PCH_TARGET} precompiled header")
        endif()
    endif()

endmacro()

# Create a module target
# Disable too many statements error for cmake-lint
# cmake-lint: disable=R0915
# cmake-lint: disable=R0912
macro(fw_module SIGHT_TARGET TARGET_TYPE TARGET_REQUIRE_ADMIN)

    if(SIGHT_ENABLE_PCH AND MSVC AND NOT ${SIGHT_TARGET}_DISABLE_PCH)
        set(${SIGHT_TARGET}_PCH_LIB $<TARGET_OBJECTS:${${SIGHT_TARGET}_PCH_TARGET}>)
    endif()

    if(${SIGHT_TARGET}_SOURCES)

        add_library(
            ${SIGHT_TARGET} SHARED
            ${ARGN} ${${SIGHT_TARGET}_HEADERS} ${${SIGHT_TARGET}_SOURCES} ${${SIGHT_TARGET}_RC_FILES}
            ${${SIGHT_TARGET}_CMAKE_FILES} $<BUILD_INTERFACE:${${SIGHT_TARGET}_PCH_LIB}>
        )

        # create the custom command that may generate the plugin.xml and the registerServices.cpp file
        if(EXISTS "${${SIGHT_TARGET}_DIR}/rc/plugin.xml" OR NOT "${SIGHT_PLUGIN_XML}" STREQUAL "")
            target_sources(${SIGHT_TARGET} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/registerServices.cpp")
            set_source_files_properties(
                "${CMAKE_CURRENT_BINARY_DIR}/registerServices.cpp" PROPERTIES GENERATED TRUE SKIP_AUTOMOC ON
            )

            plugin_setup("${SIGHT_TARGET}")
        endif()

        configure_project(${SIGHT_TARGET})

        set_target_properties(
            ${SIGHT_TARGET} PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION
                                                                  ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
        )

        # create the config.hpp for the current module
        get_header_file_install_destination()
        configure_header_file(
            ${SIGHT_TARGET} "config.hpp" "${HEADER_FILE_DESTINATION}" "${HEADER_FILE_DESTINATION_REL}"
        )

        # Allows include of type <ui/config.hpp>
        target_include_directories(${SIGHT_TARGET} PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>)
        # Allows include of all folders in lib, i.e. <ui/..> <io/..> ...
        target_include_directories(${SIGHT_TARGET} PUBLIC $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib>)
        # Allows include of type <__/..> <data/..> ...
        target_include_directories(${SIGHT_TARGET} PUBLIC $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/lib/__>)
        # Allows include of type <module/../..>
        target_include_directories(${SIGHT_TARGET} PUBLIC $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}>)

        if(SIGHT_ENABLE_PCH AND NOT ${SIGHT_TARGET}_DISABLE_PCH)
            target_precompile_headers(${SIGHT_TARGET} REUSE_FROM ${${SIGHT_TARGET}_PCH_TARGET})
            if(SIGHT_VERBOSE_PCH)
                message(STATUS "Use ${${SIGHT_TARGET}_PCH_TARGET} precompiled header")
            endif()
        endif()
    else()
        add_library(${SIGHT_TARGET} INTERFACE ${${SIGHT_TARGET}_RC_FILES} ${${SIGHT_TARGET}_CMAKE_FILES})
    endif()

    if("${TARGET_TYPE}" STREQUAL "APP")
        set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_TARGET_TYPE "APP")
        set_target_properties(${SIGHT_TARGET} PROPERTIES FOLDER "app")

        # Install library if the app has one
        get_target_property(TARGET_TYPE ${SIGHT_TARGET} TYPE)
        if(NOT "${TARGET_TYPE}" STREQUAL "INTERFACE_LIBRARY")
            install(TARGETS ${SIGHT_TARGET} RUNTIME DESTINATION ${SIGHT_MODULE_LIB_PREFIX})
        endif()

        if(UNIX)
            # Install shortcut
            string(TOLOWER ${SIGHT_TARGET} APP_NAME)

            set(LAUNCHER "sightrun.bin")
            set(PROFILE_PATH "${SIGHT_TARGET}/profile.xml")
            if(FW_BUILD_EXTERNAL)
                set(LAUNCHER_PATH "${Sight_BINARY_DIR}")
            else()
                set(LAUNCHER_PATH "$me")
            endif()

            # Configure launcher script
            foreach(MODULE ${SIGHT_EXTRA_MODULES})
                list(APPEND SIGHT_EXTRA_MODULES_OPT "-B \"${MODULE}\"")
            endforeach()
            configure_file(
                ${FWCMAKE_RESOURCE_PATH}/build/linux/template.sh.in ${CMAKE_CURRENT_BINARY_DIR}/${APP_NAME} @ONLY
            )

            file(
                COPY ${CMAKE_CURRENT_BINARY_DIR}/${APP_NAME}
                DESTINATION ${CMAKE_BINARY_DIR}/bin
                FILE_PERMISSIONS
                    OWNER_READ
                    OWNER_WRITE
                    OWNER_EXECUTE
                    GROUP_READ
                    GROUP_EXECUTE
                    WORLD_READ
                    WORLD_EXECUTE
            )

            add_man_page(${SIGHT_TARGET})

        elseif(WIN32)
            # Install shortcut
            string(TOLOWER ${SIGHT_TARGET} APP_NAME)

            set(LAUNCHER "sightrun.exe")
            set(PROFILE_PATH "${SIGHT_TARGET}/profile.xml")
            if(FW_BUILD_EXTERNAL)
                set(LAUNCHER_PATH "${Sight_BINARY_DIR}\\${LAUNCHER}")
                cmake_path(NORMAL_PATH LAUNCHER_PATH)
            else()
                set(LAUNCHER_PATH "%BINDIR%\\${LAUNCHER}")
            endif()
            file(TO_NATIVE_PATH "${PROFILE_PATH}" PROFILE_PATH)

            if(${TARGET_REQUIRE_ADMIN})
                get_admin_request_string(ADMIN_REQUEST)
            endif()

            foreach(MODULE ${SIGHT_EXTRA_MODULES})
                list(APPEND SIGHT_EXTRA_MODULES_OPT "-B \"${MODULE}\"")
            endforeach()
            configure_file(
                ${FWCMAKE_RESOURCE_PATH}/build/windows/template.bat.in ${CMAKE_BINARY_DIR}/bin/${APP_NAME}.bat @ONLY
            )

            # For the install, we use relative paths to the module directories
            set(SIGHT_EXTRA_MODULES_OPT "")
            foreach(MODULE ${SIGHT_EXTRA_MODULES})
                cmake_path(GET MODULE FILENAME MODULE_NAME)
                list(APPEND SIGHT_EXTRA_MODULES_OPT "-B \"../share/${MODULE_NAME}\"")
            endforeach()

            configure_file(
                ${FWCMAKE_RESOURCE_PATH}/install/windows/template.bat.in
                ${CMAKE_CURRENT_BINARY_DIR}/install/${APP_NAME}.bat @ONLY
            )
            install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/install/${APP_NAME}.bat DESTINATION bin)

            unset(ADMIN_REQUEST)
        endif()
    else()
        set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_TARGET_TYPE "MODULE")
        set_target_properties(${SIGHT_TARGET} PROPERTIES FOLDER "module")

        # Only prefix with the repository name for modules
        set_target_properties(${SIGHT_TARGET} PROPERTIES OUTPUT_NAME ${PROJECT_NAME}_${SIGHT_TARGET})

        install(TARGETS ${SIGHT_TARGET} EXPORT ${PROJECT_NAME}_${SIGHT_TARGET}_Targets
                RUNTIME DESTINATION ${SIGHT_MODULE_LIB_PREFIX}
        )

        # Add all targets to the build-tree export set
        export(EXPORT ${PROJECT_NAME}_${SIGHT_TARGET}_Targets
               FILE "${CMAKE_BINARY_DIR}/cmake/${PROJECT_NAME}_${SIGHT_TARGET}_Targets.cmake"
               NAMESPACE ${PROJECT_NAME}::
        )

        # Install sight_Project_Targets.cmake
        install(
            EXPORT ${PROJECT_NAME}_${SIGHT_TARGET}_Targets
            FILE ${PROJECT_NAME}_${SIGHT_TARGET}_Targets.cmake
            NAMESPACE ${PROJECT_NAME}::
            DESTINATION ${FWCONFIG_PACKAGE_LOCATION}
        )
        get_property(COMPONENTS GLOBAL PROPERTY ${PROJECT_NAME}_COMPONENTS)
        set_property(GLOBAL PROPERTY ${PROJECT_NAME}_COMPONENTS ${COMPONENTS};${SIGHT_TARGET})
    endif()

    set(${SIGHT_TARGET}_RC_BUILD_DIR "${CMAKE_BINARY_DIR}/${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}")
    if(SIGHT_PLUGIN_XML)
        set(resource_source_dir "${CMAKE_CURRENT_BINARY_DIR}/generated_rc")
        file(MAKE_DIRECTORY "${resource_source_dir}")
        if(EXISTS "${PRJ_SOURCE_DIR}/rc")
            if("${SIGHT_PLUGIN_XML}" STREQUAL "${resource_source_dir}/plugin.xml")
                file(COPY "${PRJ_SOURCE_DIR}/rc/" DESTINATION "${resource_source_dir}" PATTERN "plugin.xml" EXCLUDE)
            else()
                file(COPY "${PRJ_SOURCE_DIR}/rc/" DESTINATION "${resource_source_dir}")
            endif()
        endif()
        if(NOT "${SIGHT_PLUGIN_XML}" STREQUAL "${resource_source_dir}/plugin.xml")
            configure_file("${SIGHT_PLUGIN_XML}" "${resource_source_dir}/plugin.xml" COPYONLY)
        endif()
    else()
        set(resource_source_dir "${PRJ_SOURCE_DIR}/rc")
    endif()
    if(EXISTS "${resource_source_dir}")
        create_resources_target(
            ${SIGHT_TARGET} ${SIGHT_TARGET}_rc "${resource_source_dir}" "${${SIGHT_TARGET}_RC_BUILD_DIR}"
        )
        add_dependencies(${SIGHT_TARGET} ${SIGHT_TARGET}_rc)
    endif()

    create_resources_install_target("${${SIGHT_TARGET}_RC_BUILD_DIR}" "${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}")
    set_target_properties(
        ${SIGHT_TARGET} PROPERTIES SIGHT_MODULE_RC_DIR "\${_IMPORT_PREFIX}/${SIGHT_MODULE_RC_PREFIX}/${SIGHT_TARGET}"
    )

    # Create a property SIGHT_MODULE_ID that can be used to generate profile files
    get_filename_component(SOURCE_DIR_NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)
    string(REPLACE "${SOURCE_DIR_NAME}" "" MODULE_NAME ${SIGHT_TARGET})
    if(MODULE_NAME)
        string(REPLACE "_" "::" MODULE_NAME ${MODULE_NAME})
        # Strip trailing __ for anonymous modules such as sight::ui
        string(REPLACE "__" "" SOURCE_DIR_NAME ${SOURCE_DIR_NAME})
    endif()

    set(MODULE_ID "${MODULE_NAME}${SOURCE_DIR_NAME}")
    if(NOT "${TARGET_TYPE}" STREQUAL "APP")
        set(MODULE_ID "${PROJECT_NAME}::${MODULE_ID}")
    endif()
    set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_MODULE_ID "${MODULE_ID}")

    set_target_properties(
        ${SIGHT_TARGET}
        PROPERTIES EXPORT_PROPERTIES
                   "SIGHT_TARGET_TYPE;SIGHT_START;SIGHT_MODULE_RC_DIR;SIGHT_MODULE_DEPENDENCIES;SIGHT_MODULE_ID"
    )
endmacro()

# Return the precompiled header target from a target
function(
    get_pch_target
    TARGET
    TARGET_DIR
    TYPE
    PCH
    OBJECT_LIBRARY
    FAST_DEBUG
)

    if(${OBJECT_LIBRARY})
        set(TARGET_NAME ${TARGET}_obj)
    else()
        set(TARGET_NAME ${TARGET})
    endif()

    if(NOT PCH STREQUAL "ON")
        # Use pch from an another target
        set(${TARGET_NAME}_PCH_TARGET ${PCH} PARENT_SCOPE)
    elseif(EXISTS "${TARGET_DIR}/pch.hpp")
        # Custom pch
        set(${TARGET_NAME}_PCH_TARGET ${TARGET_NAME} PARENT_SCOPE)
    else()
        # Default pch
        if(FAST_DEBUG AND "${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
            set(PCH_SUFFIX "_og")
        endif()
        set(${TARGET_NAME}_PCH_TARGET pch_core${PCH_SUFFIX} PARENT_SCOPE)
    endif()

endfunction()

# Add a "Sight" target
# Disable too many branches error for cmake-lint
# cmake-lint: disable=R0912
macro(sight_add_target)

    set(options)
    set(oneValueArgs
        TYPE
        PCH
        CONSOLE
        OBJECT_LIBRARY
        WARNINGS_AS_ERRORS
        UNIQUE
        FAST_DEBUG
        REQUIRE_X
        REQUIRE_ADMIN
        PROFILE
        PREFIX
        TIMEOUT
    )
    set(multiValueArgs SOURCES)
    cmake_parse_arguments(SIGHT_TARGET "${options}" "${oneValueArgs}" "${multiValueArgs}" ${ARGN})

    set(NAME ${ARGV0})

    message(STATUS "Configuring ${NAME}: ${CMAKE_CURRENT_SOURCE_DIR}")

    init_project(${NAME} ${SIGHT_TARGET_TYPE})
    list(APPEND ${NAME}_SOURCES ${SIGHT_TARGET_SOURCES})
    list(REMOVE_DUPLICATES ${NAME}_SOURCES)

    if(NOT DEFINED SIGHT_TARGET_PCH)
        set(SIGHT_TARGET_PCH ON)
    elseif(NOT SIGHT_TARGET_PCH)
        set(${SIGHT_TARGET}_DISABLE_PCH ON)
    endif()

    if(NOT DEFINED SIGHT_TARGET_OBJECT_LIBRARY)
        set(SIGHT_TARGET_OBJECT_LIBRARY OFF)
    endif()

    if(NOT DEFINED SIGHT_TARGET_FAST_DEBUG)
        set(SIGHT_TARGET_FAST_DEBUG OFF)
    endif()

    # Get the pch target, test the existence of type variable to exclude unbuilt projects
    if(SIGHT_ENABLE_PCH AND SIGHT_TARGET_TYPE AND SIGHT_TARGET_PCH)
        get_pch_target(
            ${NAME} ${CMAKE_CURRENT_SOURCE_DIR} ${SIGHT_TARGET_TYPE} ${SIGHT_TARGET_PCH} ${SIGHT_TARGET_OBJECT_LIBRARY}
            ${SIGHT_TARGET_FAST_DEBUG}
        )
    endif()

    if("${SIGHT_TARGET_TYPE}" STREQUAL "EXECUTABLE")
        # If the user asked that the executable must be executed as an admin user, we forward the request
        if(SIGHT_TARGET_REQUIRE_ADMIN)
            fw_exec(${SIGHT_TARGET} CONSOLE ${SIGHT_TARGET_CONSOLE} REQUIRE_ADMIN ${SIGHT_TARGET_REQUIRE_ADMIN})
        else()
            fw_exec(${SIGHT_TARGET} CONSOLE ${SIGHT_TARGET_CONSOLE})
        endif()
        gen_license_file()
    elseif("${SIGHT_TARGET_TYPE}" STREQUAL "LIBRARY")
        fw_lib(${SIGHT_TARGET} ${SIGHT_TARGET_OBJECT_LIBRARY})
    elseif("${SIGHT_TARGET_TYPE}" STREQUAL "MODULE")
        fw_module(${SIGHT_TARGET} ${SIGHT_TARGET_TYPE} OFF)
    elseif("${SIGHT_TARGET_TYPE}" STREQUAL "TEST")
        sight_test(${SIGHT_TARGET} REQUIRE_X ${SIGHT_TARGET_REQUIRE_X} "${OPTIONS}")
    elseif("${SIGHT_TARGET_TYPE}" STREQUAL "GUI_TEST")
        sight_gui_test(
            ${SIGHT_TARGET}
            PROFILE
            "${SIGHT_TARGET_PROFILE}"
            TIMEOUT
            "${SIGHT_TARGET_TIMEOUT}"
            PREFIX
            "${SIGHT_TARGET_PREFIX}"
        )
    elseif("${SIGHT_TARGET_TYPE}" STREQUAL "APP")
        get_last_git_tag(${SIGHT_TARGET})
        set(${SIGHT_TARGET}_VERSION ${GIT_TAG})
        if(${SIGHT_TARGET_REQUIRE_ADMIN})
            fw_module(${SIGHT_TARGET} ${SIGHT_TARGET_TYPE} ON)
        else()
            fw_module(${SIGHT_TARGET} ${SIGHT_TARGET_TYPE} OFF)
        endif()
        if(NOT SIGHT_TARGET_UNIQUE)
            set(SIGHT_TARGET_UNIQUE "false")
        else()
            set(SIGHT_TARGET_UNIQUE "true")
        endif()
        set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_PROJECT_VERSION "${${SIGHT_TARGET}_VERSION}")
        set_target_properties(${SIGHT_TARGET} PROPERTIES SIGHT_UNIQUE "${SIGHT_TARGET_UNIQUE}")
        gen_license_file()
    endif()

    if(NOT DEFINED SIGHT_TARGET_WARNINGS_AS_ERRORS OR SIGHT_TARGET_WARNINGS_AS_ERRORS)
        get_target_property(TARGET_TYPE ${SIGHT_TARGET} TYPE)
        # Skip libraries without code
        if(NOT "${TARGET_TYPE}" STREQUAL "INTERFACE_LIBRARY")
            sight_configure_warnings(${SIGHT_TARGET})
        endif()

        # Forward the flag on the object library if it is used
        if(SIGHT_TARGET_OBJECT_LIBRARY)
            sight_configure_warnings(${SIGHT_TARGET}_obj)
        endif()
    endif()

    if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
        if(SIGHT_TARGET_FAST_DEBUG)
            if(UNIX)
                target_compile_options(${SIGHT_TARGET} PRIVATE "-Og")
            elseif(MSVC)
                set_fast_debug_cxx_flags(${SIGHT_TARGET} ${SIGHT_TARGET_OBJECT_LIBRARY})
            endif()
        elseif(MSVC)
            restore_cxx_flags(${SIGHT_TARGET} ${SIGHT_CMAKE_CXX_FLAGS_DEBUG} ${SIGHT_TARGET_OBJECT_LIBRARY})
        endif()
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Dependencies.cmake")
        include("Dependencies.cmake")
    endif()

    if("${SIGHT_TARGET_TYPE}" STREQUAL "EXECUTABLE" OR "${SIGHT_TARGET_TYPE}" STREQUAL "APP")
        generic_install()
    endif()

    # Add the target to a global property, so we can perform other actions on it later
    get_property(sight_targets GLOBAL PROPERTY sight_targets)
    list(APPEND sight_targets ${SIGHT_TARGET})
    set_property(GLOBAL PROPERTY sight_targets "${sight_targets}")
endmacro()

# Used to generate "profile.xml", now done in sight_create_package_targets()
macro(sight_generate_profile TARGET)
    message(WARNING "sight_generate_profile is now deprecated, it is no longer required.")
endmacro()

# Treat warnings as errors if requested
# - deprecated declaration will be displayed as warning and not errors
# - C4211 (nonstandard extension used: redefined extern to static) is disabled for CUDA: nvcc's generated
#   device-function registration stubs (*.cudafe1.stub.c) trigger it under MSVC, it's not something we can
#   fix in our own .cu files
# - enabled by default on all projects, and strongly recommended to not disable it
# - if really necessary, you can disable them by defining sight_add_target(foo TYPE ... WARNINGS_AS_ERRORS OFF)
macro(sight_configure_warnings PROJECT)
    target_compile_options(
        ${PROJECT}
        PRIVATE "$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<COMPILE_LANGUAGE:C,CXX>>:"
                "-Werror;-Wno-error=deprecated-declarations>"
                "$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<COMPILE_LANGUAGE:CUDA>>:"
                "--Werror;all-warnings;-Xcompiler=-Werror,-Wno-error=deprecated-declarations>"
                "$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/WX;/wd4996>"
                # /wd4211: nvcc generates host-side registration stubs for __global__ kernels defined in an
                # anonymous namespace that redeclare them with a different linkage, triggering a false positive
                # MSVC warning in the nvcc-generated code itself (not in our sources).
                "$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=/WX;-Xcompiler=/wd4996;"
                "-Xcompiler=/wd4211>"
    )

    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        if(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 12)
            # disable specific buggy warnings with GCC12, see https://gcc.gnu.org/bugzilla/show_bug.cgi?id=105329
            target_compile_options(
                ${PROJECT} PRIVATE "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:-Wno-restrict;-Wno-stringop-overflow;"
                                   "-Wno-array-bounds>"
            )
        endif()

        if(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 13)
            # disable specific buggy warnings with GCC13, see https://gcc.gnu.org/bugzilla/show_bug.cgi?id=105329
            target_compile_options(
                ${PROJECT} PRIVATE "$<$<CONFIG:Release,RelWithDebInfo,MinSizeRel>:"
                                   "-Wno-stringop-overread;-Wno-error=nonnull>"
            )
        endif()
    endif()
endmacro()

# Find link and manual dependencies for a target
# All targets that do not appear in FILTERED_COMPONENTS is excluded
function(find_target_dependencies TARGET TARGETS_FILTER RESULT_VAR)
    set(DEPENDENCY_LIST)
    set(RESULT "")
    list(APPEND DEPENDENCY_LIST ${TARGET})

    while(DEPENDENCY_LIST)

        list(POP_BACK DEPENDENCY_LIST DEPENDENCY)

        if(NOT PROCESSED_${DEPENDENCY})
            get_target_property(DEPENDS ${DEPENDENCY} LINK_LIBRARIES)
            get_target_property(INTERFACE_DEPENDS ${DEPENDENCY} INTERFACE_LINK_LIBRARIES)
            list(APPEND DEPENDS ${INTERFACE_DEPENDS})

            # Private links of installed shared libraries are exported separately from the link interface.
            get_property(IS_IMPORTED TARGET ${DEPENDENCY} PROPERTY IMPORTED)
            if(IS_IMPORTED)
                get_property(PRIVATE_DEPENDS TARGET ${DEPENDENCY} PROPERTY IMPORTED_LINK_DEPENDENT_LIBRARIES)
                get_property(IMPORT_CONFIG TARGET ${DEPENDENCY} PROPERTY IMPORTED_CONFIGURATIONS)
                if(IMPORT_CONFIG)
                    get_target_property(
                        CONFIG_PRIVATE_DEPENDS ${DEPENDENCY} IMPORTED_LINK_DEPENDENT_LIBRARIES_${IMPORT_CONFIG}
                    )
                    if(NOT CONFIG_PRIVATE_DEPENDS STREQUAL "CONFIG_PRIVATE_DEPENDS-NOTFOUND")
                        set(PRIVATE_DEPENDS "${CONFIG_PRIVATE_DEPENDS}")
                    endif()
                endif()
                list(APPEND DEPENDS ${PRIVATE_DEPENDS})
            endif()

            set(DEPENDS_COPY ${DEPENDS})
            foreach(dep ${DEPENDS})
                if(NOT ${dep} IN_LIST TARGETS_FILTER AND NOT "${dep}" MATCHES "_obj$")
                    list(REMOVE_ITEM DEPENDS_COPY ${dep})
                endif()
            endforeach()

            list(APPEND DEPENDENCY_LIST ${DEPENDS_COPY})

            get_target_property(DEPENDS ${DEPENDENCY} MANUALLY_ADDED_DEPENDENCIES)
            get_target_property(MODULE_DEPENDS ${DEPENDENCY} SIGHT_MODULE_DEPENDENCIES)
            list(APPEND DEPENDS ${MODULE_DEPENDS})
            list(FILTER DEPENDS EXCLUDE REGEX "-NOTFOUND")
            list(REMOVE_DUPLICATES DEPENDS)
            set(DEPENDS_COPY ${DEPENDS})
            foreach(dep ${DEPENDS})
                if(NOT ${dep} IN_LIST TARGETS_FILTER AND NOT "${dep}" STREQUAL "sightrun")
                    list(REMOVE_ITEM DEPENDS_COPY ${dep})
                endif()
            endforeach()
            if(DEPENDS)
                list(APPEND DEPENDENCY_LIST ${DEPENDS_COPY})
            endif()

            set(PROCESSED_${DEPENDENCY} 1)
        endif()

        list(APPEND RESULT ${DEPENDENCY})
    endwhile()

    list(REMOVE_DUPLICATES RESULT)
    list(REMOVE_ITEM RESULT ${TARGET})
    set(${RESULT_VAR} ${RESULT} PARENT_SCOPE)
endfunction()

# Export only file names so consumers can resolve them after relocating the SDK.
function(sight_export_runtime_files target)
    set_property(TARGET ${target} APPEND PROPERTY SIGHT_RUNTIME_FILES ${ARGN})
    get_property(export_properties TARGET ${target} PROPERTY EXPORT_PROPERTIES)
    if(NOT "SIGHT_RUNTIME_FILES" IN_LIST export_properties)
        set_property(TARGET ${target} APPEND PROPERTY EXPORT_PROPERTIES SIGHT_RUNTIME_FILES)
    endif()
endfunction()

# Install runtime files from the target's directory so its component install also includes them.
function(sight_install_runtime_files target)
    cmake_parse_arguments(PARSE_ARGV 1 runtime "" "SOURCE_DIR" "FILES")
    if(NOT runtime_SOURCE_DIR OR NOT runtime_FILES OR runtime_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "sight_install_runtime_files requires SOURCE_DIR and FILES for ${target}")
    endif()

    set(sources "")
    foreach(name IN LISTS runtime_FILES)
        get_filename_component(filename "${name}" NAME)
        if(NOT name STREQUAL filename OR name STREQUAL "." OR name STREQUAL "..")
            message(FATAL_ERROR "Runtime file '${name}' for ${target} must be a file name without a directory")
        endif()
        list(APPEND sources "${runtime_SOURCE_DIR}/${name}")
    endforeach()
    install(FILES ${sources} DESTINATION "${SIGHT_MODULE_LIB_PREFIX}")
    sight_export_runtime_files(${target} ${runtime_FILES})
endfunction()

# This function must be called at the end of the main CMakeLists.txt
# in order to create an APP_install and APP_package for each Sight target of type APP or EXEC
function(sight_create_package_targets SIGHT_COMPONENTS SIGHT_IMPORTED_COMPONENTS)

    # Add an install target for every component
    foreach(COMPONENT ${SIGHT_COMPONENTS})
        if(NOT ${COMPONENT} MATCHES "_obj$")
            get_target_property(COMPONENT_BINARY_DIR ${COMPONENT} BINARY_DIR)
            add_custom_target(
                ${COMPONENT}_install ${CMAKE_COMMAND} -DBUILD_TYPE=${CMAKE_BUILD_TYPE} -P
                                     ${COMPONENT_BINARY_DIR}/cmake_install.cmake
                COMMENT "Install component ${COMPONENT}..."
            )
            add_dependencies(${COMPONENT}_install ${COMPONENT})
        endif()
        get_target_property(DEPENDENCIES ${COMPONENT} MANUALLY_ADDED_DEPENDENCIES)
        list(FILTER DEPENDENCIES EXCLUDE REGEX "_rc")
        list(TRANSFORM DEPENDENCIES PREPEND ${PROJECT_NAME}::)
        set_target_properties(${COMPONENT} PROPERTIES SIGHT_MODULE_DEPENDENCIES "${DEPENDENCIES}")
    endforeach()

    if(WIN32)
        # Might be needed later to get ${OGRE_PLUGIN_DIR}
        find_package(OGRE REQUIRED)
    endif()

    get_property(SIGHT_APPS GLOBAL PROPERTY SIGHT_APPS)
    foreach(APP ${SIGHT_APPS})
        get_target_property(APP_BINARY_DIR ${APP} BINARY_DIR)

        # Add an install target for every app
        add_custom_target(
            ${APP}_install ${CMAKE_COMMAND} -DBUILD_TYPE=${CMAKE_BUILD_TYPE} -P ${APP_BINARY_DIR}/cmake_install.cmake
            COMMENT "Install application ${APP}..."
        )
        add_dependencies(${APP}_install ${APP})

        # Compute all dependencies to find the imported components we need to copy
        set(IMPORTED_RC_DIRS "")
        set(IMPORTED_LIBS "")
        set(IMPORTED_RUNTIME_FILES "")
        set(IMPORTED_DEPENDS "")

        find_target_dependencies(${APP} "${SIGHT_COMPONENTS};${SIGHT_IMPORTED_COMPONENTS}" ALL_DEPENDS)

        profile_setup("${APP}" "${ALL_DEPENDS}")

        foreach(DEP ${ALL_DEPENDS})
            if(NOT ${DEP} IN_LIST SIGHT_COMPONENTS)
                list(APPEND IMPORTED_DEPENDS ${DEP})
            endif()
        endforeach()
        foreach(DEP ${IMPORTED_DEPENDS})
            get_target_property(CONFIG ${DEP} IMPORTED_CONFIGURATIONS)
            get_target_property(LIB ${DEP} IMPORTED_LOCATION_${CONFIG})
            if(LIB)
                list(APPEND IMPORTED_LIBS ${LIB})
            endif()

            get_property(runtime_files TARGET ${DEP} PROPERTY SIGHT_RUNTIME_FILES)
            if(runtime_files)
                if(NOT LIB)
                    message(FATAL_ERROR "Cannot locate runtime files for ${DEP}: no imported library location")
                endif()
                get_filename_component(library_dir "${LIB}" DIRECTORY)
                foreach(name IN LISTS runtime_files)
                    list(APPEND IMPORTED_RUNTIME_FILES "${library_dir}/${name}")
                endforeach()
            endif()

            get_target_property(RC_DIR ${DEP} SIGHT_MODULE_RC_DIR)
            if(RC_DIR)
                string(REGEX REPLACE "(.*)::.*" "\\1" FOLDER ${DEP})
                list(APPEND IMPORTED_RC_DIRS ${FOLDER},${RC_DIR})
            endif()
        endforeach()

        list(REMOVE_DUPLICATES IMPORTED_RC_DIRS)
        list(REMOVE_DUPLICATES IMPORTED_LIBS)
        list(REMOVE_DUPLICATES IMPORTED_RUNTIME_FILES)

        if(IMPORTED_RC_DIRS OR IMPORTED_LIBS OR IMPORTED_RUNTIME_FILES)
            configure_file(
                ${FWCMAKE_RESOURCE_PATH}/install/install_imported.cmake.in ${APP_BINARY_DIR}/install_imported.cmake
                @ONLY
            )

            # Add an install target that installs imported components
            add_custom_target(
                ${APP}_install_imported ${CMAKE_COMMAND} -P ${APP_BINARY_DIR}/install_imported.cmake
                COMMENT "Install imported targets..."
            )
            add_dependencies(${APP}_install ${APP}_install_imported)
        endif()

        # Add a dependency on each install target of dependencies found in this project
        find_target_dependencies(${APP} "${SIGHT_COMPONENTS}" DEPENDS)
        foreach(DEP ${DEPENDS})
            if(NOT ${DEP} MATCHES "_obj$")
                add_dependencies(${APP}_install ${DEP}_install)
            endif()
        endforeach()

        # Add a fixup target for every app
        if(WIN32)
            list(APPEND DEPENDS ${IMPORTED_DEPENDS})
            list(REMOVE_DUPLICATES DEPENDS)
            add_custom_target(
                ${APP}_install_plugins
                ${CMAKE_COMMAND}
                -DDEPENDS="${DEPENDS}"
                -DQT_PLUGINS_SOURCE_DIR="${Qt6_DIR}/../..$<$<CONFIG:Debug>:/debug>/Qt6/plugins"
                -DPLUGINS_DESTINATION="${CMAKE_INSTALL_BINDIR}/.."
                -DOGRE_PLUGINS_SOURCE_DIR="${OGRE_PLUGIN_DIR}/../..$<$<CONFIG:Debug>:/debug>/plugins"
                -DCMAKE_INSTALL_PREFIX="${CMAKE_INSTALL_PREFIX}"
                -P
                "${FWCMAKE_RESOURCE_PATH}/install/windows/install_plugins.cmake"
                COMMENT "Install plugins..."
            )
            add_dependencies(${APP}_install_plugins ${APP}_install)

            # Used in windows_fixup.cmake.in
            if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
                set(SIGHT_VCPKG_ROOT_DIR "${_VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug")
            else()
                set(SIGHT_VCPKG_ROOT_DIR "${_VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
            endif()
            # Standalone executables are their own launcher
            get_target_property(APP_TYPE ${APP} SIGHT_TARGET_TYPE)
            if("${APP_TYPE}" STREQUAL "EXECUTABLE")
                set(LAUNCHER "$<TARGET_FILE_NAME:${APP}>")
            else()
                set(LAUNCHER "sightrun.exe")
            endif()

            configure_file(
                ${FWCMAKE_RESOURCE_PATH}/install/windows/windows_fixup.cmake.in ${CMAKE_BINARY_DIR}/windows_fixup.cmake
                @ONLY
            )
            add_custom_target(
                ${APP}_fixup
                ${CMAKE_COMMAND}
                -DSIGHT_RUNTIME_DEPENDENCIES_MANIFEST=${CMAKE_BINARY_DIR}/${APP}-runtime-dependencies.tsv
                -DLAUNCHER_PATH=${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/${LAUNCHER}
                -P
                ${CMAKE_BINARY_DIR}/windows_fixup.cmake
                COMMENT "Fixup before packaging..."
            )
            add_dependencies(${APP}_fixup ${APP}_install ${APP}_install_plugins)
        endif()

        # Add a package target for every app
        add_custom_target(
            ${APP}_package ${CMAKE_CPACK_COMMAND} --config ${APP_BINARY_DIR}/CPackConfig.cmake
            COMMENT "Package application ${APP}..."
        )
        add_dependencies(${APP}_package ${APP}_install)
        if(WIN32)
            add_dependencies(${APP}_package ${APP}_fixup)
        endif()

    endforeach()

    get_last_git_tag("")
    get_platform_package_suffix()

    if(UNIX)
        set(CPACK_GENERATOR TZST)
        set(CPACK_SOURCE_GENERATOR TZST)
    else()
        set(CPACK_GENERATOR ZIP)
        set(CPACK_SOURCE_GENERATOR ZIP)
    endif()

    # Whole library packaging
    set(CPACK_OUTPUT_FILE_PREFIX packages)

    # look inside install dir for packaging
    set(CPACK_INSTALLED_DIRECTORIES "${CMAKE_INSTALL_PREFIX};.")

    set(CPACK_PACKAGE_FILE_NAME "sight-${GIT_TAG}-${PLATFORM_SUFFIX}")

    set(CPACK_PACKAGE_VENDOR "${SIGHT_APP_VENDOR}")
    set(CPACK_PACKAGE_NAME "Sight")
    set(CPACK_OUTPUT_CONFIG_FILE "${CMAKE_CURRENT_BINARY_DIR}/CPackConfig.cmake")
    set(CPACK_SOURCE_OUTPUT_CONFIG_FILE "${CMAKE_CURRENT_BINARY_DIR}/CPackSourceConfig.cmake")
    include(CPack)

endfunction()

# Order sight component list, according to build dependency tree
function(order_components SIGHT_UNORDERED_COMPONENTS SIGHT_ORDERED_COMPONENTS)
    set(unordered_components ${SIGHT_UNORDERED_COMPONENTS})
    set(ordered_components)

    while(unordered_components)
        foreach(component ${unordered_components})
            set(resolved TRUE)

            # Find all component dependencies
            find_target_dependencies(${component} "${SIGHT_UNORDERED_COMPONENTS}" dependencies)

            # If we have dependencies, we check if all of them are not already in the ordered list
            if(dependencies)
                foreach(dependency ${dependencies})
                    if(NOT ${dependency} IN_LIST ordered_components AND NOT "${dependency}" MATCHES "_obj$")
                        set(resolved FALSE)
                        break()
                    endif()
                endforeach()
            endif()

            # If all dependencies are already resolved, the component is also resolved
            # Append it to the final list
            if(resolved)
                list(APPEND ordered_components ${component})
                list(REMOVE_ITEM unordered_components ${component})
            endif()
        endforeach()
    endwhile()

    set(SIGHT_ORDERED_COMPONENTS ${ordered_components} PARENT_SCOPE)
endfunction()

# Check if something links against a module
function(sight_forbid_module_link _targets)
    foreach(_target ${_targets})
        message(VERBOSE "Checking if '${_target}' is linked against a module")
        get_target_property(_depends ${_target} LINK_LIBRARIES)
        foreach(_depend ${_depends})
            if(TARGET ${_depend})
                get_target_property(_type ${_depend} SIGHT_TARGET_TYPE)
                if("${_type}" STREQUAL "MODULE")
                    string(APPEND _modules " ${_depend}")
                endif()
            endif()
        endforeach()
        if(_modules)
            message(FATAL_ERROR "${_target} can not link with module(s): ${_modules}")
        endif()
    endforeach()
endfunction()

# Generates ordered component list of current project by order of dependency (no dependency first)
# Print as STATUS ordered list of components.
# Export in PARENT_SCOPE COMPONENTS variable.
function(sight_generate_component_list COMPONENTS)
    get_property(UNORDERED_COMPONENTS GLOBAL PROPERTY ${PROJECT_NAME}_COMPONENTS)

    # Use the ordered list of components
    order_components("${UNORDERED_COMPONENTS}" SIGHT_ORDERED_COMPONENTS)
    message(STATUS "${PROJECT_NAME} component list: ${SIGHT_ORDERED_COMPONENTS}")
    set(COMPONENTS "${SIGHT_ORDERED_COMPONENTS}" PARENT_SCOPE)

    # Check if something links with a module, which is forbidden by design
    get_property(sight_targets GLOBAL PROPERTY sight_targets)
    sight_forbid_module_link("${sight_targets}")

    # Generate batch script to ease the set of PATH in order to launch a Sight application on Windows.
    if(WIN32)
        configure_file(${FWCMAKE_RESOURCE_PATH}/build/windows/sight.env.in ${CMAKE_BINARY_DIR}/bin/sight.env @ONLY)
    endif()
endfunction()

# Utility macro for sight_configure_pch: creates the pch targets and setup optimized debug options if needed
macro(sight_create_pch_target _og)
    set(SIGHT_PCH_HEADERS
        "${FWCMAKE_BUILD_FILES_DIR}/ciso646.hpp"
        <boost/algorithm/string.hpp>
        <boost/foreach.hpp>
        <boost/function_types/function_arity.hpp>
        <boost/function_types/result_type.hpp>
        <boost/graph/named_graph.hpp>
        <boost/lexical_cast.hpp>
        <boost/mpl/accumulate.hpp>
        <boost/mpl/apply.hpp>
        <boost/mpl/back_inserter.hpp>
        <boost/mpl/copy.hpp>
        <boost/mpl/empty.hpp>
        <boost/mpl/eval_if.hpp>
        <boost/mpl/if.hpp>
        <boost/mpl/placeholders.hpp>
        <boost/mpl/push_front.hpp>
        <boost/mpl/transform.hpp>
        <boost/mpl/vector.hpp>
        <boost/multi_index/hashed_index.hpp>
        <boost/multi_index/random_access_index.hpp>
        <boost/multi_index_container.hpp>
        <boost/noncopyable.hpp>
        <boost/preprocessor/cat.hpp>
        <boost/preprocessor/comparison/equal.hpp>
        <boost/preprocessor/comparison/greater_equal.hpp>
        <boost/preprocessor/control/expr_if.hpp>
        <boost/preprocessor/control/if.hpp>
        <boost/preprocessor/facilities/empty.hpp>
        <boost/preprocessor/facilities/expand.hpp>
        <boost/preprocessor/facilities/is_empty_variadic.hpp>
        <boost/preprocessor/facilities/overload.hpp>
        <boost/preprocessor/variadic/elem.hpp>
        <boost/property_tree/ptree.hpp>
        <boost/range/combine.hpp>
        <boost/range/iterator_range_core.hpp>
        <boost/thread/locks.hpp>
        <boost/thread/mutex.hpp>
        <boost/thread/once.hpp>
        <boost/thread/shared_mutex.hpp>
        <boost/tokenizer.hpp>
        <boost/type_traits.hpp>
        <boost/unordered_map.hpp>
        <glm/glm.hpp>
        <algorithm>
        <any>
        <array>
        <cassert>
        <chrono>
        <cmath>
        <csignal>
        <cstdint>
        <cstring>
        <deque>
        <exception>
        <filesystem>
        <functional>
        <future>
        <iostream>
        <iterator>
        <limits>
        <list>
        <map>
        <memory>
        <queue>
        <ranges>
        <regex>
        <set>
        <sstream>
        <string>
        <thread>
        <typeinfo>
        <unordered_map>
        <unordered_set>
        <utility>
        <vector>
    )

    if(${_og})
        set(SIGHT_PCH_NAME "pch_core_og")
    else()
        set(SIGHT_PCH_NAME "pch_core")
    endif()

    add_library(${SIGHT_PCH_NAME} STATIC ${FWCMAKE_BUILD_FILES_DIR}/pch.cpp)

    if(${_og})
        # Set the debug optimized flags the same way it is done in sight_add_target
        if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
            if(UNIX)
                target_compile_options(${SIGHT_PCH_NAME} PRIVATE "-Og")
            elseif(MSVC)
                set_fast_debug_cxx_flags(${SIGHT_PCH_NAME} OFF)
            endif()
        endif()
    else()
        # Ensure we use the same compile flags with the other targets
        if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug" AND MSVC)
            restore_cxx_flags(${SIGHT_PCH_NAME} ${SIGHT_CMAKE_CXX_FLAGS_DEBUG} OFF)
        endif()
    endif()

    target_precompile_headers(${SIGHT_PCH_NAME} PUBLIC ${SIGHT_PCH_HEADERS})

    # Boost
    find_package(
        Boost QUIET
        COMPONENTS date_time iostreams log log_setup
        OPTIONAL_COMPONENTS system
        REQUIRED
    )

    target_link_libraries(${SIGHT_PCH_NAME} PUBLIC Boost::date_time Boost::iostreams Boost::log Boost::log_setup)

    # Glm
    target_link_libraries(${SIGHT_PCH_NAME} PRIVATE "$<$<VERSION_GREATER_EQUAL:glm_VERSION,0.9.9.8>:glm::glm>")
endmacro()

# Enable precompiled headers for the project
macro(sight_configure_pch)
    find_package(glm QUIET REQUIRED)

    if(SIGHT_ENABLE_PCH)
        sight_create_pch_target(FALSE)

        if("${CMAKE_BUILD_TYPE}" STREQUAL "Debug")
            sight_create_pch_target(TRUE)
        endif()
    endif()
endmacro()
