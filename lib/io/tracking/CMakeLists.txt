sight_add_target(io_tracking TYPE LIBRARY)

target_link_libraries(io_tracking PUBLIC service)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
