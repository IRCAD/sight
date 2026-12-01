sight_add_target(io_vtk TYPE LIBRARY)

target_link_libraries(
    io_vtk
    PUBLIC VTK::FiltersGeometry
           VTK::FiltersModeling
           VTK::IOExport
           VTK::IOGeometry
           VTK::IOImage
           VTK::IOLegacy
           VTK::IOPLY
           VTK::IOXML
           VTK::RenderingFreeType
           VTK::RenderingOpenGL2
)

target_link_libraries(io_vtk PUBLIC core data io geometry_data)

if(BUILD_TESTING)
    add_subdirectory(test/ut)
endif(BUILD_TESTING)
