sight_add_target(app TYPE LIBRARY)

target_link_libraries(app PUBLIC service)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
