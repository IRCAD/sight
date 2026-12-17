sight_add_target(io_session TYPE LIBRARY OBJECT_LIBRARY ON)

if(MSVC)
    target_link_libraries(${SIGHT_TARGET}_obj PRIVATE NIFTI::niftiio NIFTI::nifti2)
else()
    # NIFTI official cmake configuration files from Debian/Ubuntu are broken: they reference the wrong path
    # "/usr/lib/XXX" instead of "/usr/lib/x86_64-linux-gnu/XXX", making cmake to fail at the configuration stage.
    # To workaround that, we link the library manually on that platform.
    # This should be removed once the cmake files are fixed.
    # No nifti2: it exports the nifti1 symbols with NIfTI-2 structures and breaks the ITK NIfTI reader when loaded first
    target_link_libraries(${SIGHT_TARGET}_obj PRIVATE -lniftiio -lznz)
    target_include_directories(${SIGHT_TARGET}_obj PRIVATE SYSTEM /usr/include/nifti)
endif()

target_link_libraries(${SIGHT_TARGET}_obj PUBLIC io io_zip io_dicom)
target_link_libraries(${SIGHT_TARGET} PUBLIC io io_zip io_dicom)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
