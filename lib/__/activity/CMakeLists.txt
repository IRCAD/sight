sight_add_target(activity TYPE LIBRARY)

target_link_libraries(activity PUBLIC core data service)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
