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

#include <compute/__/backend/runtime.hpp>
#include <compute/__/extension/kernel.hpp>

#include <core/runtime/module.hpp>

#include <condition_variable>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace sight::compute::detail
{

struct kernel_info
{
    std::string operation;
    std::string implementation;
    backend_t backend {};
    std::optional<kokkos_provider_t> runtime;
    std::shared_ptr<core::runtime::module> module;
};

struct backend_registry
{
    std::mutex mutex;
    std::vector<kernel_info> kernels;
    std::map<std::string, extension::kernel::factory_t> kernel_factories;
    bool kernels_parsed {false};
    std::set<backend_t> active_backends;
    std::optional<backend_t> selected_backend;
    std::optional<kokkos_provider_t> kokkos_runtime_owner;
    std::weak_ptr<core::thread::worker> kokkos_worker;
    std::condition_variable kokkos_runtime_users_idle;
    std::size_t active_kokkos_runtime_users {0};
    bool kokkos_runtime_accepting_users {false};
    bool kokkos_runtime_shutdown_started {false};
    bool backend_selection_required {false};
};

SIGHT_COMPUTE_API backend_registry& get_backend_registry();

bool is_gpu_backend(backend_t _backend);

/// Requires the registry mutex.
const kernel_info* find_kernel(const backend_registry& _registry, backend_t _backend, std::string_view _operation);

void ensure_kernels_parsed();

} // namespace sight::compute::detail
