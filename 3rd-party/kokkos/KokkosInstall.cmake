# Install a backend's Kokkos package and namespace its exported targets.
function(sight_compute_install_kokkos kokkos_prefix backend)
    install(DIRECTORY "${kokkos_prefix}/" DESTINATION "${CMAKE_INSTALL_LIBDIR}/sight/kokkos/${backend}")

    if(WIN32)
        set(kokkos_shared_runtime_directory "${kokkos_prefix}/${CMAKE_INSTALL_BINDIR}")
    else()
        set(kokkos_shared_runtime_directory "${kokkos_prefix}/${CMAKE_INSTALL_LIBDIR}")
    endif()

    install(
        DIRECTORY "${kokkos_shared_runtime_directory}/"
        DESTINATION "${SIGHT_MODULE_LIB_PREFIX}"
        FILES_MATCHING
        PATTERN "${CMAKE_SHARED_LIBRARY_PREFIX}kokkoscore_${backend}*"
        PATTERN "${CMAKE_SHARED_LIBRARY_PREFIX}kokkoscontainers_${backend}*"
    )

    set(kokkos_namespace_code
        [=[
set(_kokkos_install_prefix "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")
string(
    CONCAT
    _kokkos_package_dir
    "${_kokkos_install_prefix}/@CMAKE_INSTALL_LIBDIR@/sight/kokkos/@backend@/"
    "@CMAKE_INSTALL_LIBDIR@/cmake/Kokkos"
)
file(GLOB _kokkos_target_files "${_kokkos_package_dir}/KokkosTargets*.cmake")
list(APPEND _kokkos_target_files "${_kokkos_package_dir}/KokkosConfigCommon.cmake")
foreach(_kokkos_target_file IN LISTS _kokkos_target_files)
    if(EXISTS "${_kokkos_target_file}")
        file(READ "${_kokkos_target_file}" _kokkos_contents)
        if(NOT _kokkos_contents MATCHES "Kokkos::@backend@::")
            string(
                REPLACE "Kokkos::"
                        "Kokkos::@backend@::"
                        _kokkos_contents
                        "${_kokkos_contents}"
            )
            file(WRITE "${_kokkos_target_file}" "${_kokkos_contents}")
        endif()
    endif()
endforeach()
]=]
    )
    string(CONFIGURE "${kokkos_namespace_code}" kokkos_namespace_code @ONLY)
    install(CODE "${kokkos_namespace_code}")
endfunction()

function(sight_compute_stage_kokkos_runtime target kokkos_prefix backend)
    if(NOT WIN32)
        return()
    endif()

    foreach(kokkos_library IN ITEMS core containers)
        set(kokkos_runtime_library_name
            "${CMAKE_SHARED_LIBRARY_PREFIX}kokkos${kokkos_library}_${backend}${CMAKE_SHARED_LIBRARY_SUFFIX}"
        )
        set(kokkos_runtime_library
            "${kokkos_prefix}/${CMAKE_INSTALL_BINDIR}/${kokkos_runtime_library_name}"
        )
        add_custom_command(
            TARGET ${target}
            POST_BUILD
            COMMAND
                "${CMAKE_COMMAND}" -E copy_if_different "${kokkos_runtime_library}"
                "$<TARGET_FILE_DIR:${target}>"
            VERBATIM
        )
    endforeach()
endfunction()

function(sight_compute_install_kokkos_backends_config)
    configure_file(
        "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/KokkosBackendsConfig.cmake.in"
        "${CMAKE_CURRENT_BINARY_DIR}/KokkosBackendsConfig.cmake" @ONLY
    )
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/KokkosBackendsConfig.cmake"
            DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/KokkosBackends"
            COMPONENT dev
    )
endfunction()
