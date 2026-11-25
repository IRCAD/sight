# Resolve the shared architecture name and oneAPI device target, rejecting unsupported settings.
function(sight_compute_resolve_sycl_architecture architecture output_architecture output_device)
    if(NOT architecture)
        set(architecture INTEL_GEN)
    endif()

    set(sycl_architecture_map
        INTEL_GEN9=gen9
        INTEL_GEN11=gen11
        INTEL_GEN12LP=gen12lp
        INTEL_DG1=dg1
        INTEL_DG2=dg2
        INTEL_XEHP=12.50.4
        INTEL_PVC=12.60.7
    )
    set(architecture_supported FALSE)
    set(device "")
    foreach(mapping IN LISTS sycl_architecture_map)
        string(REPLACE "=" ";" mapping_fields "${mapping}")
        list(GET mapping_fields 0 supported_architecture)
        if(architecture STREQUAL supported_architecture)
            list(GET mapping_fields 1 device)
            set(architecture_supported TRUE)
            break()
        endif()
    endforeach()

    if(NOT architecture STREQUAL "INTEL_GEN" AND NOT architecture_supported)
        message(FATAL_ERROR "[module/compute] Unsupported SYCL architecture "
                            "in SIGHT_COMPUTE_SYCL_KOKKOS_ARCH: ${architecture}"
        )
    endif()

    set(${output_architecture} "${architecture}" PARENT_SCOPE)
    set(${output_device} "${device}" PARENT_SCOPE)
endfunction()
