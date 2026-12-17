# Replace a string occurrence by another in CMAKE_<LANG>_FLAGS
macro(replace_flags BEFORE AFTER)
    # Replace
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_INIT "${CMAKE_CXX_FLAGS_INIT}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_RELEASE_INIT "${CMAKE_CXX_FLAGS_RELEASE_INIT}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_DEBUG_INIT "${CMAKE_CXX_FLAGS_DEBUG_INIT}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT
                         "${CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT}"
    )
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_CXX_FLAGS_MINSIZEREL_INIT "${CMAKE_CXX_FLAGS_MINSIZEREL_INIT}")

    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_RELEASE_INIT "${CMAKE_C_FLAGS_RELEASE_INIT}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_DEBUG_INIT "${CMAKE_C_FLAGS_DEBUG_INIT}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_RELWITHDEBINFO_INIT
                         "${CMAKE_C_FLAGS_RELWITHDEBINFO_INIT}"
    )
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL}")
    string(REGEX REPLACE "${BEFORE}" "${AFTER}" CMAKE_C_FLAGS_MINSIZEREL_INIT "${CMAKE_C_FLAGS_MINSIZEREL_INIT}")

    # Strip
    string(STRIP "${CMAKE_CXX_FLAGS}" CMAKE_CXX_FLAGS)
    string(STRIP "${CMAKE_CXX_FLAGS_INIT}" CMAKE_CXX_FLAGS_INIT)
    string(STRIP "${CMAKE_CXX_FLAGS_RELEASE}" CMAKE_CXX_FLAGS_RELEASE)
    string(STRIP "${CMAKE_CXX_FLAGS_RELEASE_INIT}" CMAKE_CXX_FLAGS_RELEASE_INIT)
    string(STRIP "${CMAKE_CXX_FLAGS_DEBUG}" CMAKE_CXX_FLAGS_DEBUG)
    string(STRIP "${CMAKE_CXX_FLAGS_DEBUG_INIT}" CMAKE_CXX_FLAGS_DEBUG_INIT)
    string(STRIP "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}" CMAKE_CXX_FLAGS_RELWITHDEBINFO)
    string(STRIP "${CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT}" CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT)
    string(STRIP "${CMAKE_CXX_FLAGS_MINSIZEREL}" CMAKE_CXX_FLAGS_MINSIZEREL)
    string(STRIP "${CMAKE_CXX_FLAGS_MINSIZEREL_INIT}" CMAKE_CXX_FLAGS_MINSIZEREL_INIT)

    string(STRIP "${CMAKE_C_FLAGS}" CMAKE_C_FLAGS)
    string(STRIP "${CMAKE_C_FLAGS_INIT}" CMAKE_C_FLAGS_INIT)
    string(STRIP "${CMAKE_C_FLAGS_RELEASE}" CMAKE_C_FLAGS_RELEASE)
    string(STRIP "${CMAKE_C_FLAGS_RELEASE_INIT}" CMAKE_C_FLAGS_RELEASE_INIT)
    string(STRIP "${CMAKE_C_FLAGS_DEBUG}" CMAKE_C_FLAGS_DEBUG)
    string(STRIP "${CMAKE_C_FLAGS_DEBUG_INIT}" CMAKE_C_FLAGS_DEBUG_INIT)
    string(STRIP "${CMAKE_C_FLAGS_RELWITHDEBINFO}" CMAKE_C_FLAGS_RELWITHDEBINFO)
    string(STRIP "${CMAKE_C_FLAGS_RELWITHDEBINFO_INIT}" CMAKE_C_FLAGS_RELWITHDEBINFO_INIT)
    string(STRIP "${CMAKE_C_FLAGS_MINSIZEREL}" CMAKE_C_FLAGS_MINSIZEREL)
    string(STRIP "${CMAKE_C_FLAGS_MINSIZEREL_INIT}" CMAKE_C_FLAGS_MINSIZEREL_INIT)

    # Save back
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_INIT "${CMAKE_CXX_FLAGS_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_RELEASE_INIT "${CMAKE_CXX_FLAGS_RELEASE_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_DEBUG_INIT "${CMAKE_CXX_FLAGS_DEBUG_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT "${CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL}" CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_MINSIZEREL_INIT "${CMAKE_CXX_FLAGS_MINSIZEREL_INIT}" CACHE STRING "" FORCE)

    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_INIT "${CMAKE_C_FLAGS_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_RELEASE "${CMAKE_C_FLAGS_RELEASE}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_RELEASE_INIT "${CMAKE_C_FLAGS_RELEASE_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_DEBUG_INIT "${CMAKE_C_FLAGS_DEBUG_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_RELWITHDEBINFO "${CMAKE_C_FLAGS_RELWITHDEBINFO}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_RELWITHDEBINFO_INIT "${CMAKE_C_FLAGS_RELWITHDEBINFO_INIT}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_MINSIZEREL "${CMAKE_C_FLAGS_MINSIZEREL}" CACHE STRING "" FORCE)
    set(CMAKE_C_FLAGS_MINSIZEREL_INIT "${CMAKE_C_FLAGS_MINSIZEREL_INIT}" CACHE STRING "" FORCE)
endmacro()

#
# CMake flags configuration
#

# C/C++ standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_CUDA_STANDARD 20)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)

# C++ visibility
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN 1)

# Use /Z7 (embedded) debug information
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>" CACHE STRING "Z7 forced" FORCE)

#
# Definitions
#

# Add a global compile definition to help strip __FILE__ to show a relative file path
add_compile_definitions("SIGHT_SOURCE_DIR=\"${CMAKE_SOURCE_DIR}\"")

# Add Debug global definition
add_compile_definitions("$<$<CONFIG:Debug>:DEBUG;_DEBUG>")
add_compile_definitions("$<$<CONFIG:MinSizeRel,Release,RelWithDebInfo>:NDEBUG>")

# Add a global definition to silence a windows warning when using boost, saying _WIN32_WINNT is not defined.
# Beware this must match the value used to compile BOOST, otherwise libraries that uses Boost::Log will NOT link.
add_compile_definitions("$<$<CXX_COMPILER_ID:MSVC>:_WIN32_WINNT=0x0A00>")

# Avoid conflicts with std::min / std::max when including windows.h
add_compile_definitions("$<$<CXX_COMPILER_ID:MSVC>:NOMINMAX>")

# Suppress MSVC specific warnings
add_compile_definitions("$<$<CXX_COMPILER_ID:MSVC>:_ENABLE_EXTENDED_ALIGNED_STORAGE>")

#
# Options: Warnings
#

# Warning level
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/W4>")
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-W4>")

# The clang-cl frontend interprets a bare -Wall as -Weverything.
set(wall_option -Wall)
if(CMAKE_HIP_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    set(wall_option "$<IF:$<COMPILE_LANGUAGE:HIP>,/clang:-Wall,-Wall>")
endif()
add_compile_options("$<$<CXX_COMPILER_ID:GNU,Clang>:${wall_option};-Wextra;-Wconversion>")

# Disable "undefined-var-template" for Clang, because it only helps to diagnose early linking errors when some
# specialized template are defined in another translation unit, and the "fix" would imply a lot of boilerplate code to
# declare the missing definitions as "extern". Because, in case of wrong code or bad linking, linking errors will anyway
# occur, the internet consensus about this, is to disable it, to avoid boilerplate code and to have the same behavior as
# GCC or MSVC.
add_compile_options("$<$<CXX_COMPILER_ID:Clang>:-Wno-undefined-var-template>")

#
# Options: Debug
#

# Add better default for debugging to have a better debugging experience
# Don't do it if we use clang-tidy, because "-gmodules" will make clang-tidy crash
# -ggdb3: allows macro expansion and other useful things
# -gmodules: (Clang) faster debugging information generation
# -ggnu-pubnames: generates data to ease gdb indexing by the linker
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<CONFIG:Debug>>:-ggdb3;-ggnu-pubnames>")

# Compress debug symbols for RelWithDebInfo
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<CONFIG:RelWithDebInfo>>:-ggdb;-gz>")

# -gmodules allows faster debugging but is problematic for clang-tidy-14
if(NOT CMAKE_EXPORT_COMPILE_COMMANDS AND NOT SIGHT_ENABLE_CLANG_TIDY)
    add_compile_options("$<$<AND:$<COMPILE_LANG_AND_ID:CXX,Clang>,$<CONFIG:RelWithDebInfo,Debug>>:-gmodules>")
    add_compile_options("$<$<AND:$<COMPILE_LANG_AND_ID:C,Clang>,$<CONFIG:RelWithDebInfo,Debug>>:-gmodules>")
endif()

# Needed to debug STL classes with Clang
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:Clang>,$<COMPILE_LANGUAGE:C,CXX>>:-fno-limit-debug-info>")

#
# Options: Sanitizer
#

set(SIGHT_SANITIZE "none" CACHE STRING "Enable sanitizer, options could be: node (default), address, thread, ...")
mark_as_advanced(SIGHT_SANITIZE)

if(MSVC)
    set_property(CACHE SIGHT_SANITIZE PROPERTY STRINGS "none;address;")
else()
    set_property(CACHE SIGHT_SANITIZE PROPERTY STRINGS "none;address;leak;undefined;thread;address,leak,undefined;")
endif()

if(NOT "${SIGHT_SANITIZE}" STREQUAL "" AND NOT "${SIGHT_SANITIZE}" STREQUAL "none")
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:-fsanitize=${SIGHT_SANITIZE}>")
    add_link_options("$<$<COMPILE_LANGUAGE:C,CXX>:-fsanitize=${SIGHT_SANITIZE}>")
endif()

#
# Options: Architecture
#

if(MSVC)
    set(SIGHT_ARCH "AVX2" CACHE STRING "'/arch' flag: 'AVX' or 'AVX2' (default)")
else()
    set(SIGHT_ARCH "x86-64-v3" CACHE STRING "'-march' flag: 'native', 'x86-64-v2' or 'x86-64-v3' (default)")
endif()

add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/arch:${SIGHT_ARCH};/favor:blend>")
add_compile_options(
    "$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-arch:${SIGHT_ARCH} -favor:blend>"
)
add_compile_options(
    "$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<COMPILE_LANGUAGE:C,CXX>>:-march=${SIGHT_ARCH};-mtune=generic>"
)

# Floating point configuration
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/fp:precise;/Qfast_transcendentals>")
add_compile_options(
    "$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-fp:precise;-Qfast_transcendentals>"
)
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<COMPILE_LANGUAGE:C,CXX>>:-mfpmath=sse>")

#
# Options: features, workarounds
#

# On MSVC, we also use absolute path for __FILE__ macro (/FC), otherwise paths in log are not stripped.
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/FC>")
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-FC>")

# Force "big" object generation, otherwise some files won't compile
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/bigobj>")
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-bigobj>")

# Basically needed for DCMTK
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/Zc:__cplusplus>")
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-Zc:__cplusplus>")

# Add support for __VA_OPT__
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/Zc:preprocessor>")
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-Zc:preprocessor>")

# AES support is enabled with pragmas on GCC, Clang needs the explicit CLI flag
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:Clang>,$<COMPILE_LANGUAGE:C,CXX>>:-maes>")

# OpenMP
find_package(OpenMP QUIET REQUIRED)

if(OPENMP_CXX_FOUND)
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:${OpenMP_CXX_FLAGS}>")
endif()

#
# Linking
#

# -fuse-ld=lld is a lot faster than the default linker and allows --gdb-index
# GCC keeps the default linker: gold is gone, and with lld gdb spends 35 s reading the GCC macro debug info
add_link_options("$<$<CXX_COMPILER_ID:Clang>:-fuse-ld=lld>")

# -Wl,--gdb-index pass the --gdb-index option to the linker to generate indexes that will speedup gdb start
add_link_options("$<$<AND:$<CXX_COMPILER_ID:Clang>,$<CONFIG:Debug>>:-Wl,--gdb-index>")

# General linker optimization
add_link_options(
    "$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:-Wl,--as-needed>"
    "$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:-Wl,--sort-common>"
    "$<$<AND:$<CXX_COMPILER_ID:GNU,Clang>,$<CONFIG:Release,RelWithDebInfo,MinSizeRel>>:-Wl,-O2>"
)

# Coverage (only supported for GCC and Clang)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    option(SIGHT_ENABLE_COVERAGE "Enable coverage information generation" OFF)
    mark_as_advanced(SIGHT_ENABLE_COVERAGE)
endif()

if(NOT TARGET coverage)
    if(SIGHT_ENABLE_COVERAGE)
        if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
            if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
                message(FATAL_ERROR "Clang coverage requires Linux.")
            endif()

            string(REGEX MATCH "^[0-9]+" llvm_version "${CMAKE_CXX_COMPILER_VERSION}")
            find_program(SIGHT_LLVM_PROFDATA NAMES llvm-profdata-${llvm_version} llvm-profdata REQUIRED)
            find_program(SIGHT_LLVM_COV NAMES llvm-cov-${llvm_version} llvm-cov REQUIRED)
            find_program(SIGHT_LCOV_COBERTURA NAMES lcov_cobertura REQUIRED)
            mark_as_advanced(SIGHT_LLVM_PROFDATA SIGHT_LLVM_COV SIGHT_LCOV_COBERTURA)
            unset(llvm_version)

            # Use one profile per process and instrumented binary, including loaded modules.
            set(coverage_profiles "${CMAKE_BINARY_DIR}/coverage-profiles")
            add_compile_options(
                "$<$<COMPILE_LANG_AND_ID:C,Clang>:-fprofile-instr-generate=${coverage_profiles}/%p-%m.profraw>"
                "$<$<COMPILE_LANG_AND_ID:CXX,Clang>:-fprofile-instr-generate=${coverage_profiles}/%p-%m.profraw>"
                "$<$<COMPILE_LANG_AND_ID:C,Clang>:-fcoverage-mapping;-fprofile-update=atomic>"
                "$<$<COMPILE_LANG_AND_ID:CXX,Clang>:-fcoverage-mapping;-fprofile-update=atomic>"
            )
            add_link_options(
                "$<$<LINK_LANG_AND_ID:C,Clang>:-fprofile-instr-generate>"
                "$<$<LINK_LANG_AND_ID:CXX,Clang>:-fprofile-instr-generate>"
            )
            add_custom_target(
                coverage
                COMMAND
                    sh "${CMAKE_CURRENT_LIST_DIR}/coverage_llvm.sh" "${coverage_profiles}" "${SIGHT_LLVM_PROFDATA}"
                    "${SIGHT_LLVM_COV}" "${SIGHT_LCOV_COBERTURA}" "${CMAKE_OBJDUMP}"
                    "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}" "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}"
                    "${CMAKE_SOURCE_DIR}"
                WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
                COMMENT "Generating coverage reports..."
                VERBATIM
            )
            unset(coverage_profiles)
        elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
            add_compile_options("$<$<COMPILE_LANG_AND_ID:C,GNU>:--coverage>")
            add_compile_options("$<$<COMPILE_LANG_AND_ID:CXX,GNU>:--coverage>")
            add_link_options("$<$<LINK_LANG_AND_ID:C,GNU>:--coverage>")
            add_link_options("$<$<LINK_LANG_AND_ID:CXX,GNU>:--coverage>")
            link_libraries(gcov)

            string(
                CONCAT coverage_script
                       "summary=$(gcovr -j \"\${LINUX_PARALLEL_BUILDS:-1}\" -r .. "
                       # --merge-lines: gcovr >= 8.4 counts each template instance separately
                       "--merge-lines --filter ../lib --filter ../module --exclude '.*test.*' "
                       "--html --html-details coverage/index.html --html-theme github.dark-blue "
                       "--xml coverage/cobertura-coverage.xml --print-summary --exclude-noncode-lines "
                       # Suspicious hits are sometimes generated from big multithreaded tests.
                       "--gcov-ignore-parse-errors=suspicious_hits.warn .) || exit $?; "
                       [=[printf '%s\n' "$summary" | grep '^lines:']=]
                       [=[| sed -sE 's/.* \((.*) out of (.*)\)/\1\/\2/']=]
                       "| xargs -i echo 'scale=4;a={}*100;scale=2;a/1'"
                       "| bc"
                       "| xargs -i echo 'lines: {}%'"
            )
            add_custom_target(
                coverage
                COMMAND mkdir -p coverage
                COMMAND sh -c "${coverage_script}"
                COMMENT "Generating coverage reports..."
                VERBATIM
            )
            unset(coverage_script)
        endif()
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        add_custom_target(
            coverage
            COMMAND
                echo "This build directory isn\\'t configured with coverage instrumentation. Please configure it with"
                "SIGHT_ENABLE_COVERAGE=ON to be able to generate coverage reports." >&2
            COMMAND false
            COMMENT "Generating coverage reports..."
        )
    endif()
endif()

# MSVC need special treatment
if(MSVC)
    # Remove Command-Line Warning D9025
    replace_flags("/W[0-4]" "")

    # CMAKE_MSVC_DEBUG_INFORMATION_FORMAT doesn't always work
    replace_flags("/Z[iI]" "/Z7")

    # Force source file encoding to UTF-8 to ignore changes from dependencies like Qt6, which may break PCH or CCache
    add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C,CXX>>:/utf-8>")
    add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CUDA>>:-Xcompiler=-utf-8>")

    # On MSVC, we want different optimizations depending on the target
    # CMake does allow us to override CXX_FLAGS, so we reset them here and
    # restore them later, modified or not, in restore_cxx_flags()
    set(SIGHT_CMAKE_CXX_FLAGS_DEBUG ${CMAKE_CXX_FLAGS_DEBUG_INIT} CACHE STRING "" FORCE)
    set(CMAKE_CXX_FLAGS_DEBUG "" CACHE STRING "" FORCE)
endif()

# CUDA specific options: Use the Sight customized CXX/C flags, not the CMAKE default
# NVCC flags:
# --expt-relaxed-constexpr: allow usage of __host__ constexpr functions device side.
set(CMAKE_CUDA_FLAGS "--expt-relaxed-constexpr -Xcompiler=\"${CMAKE_CXX_FLAGS}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_INIT "--expt-relaxed-constexpr -Xcompiler=\"${CMAKE_CXX_FLAGS_INIT}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_MINSIZEREL "-Xcompiler=\"${CMAKE_CXX_FLAGS_MINSIZEREL}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_MINSIZEREL_INIT "-Xcompiler=\"${CMAKE_CXX_FLAGS_MINSIZEREL_INIT}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_RELWITHDEBINFO "-Xcompiler=\"${CMAKE_CXX_FLAGS_RELWITHDEBINFO}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_RELWITHDEBINFO_INIT "-Xcompiler=\"${CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_RELEASE "-Xcompiler=\"${CMAKE_CXX_FLAGS_RELEASE}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_RELEASE_INIT "-Xcompiler=\"${CMAKE_CXX_FLAGS_RELEASE_INIT}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_DEBUG "-Xcompiler=\"${CMAKE_CXX_FLAGS_DEBUG}\"" CACHE STRING "" FORCE)
set(CMAKE_CUDA_FLAGS_DEBUG_INIT "-Xcompiler=\"${CMAKE_CXX_FLAGS_DEBUG_INIT}\"" CACHE STRING "" FORCE)

# Restore default compiler flags
function(restore_cxx_flags SIGHT_TARGET CXX_FLAGS OBJECT_LIBRARY)
    string(STRIP "${CXX_FLAGS}" SIGHT_CXX_FLAGS)
    set(SIGHT_CUDA_FLAGS "$<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=${SIGHT_CXX_FLAGS}>")

    string(REGEX REPLACE "[ ]+" ";" SIGHT_CXX_FLAGS ${SIGHT_CXX_FLAGS})
    set(SIGHT_CXX_FLAGS "$<$<COMPILE_LANGUAGE:C,CXX>:${SIGHT_CXX_FLAGS}>")

    get_target_property(TARGET_TYPE ${SIGHT_TARGET} TYPE)

    # Skip libraries without code
    # FIXME: linker language is not know at this point
    if(NOT "${TARGET_TYPE}" STREQUAL "INTERFACE_LIBRARY")

        target_compile_options(${SIGHT_TARGET} PRIVATE ${SIGHT_CXX_FLAGS})
        target_compile_options(${SIGHT_TARGET} PRIVATE ${SIGHT_CUDA_FLAGS})

        if(OBJECT_LIBRARY)
            target_compile_options(${SIGHT_TARGET}_obj PRIVATE ${SIGHT_CXX_FLAGS})
            target_compile_options(${SIGHT_TARGET}_obj PRIVATE ${SIGHT_CUDA_FLAGS})

            if(TARGET ${SIGHT_TARGET}_obj_PCH_OBJ)
                target_compile_options(${SIGHT_TARGET}_obj_PCH_OBJ PRIVATE ${SIGHT_CXX_FLAGS})
                target_compile_options(${SIGHT_TARGET}_obj_PCH_OBJ PRIVATE ${SIGHT_CUDA_FLAGS})
            endif()
        elseif(TARGET ${SIGHT_TARGET}_PCH_OBJ)
            target_compile_options(${SIGHT_TARGET}_PCH_OBJ PRIVATE ${SIGHT_CXX_FLAGS})
            target_compile_options(${SIGHT_TARGET}_PCH_OBJ PRIVATE ${SIGHT_CUDA_FLAGS})
        endif()
    endif()
endfunction()

# Enable "fast" debug flags
function(set_fast_debug_cxx_flags SIGHT_TARGET OBJECT_LIBRARY)

    # /RTC[1csu] is incompatible with optimization
    string(REGEX REPLACE "/RTC[1csu]+" "" SIGHT_CXX_FLAGS ${SIGHT_CMAKE_CXX_FLAGS_DEBUG})

    # Avoid errors and command-line Warning D9025
    string(REGEX REPLACE "/Ob[012]" "" SIGHT_CXX_FLAGS ${SIGHT_CXX_FLAGS})
    string(REGEX REPLACE "/O[x12d]" "" SIGHT_CXX_FLAGS ${SIGHT_CXX_FLAGS})

    # Remove duplicated space
    string(REGEX REPLACE "[ ]+" " " SIGHT_CXX_FLAGS ${SIGHT_CXX_FLAGS})
    string(STRIP "${SIGHT_CXX_FLAGS}" SIGHT_CXX_FLAGS)

    set(SIGHT_CXX_FLAGS "${SIGHT_CXX_FLAGS} /Ob1 /Ox /Oy-")

    restore_cxx_flags(${SIGHT_TARGET} ${SIGHT_CXX_FLAGS} ${OBJECT_LIBRARY})
endfunction()
