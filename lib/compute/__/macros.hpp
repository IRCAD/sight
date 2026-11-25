/************************************************************************
 *
 * Copyright (C) 2026 IRCAD France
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

#include <compute/__/extension/kernel.hpp>

#include <boost/preprocessor/cat.hpp>

#include <utility>

namespace sight::compute::detail
{

struct kernel_registration
{
    kernel_registration(std::string _implementation, extension::kernel::factory_t _factory)
    {
        extension::kernel::add_factory(std::move(_implementation), std::move(_factory));
    }
};

} // namespace sight::compute::detail

//NOLINTBEGIN(cppcoreguidelines-macro-usage)

/// Registers a kernel factory under the stringified implementation name.
/// The factory must return `std::shared_ptr<sight::compute::operation_provider>`.
//  For local construction, so cuda, cpu or cpu_parallel, pass a
/// lambda that calls `std::make_shared<implementation>()`; for an implementation built in a separate
/// vendor-compiler library ( hip / sycl ), pass its exported factory function so construction happens there.
#define SIGHT_COMPUTE_REGISTER_KERNEL_FACTORY(implementation, factory) \
        static const ::sight::compute::detail::kernel_registration \
        BOOST_PP_CAT(sight_kernel_registration_, __LINE__)(#implementation, factory)

//NOLINTEND(cppcoreguidelines-macro-usage)
