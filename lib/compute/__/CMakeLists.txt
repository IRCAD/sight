sight_add_target(compute TYPE LIBRARY)

install(FILES cmake/register.cmake cmake/kernel_test.cpp.in DESTINATION "${FWCONFIG_PACKAGE_LOCATION}/compute"
        COMPONENT dev
)

# Backend and kernel registry management does not depend on image operations or Kokkos.
target_link_libraries(compute PUBLIC core)
target_link_libraries(compute PRIVATE ${CMAKE_DL_LIBS})

if(SIGHT_BUILD_TESTS)
    add_subdirectory(test/ut)
endif()
