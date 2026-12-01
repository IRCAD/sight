sight_add_target(module_io_itk TYPE MODULE)

target_link_libraries(module_io_itk PUBLIC core data ui io_itk service io)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
