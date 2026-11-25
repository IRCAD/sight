sight_add_target(compute_ut TYPE TEST)

target_link_libraries(${SIGHT_TARGET} PUBLIC compute core)

add_dependencies(compute_ut module_compute)
