sight_add_target(filter_vision TYPE LIBRARY)

find_package(OpenCV QUIET REQUIRED COMPONENTS opencv_ml opencv_imgproc)

target_link_libraries(filter_vision PUBLIC opencv_ml opencv_imgproc)

target_link_libraries(filter_vision PUBLIC core)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
