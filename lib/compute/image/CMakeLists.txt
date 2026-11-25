sight_add_target(compute_image TYPE LIBRARY)

target_link_libraries(compute_image PUBLIC compute data)

include("${CMAKE_SOURCE_DIR}/lib/compute/__/cmake/register.cmake")
# The compute module consumes this inventory to generate backend registrations and operation metadata.
sight_compute_register_operation(sight::compute::image::threshold)
sight_compute_register_operation(sight::compute::image::flip FLOAT64)

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif()
