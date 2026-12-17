# Force-include the Boost interlocked workaround for Windows HIP sources.
function(sight_compute_apply_hip_boost_compatibility target)
    if(WIN32)
        target_compile_options(
            "${target}"
            PRIVATE "$<$<COMPILE_LANGUAGE:HIP>:/FI${CMAKE_CURRENT_FUNCTION_LIST_DIR}/boost_interlocked_hip_compat.hpp>"
        )
    endif()
endfunction()
