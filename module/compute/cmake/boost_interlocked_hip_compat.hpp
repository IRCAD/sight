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

// clang's HIP device pass defines __LP64__ even for a Windows host. Boost then picks int for its Windows
// interlocked operations, while clang-cl declares those intrinsics with long pointers.
#if defined(_WIN32) && defined(__HIP__)
#include <boost/detail/interlocked.hpp>

#undef BOOST_INTERLOCKED_LONG32
#define BOOST_INTERLOCKED_LONG32 long
#endif
