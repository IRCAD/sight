/************************************************************************
 *
 * Copyright (C) 2009-2026 IRCAD France
 * Copyright (C) 2012-2019 IHU Strasbourg
 *
 * This file is part of Sight.
 *
 * Sight is free software: you can redistribute it and/or modify it under
 * the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Sight is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with Sight. If not, see <https://www.gnu.org/licenses/>.
 *
 ***********************************************************************/

#pragma once

#include <core/com/slot.hpp>

#include <data/image_series.hpp>
#include <data/matrix4.hpp>
#include <data/point_list.hpp>

#include <service/registerer.hpp>

#include <vtkPoints.h>

namespace sight::module::filter::point
{

/**
 * @brief   Registers a point list against a reference point list. Each point in the list to register is matched
 *          with a point in the reference list according to their order or to their labels if they have any.
 *          The output is a transformation matrix.
 * @section Signals Signals
 * - \b error_computed(double): emitted when registration error is computed.
 * @section Slots Slots
 * - \b changeMode(std::string): called when registration mode is changed.
 * - \b compute_registration(core::clock::type timestamp): computes the registration.
 * Three modes are available : RIGID, SIMILARITY or AFFINE
 * @section XML XML Configuration
 * @code{.xml}
       <service uid="..." type="sight::module::filter::point::point_list_registration">
           <inout key="registeredPL" uid="..." />
           <inout key="referencePL" uid="..." />
           <inout key="output" uid="..." />
           <config mode="similarity" />
       </service>
   @endcode
 * @subsection In-Out In-Out
 * - \b registeredPL [sight::data::point_list]: List containing the points to register.
 * - \b referencePL [sight::data::point_list]: List containing the reference points to match with the points to
 * register.
 * - \b output [sight::data::matrix4]: Transformation matrix between the source and target points.
 *
 * @subsection Configuration Configuration
 * - \b mode (optional, values=rigid|similarity|affine, default=rigid): registration mode.
 * - \b group (optional, default="Registration"): fiducial group used with the image inputs.
 *
 * @subsection Input Input
 * - \b reference_image [sight::data::image_series] (optional): reference image containing point fiducials.
 * - \b registered_image [sight::data::image_series] (optional): moving image containing point fiducials.
 * When both images are supplied, their group points are matched by identifier instead of using point lists.
 *
 */
class point_list_registration : public service::registerer
{
public:

    struct signals
    {
        using error_computed_t = core::com::signal<void (double)>;
        static inline const signal_key_t ERROR_COMPUTED = "error_computed";
    };

    struct slots
    {
        static inline const slot_key_t CHANGE_MODE = "changeMode";
    };

    SIGHT_DECLARE_SERVICE(point_list_registration, service::registerer);

    point_list_registration();

    ~point_list_registration() override;

protected:

    /// Register a point list slot
    void compute_registration(core::clock::type _timestamp) override;

    /// Registration Mode (default: RIGID)
    enum registration_mode_t : std::uint8_t
    {
        rigid,      /*!< rigid mode of VTK registration */
        similarity, /*!< similarity mode of VTK registration */
        affine      /*!< affine mode of VTK registration */
    };

    /// Configures the service
    void configuring() override;

    /// Do nothing
    void starting() override;

    /// Do nothing
    void stopping() override;

    /// Perform the registration
    void updating() override;

private:

    void register_points(vtkPoints* _source_pts, vtkPoints* _target_pts);

    ///SLOT: changeMode
    void change_mode(std::string _value);

    /// Key source point list
    std::string m_registered_points_key;

    /// Key dest point list
    std::string m_reference_points_key;

    /// Key for computed registration matrix
    std::string m_matrix_key;

    ///Registration Mode
    registration_mode_t m_registration_mode {rigid};

    std::string m_group {"Registration"};
    sight::data::ptr<sight::data::image_series, sight::data::access::in> m_reference_image {
        this, "reference_image", true
    };
    sight::data::ptr<sight::data::image_series, sight::data::access::in> m_registered_image {
        this, "registered_image", true
    };
    sight::data::ptr<sight::data::point_list, sight::data::access::inout> m_registered_pl {this, "registeredPL", true};
    sight::data::ptr<sight::data::point_list, sight::data::access::inout> m_reference_pl {this, "referencePL", true};
    sight::data::ptr<sight::data::matrix4, sight::data::access::inout> m_output {this, "output"};
};

} // namespace sight::module::filter::point
