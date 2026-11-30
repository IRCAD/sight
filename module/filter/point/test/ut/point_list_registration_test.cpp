/************************************************************************
 *
 * Copyright (C) 2025-2026 IRCAD France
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

#include <data/image_series.hpp>
#include <data/matrix4.hpp>

#include <service/op.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>

namespace
{

class context
{
public:

    context()
    {
        srv = sight::service::add("sight::module::filter::point::point_list_registration");
        srv->set_inout(matrix, "output");
    }

    ~context()
    {
        if(srv->started())
        {
            srv->stop().get();
        }

        sight::service::remove(srv);
    }

    //------------------------------------------------------------------------------

    void start()
    {
        srv->configure();
        srv->start().get();
    }

    sight::service::base::sptr srv;
    sight::data::matrix4::sptr matrix {std::make_shared<sight::data::matrix4>()};
};

} // namespace

//------------------------------------------------------------------------------

static sight::data::image_series::sptr image(bool _moving)
{
    auto result    = std::make_shared<sight::data::image_series>();
    auto fiducials = result->get_fiducials();
    fiducials->add_group("Registration", {1.F, 1.F, 1.F, 1.F}, 3.F);
    const std::array<std::array<double, 3>, 4> points {{{0., 0., 0.}, {10., 0., 0.}, {0., 10., 0.}, {0., 0., 10.}}};
    for(auto position : points)
    {
        if(_moving)
        {
            position = {position[1] + 3., 4. - position[0], position[2] - 2.};
        }

        fiducials->add_point("Registration", position);
    }

    fiducials->add_group("Other", {1.F, 0.F, 0.F, 1.F}, 3.F);
    fiducials->add_point("Other", {100., 200., 300.});
    return result;
}

TEST_SUITE("sight::module::filter::point::point_list_registration")
{
    TEST_CASE_FIXTURE(context, "registers_image_fiducials_by_identifier")
    {
        const auto reference = image(false);
        const auto moving    = image(true);
        auto fiducial_sets   = moving->get_fiducials()->get_fiducial_sets();
        std::ranges::reverse(fiducial_sets[0].fiducial_sequence);
        moving->get_fiducials()->set_fiducial_sets(fiducial_sets);
        srv->set_input(reference, "reference_image");
        srv->set_input(moving, "registered_image");
        start();
        srv->update().get();
        for(std::size_t row = 0 ; row < 4 ; ++row)
        {
            for(std::size_t column = 0 ; column < 4 ; ++column)
            {
                const std::array<std::array<double, 4>, 4> expected {{
                    {0., -1., 0., 4.}, {1., 0., 0., -3.}, {0., 0., 1., 2.}, {0., 0., 0., 1.}
                }
                };
                CHECK((*matrix)(row, column) == doctest::Approx(expected[row][column]).epsilon(1e-8));
            }
        }
    }

    TEST_CASE_FIXTURE(context, "rejects_mismatched_fiducial_identifiers")
    {
        const auto reference = image(false);
        const auto moving    = image(true);
        moving->get_fiducials()->set_fiducial_identifier(0, 0, "Different");
        srv->set_input(reference, "reference_image");
        srv->set_input(moving, "registered_image");
        start();
        const auto before = matrix->values();
        srv->update().get();
        CHECK(matrix->values() == before);
    }
}
