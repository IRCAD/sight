sight_add_target(module_io_vtk TYPE MODULE)

find_package(VTK QUIET COMPONENTS vtkIOImport REQUIRED)

target_link_libraries(module_io_vtk PUBLIC VTK::IOImport)

add_dependencies(module_io_vtk data module_service)

target_link_libraries(module_io_vtk PUBLIC core data io ui service io_vtk)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
