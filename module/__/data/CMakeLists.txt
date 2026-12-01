sight_add_target(module_data TYPE MODULE)

target_link_libraries(module_data PUBLIC core data service)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
