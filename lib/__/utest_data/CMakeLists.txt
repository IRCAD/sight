sight_add_target(utest_data TYPE LIBRARY)

target_link_libraries(utest_data PUBLIC core data utest)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
