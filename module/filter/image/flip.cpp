/************************************************************************
 *
 * Copyright (C) 2018-2026 IRCAD France
 * Copyright (C) 2018-2019 IHU Strasbourg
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

#include "module/filter/image/flip.hpp"

#define SIGHT_PROFILING_DISABLED
#include <core/profiling.hpp>

#include <compute/image/flip.hpp>

#include <data/helper/medical_image.hpp>

namespace sight::module::filter::image
{

//------------------------------------------------------------------------------

flip::flip() :
    filter(has_signals::signals())
{
    // Initialize the slots
    new_slot(slots::FLIP_AXIS_X, &flip::flip_axis_x, this);
    new_slot(slots::FLIP_AXIS_Y, &flip::flip_axis_y, this);
    new_slot(slots::FLIP_AXIS_Z, &flip::flip_axis_z, this);
}

//------------------------------------------------------------------------------

void flip::configuring()
{
}

//------------------------------------------------------------------------------

void flip::starting()
{
}

//------------------------------------------------------------------------------

void flip::updating()
{
    SIGHT_PROFILE("image flip filter update");

    const auto flip_axes = m_flip_axes;
    m_flip_axes.fill(false);

    auto input  = m_source.lock();
    auto output = m_target.lock();

    SIGHT_THROW_IF("Invalid input image", !input);
    SIGHT_THROW_IF("Invalid output image", !output);

    if(input->num_elements() == 0)
    {
        output->shallow_copy(data::factory::make(output->get_classname()));
        output->async_emit(data::signals::MODIFIED);
        this->async_emit(signals::SUCCEEDED);
        return;
    }

    if(!data::helper::medical_image::check_image_validity(input.get_shared()))
    {
        output->deep_copy(input.get_shared());
    }
    else
    {
        sight::compute::image::flip(*input, *output, flip_axes);
        output->copy_information(input.get_shared());

        // Match the legacy ITK conversion, which initializes missing slice indices to the image center.
        data::helper::medical_image::check_image_slice_index(*output);
    }

    output->async_emit(data::signals::MODIFIED);
    this->async_emit(signals::SUCCEEDED);
}

//------------------------------------------------------------------------------

void flip::stopping()
{
}

//------------------------------------------------------------------------------

void flip::flip_axis_x()
{
    m_flip_axes[0] = true;
    this->updating();
}

//------------------------------------------------------------------------------

void flip::flip_axis_y()
{
    m_flip_axes[1] = true;
    this->updating();
}

//------------------------------------------------------------------------------

void flip::flip_axis_z()
{
    m_flip_axes[2] = true;
    this->updating();
}

//------------------------------------------------------------------------------

service::connections_t flip::auto_connections() const
{
    return {
        {"input.image", data::signals::MODIFIED, service::slots::UPDATE},
        {"input.image", data::image::signals::BUFFER_MODIFIED, service::slots::UPDATE}
    };
}

} // namespace sight::module::filter::image
