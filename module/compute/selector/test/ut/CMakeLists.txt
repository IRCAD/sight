sight_add_target(module_compute_selector_ut TYPE TEST)

add_dependencies(module_compute_selector_ut module_compute_selector module_compute_cpu)

target_link_libraries(${SIGHT_TARGET} PUBLIC compute core data service utest)
