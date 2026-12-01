sight_add_target(service TYPE LIBRARY)

target_link_libraries(service PUBLIC core data)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
