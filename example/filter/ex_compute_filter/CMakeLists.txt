sight_add_target(ex_compute_filter TYPE APP)

add_dependencies(
    ex_compute_filter
    data
    module_app
    module_compute_selector
    module_data
    module_filter_image # Provides services to manipulates images, here to perform thresholding
    module_io_vtk
    module_service
    module_ui
    module_ui_qt
    module_viz_sample
    sightrun
)

# Allow dark theme via module_ui_qt
module_param(
    module_ui_qt PARAM_LIST resource stylesheet PARAM_VALUES sight::module::ui::qt/flatdark.rcc
                                                             sight::module::ui::qt/flatdark.qss
)

# Main application's configuration to launch
module_param(module_app PARAM_LIST config PARAM_VALUES ex_compute_filter)
