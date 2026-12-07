sight_add_target(compute_ut TYPE TEST)

target_link_libraries(${SIGHT_TARGET} PUBLIC compute compute_image core service utest)

add_dependencies(compute_ut module_compute module_filter_image)
