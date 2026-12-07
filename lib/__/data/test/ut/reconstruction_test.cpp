/************************************************************************
 *
 * Copyright (C) 2009-2026 IRCAD France
 * Copyright (C) 2012-2021 IHU Strasbourg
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

#include <core/memory/buffer_object.hpp>
#include <core/type.hpp>

#include <data/calibration_info.hpp>
#include <data/container.hpp>
#include <data/image.hpp>
#include <data/image_series.hpp>
#include <data/material.hpp>
#include <data/model_series.hpp>
#include <data/point_list.hpp>
#include <data/reconstruction.hpp>
#include <data/resection.hpp>
#include <data/resection_db.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

TEST_SUITE("sight::data::reconstruction")
{
    namespace
    {

    struct failing_representation final : sight::core::memory::buffer_representation
    {
        //------------------------------------------------------------------------------

        void download(void* /*_destination*/, std::size_t /*_bytes*/) const override
        {
            throw std::runtime_error("injected materialization failure");
        }
    };

    //------------------------------------------------------------------------------

    } // namespace

    //------------------------------------------------------------------------------

    static void check_comparison_failure(const auto& _left, const auto& _right)
    {
        CHECK_THROWS_AS(static_cast<void>(_left == _right), std::runtime_error);
        CHECK_THROWS_AS(static_cast<void>(_left != _right), std::runtime_error);
    }

    TEST_CASE("image_comparison_failures_propagate_through_aggregates")
    {
        auto left_image  = std::make_shared<sight::data::image_series>();
        auto right_image = std::make_shared<sight::data::image_series>();
        for(const auto& image : {left_image, right_image})
        {
            image->resize({1, 1, 1}, sight::core::type::UINT8, sight::data::image::pixel_format_t::gray_scale);
        }

        {
            auto access = left_image->write_access();
            access.publish(std::make_shared<failing_representation>());
        }

        check_comparison_failure(*left_image, *right_image);

        sight::data::material left_material;
        sight::data::material right_material;
        left_material.set_diffuse_texture(left_image);
        right_material.set_diffuse_texture(right_image);
        check_comparison_failure(left_material, right_material);

        sight::data::calibration_info left_calibration;
        sight::data::calibration_info right_calibration;
        left_calibration.add_record(left_image, std::make_shared<sight::data::point_list>());
        right_calibration.add_record(right_image, std::make_shared<sight::data::point_list>());
        check_comparison_failure(left_calibration, right_calibration);

        using images_t = sight::data::container<std::vector<sight::data::image::sptr> >;
        images_t left_container;
        images_t right_container;
        left_container.push_back(left_image);
        right_container.push_back(right_image);
        check_comparison_failure(left_container, right_container);
    }

    TEST_CASE("reconstruction_comparison_failures_propagate_through_aggregates")
    {
        auto left_image  = std::make_shared<sight::data::image>();
        auto right_image = std::make_shared<sight::data::image>();
        for(const auto& image : {left_image, right_image})
        {
            image->resize({1, 1, 1}, sight::core::type::UINT8, sight::data::image::pixel_format_t::gray_scale);
        }

        {
            auto access = left_image->write_access();
            access.publish(std::make_shared<failing_representation>());
        }

        auto left_reconstruction  = std::make_shared<sight::data::reconstruction>();
        auto right_reconstruction = std::make_shared<sight::data::reconstruction>();
        left_reconstruction->set_image(left_image);
        right_reconstruction->set_image(right_image);
        check_comparison_failure(*left_reconstruction, *right_reconstruction);

        sight::data::model_series left_model;
        sight::data::model_series right_model;
        left_model.set_reconstruction_db({left_reconstruction});
        right_model.set_reconstruction_db({right_reconstruction});
        check_comparison_failure(left_model, right_model);

        auto left_resection  = std::make_shared<sight::data::resection>();
        auto right_resection = std::make_shared<sight::data::resection>();
        left_resection->set_inputs({left_reconstruction});
        right_resection->set_inputs({right_reconstruction});
        check_comparison_failure(*left_resection, *right_resection);

        sight::data::resection_db left_database;
        sight::data::resection_db right_database;
        left_database.set_resections({left_resection});
        right_database.set_resections({right_resection});
        check_comparison_failure(left_database, right_database);
    }

//------------------------------------------------------------------------------

    TEST_CASE("accessors") // testing setters et getters
    {
        const bool is_visible            = true;
        const std::string organ_name     = "OrganName";
        const std::string structure_type = "structure_t";
        const std::uint32_t label        = 42;

        // process
        auto p1 = std::make_shared<sight::data::reconstruction>();

        p1->set_is_visible(is_visible);
        p1->set_organ_name(organ_name);
        p1->set_structure_type(structure_type);
        p1->set_label(label);

        // check
        CHECK_EQ(p1->get_is_visible(), is_visible);
        CHECK_EQ(p1->get_organ_name(), organ_name);
        CHECK_EQ(p1->get_structure_type(), structure_type);

        auto label_opt = p1->get_label();
        CHECK(label_opt);
        CHECK_EQ(*label_opt, label);

        auto p2 = std::make_shared<sight::data::reconstruction>();
        CHECK(*p1 != *p2);

        p2->set_is_visible(is_visible);
        p2->set_organ_name(organ_name);
        p2->set_structure_type(structure_type);
        p2->set_label(label);

        CHECK(*p1 == *p2);
    }

//------------------------------------------------------------------------------

    TEST_CASE("image")
    {
        sight::data::reconstruction::sptr p1 = std::make_shared<sight::data::reconstruction>();
        sight::data::image::sptr i1(std::make_shared<sight::data::image>());

        p1->set_image(i1);
        CHECK_EQ(p1->get_image(), i1);
    }

//------------------------------------------------------------------------------

    TEST_CASE("equality")
    {
        auto reconstruction1 = std::make_shared<sight::data::reconstruction>();
        auto reconstruction2 = std::make_shared<sight::data::reconstruction>();

        CHECK(*reconstruction1 == *reconstruction2);
        CHECK(!(*reconstruction1 != *reconstruction2));

        // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
    #define TEST(op) \
            reconstruction1->op; \
            CHECK_MESSAGE( \
                *reconstruction1 != *reconstruction2, \
                "Reconstructions should be different when using " #op " on the first one" \
            ); \
            CHECK_MESSAGE( \
                !(*reconstruction1 == *reconstruction2), \
                "Reconstructions should be different when using " #op " on the first one" \
            ); \
            reconstruction2->op; \
            CHECK_MESSAGE( \
                *reconstruction1 == *reconstruction2, \
                "Reconstructions should be equal when using " #op " on both" \
            ); \
            CHECK_MESSAGE( \
                !(*reconstruction1 != *reconstruction2), \
                "Reconstructions should be equal when using " #op " on both" \
            );

        TEST(set_is_visible(true));
        TEST(set_organ_name("1"));
        TEST(set_structure_type("2"));
        TEST(set_image(std::make_shared<sight::data::image>()));
        TEST(set_mesh(std::make_shared<sight::data::mesh>()));
        TEST(set_label(234));
        auto material = std::make_shared<sight::data::material>();
        material->set_ambient(std::make_shared<sight::data::color>(3.F, 4.F, 5.F));
        material->set_diffuse(std::make_shared<sight::data::color>(6.F, 7.F, 8.F));
        material->set_shading_mode(sight::data::material::shading_t::ambient);
        material->set_representation_mode(sight::data::material::point);
        material->set_options_mode(sight::data::material::normals);
        material->set_diffuse_texture_filtering(sight::data::material::linear);
        material->set_diffuse_texture_wrapping(sight::data::material::clamp);
        TEST(set_material(material));
        TEST(set_computed_mask_volume(9));

    #undef TEST
    }
} // TEST_SUITE("sight::data::reconstruction")
