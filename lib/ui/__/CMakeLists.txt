sight_add_target(ui TYPE LIBRARY)

target_link_libraries(ui PUBLIC activity core data service io_zip)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
