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
#include <compute/__/resource_manager.hpp>
#include <core/thread/worker.hpp>

#include <functional>
#include <optional>
#include <stdexcept>
#include <utility>

namespace sight::module::compute::detail
{

using kokkos_action = std::function<void()>;

/// Owns the process-wide Kokkos runtime, independently of the operations provided by other modules.
class kokkos_provider final
{
public:

    kokkos_provider(
        sight::compute::kokkos_provider_t _provider,
        kokkos_action _initialize,
        kokkos_action _finalize,
        std::optional<sight::compute::backend_t> _device_backend = std::nullopt
    ) :
        m_provider(_provider),
        m_initialize(std::move(_initialize)),
        m_finalize(std::move(_finalize)),
        m_device_backend(_device_backend)
    {
        if(m_initialize == nullptr || m_finalize == nullptr)
        {
            throw std::invalid_argument("Invalid Kokkos provider configuration");
        }
    }

    //------------------------------------------------------------------------------

    void start()
    {
        core::thread::worker::sptr worker;
        bool initialized                = false;
        bool device_runtime_registered  = false;
        bool threads_runtime_registered = false;
        try
        {
            sight::compute::acquire_kokkos_runtime(m_provider);
            worker = core::thread::worker::make();
            worker->post_task<void>(m_initialize).get();
            initialized = true;
            sight::compute::detail::set_kokkos_worker(worker);

            if(m_device_backend.has_value())
            {
                sight::compute::register_backend_runtime(*m_device_backend);
                device_runtime_registered = true;
            }

            sight::compute::register_backend_runtime(sight::compute::backend_t::threads);
            threads_runtime_registered = true;
            sight::compute::activate_kokkos_runtime(m_provider);
            m_worker  = std::move(worker);
            m_running = true;
        }
        catch(...)
        {
            if(device_runtime_registered)
            {
                sight::compute::unregister_backend_runtime(*m_device_backend);
            }

            if(threads_runtime_registered)
            {
                sight::compute::unregister_backend_runtime(sight::compute::backend_t::threads);
            }

            if(initialized)
            {
                worker->post_task<void>(m_finalize).get();
                sight::compute::detail::set_kokkos_worker(nullptr);
            }

            if(worker)
            {
                worker->stop();
            }

            throw;
        }
    }

    //------------------------------------------------------------------------------

    /// Rejects new calls, waits for runtime users, and drains device contents before finalization.
    /// Failed preservation is fatal: finalizing or unloading a backend still needed by live data is unsafe.
    void stop() noexcept
    {
        if(!m_running)
        {
            return;
        }

        sight::compute::close_kokkos_runtime(m_provider);
        if(m_device_backend.has_value())
        {
            sight::compute::unregister_backend_runtime(*m_device_backend);
        }

        sight::compute::unregister_backend_runtime(sight::compute::backend_t::threads);
        sight::compute::wait_for_kokkos_runtime_users(m_provider);
        try
        {
            m_worker->post_task<void>(
                [this]
                {
                    sight::compute::resource_manager::get().drain();
                    m_finalize();
                }).get();
        }
        catch(const std::exception& error)
        {
            SIGHT_FATAL("Cannot safely stop compute runtime: " << error.what());
        }
        sight::compute::detail::set_kokkos_worker(nullptr);
        m_worker->stop();
        m_worker.reset();
        m_running = false;
    }

private:

    sight::compute::kokkos_provider_t m_provider;
    kokkos_action m_initialize;
    kokkos_action m_finalize;
    std::optional<sight::compute::backend_t> m_device_backend;
    core::thread::worker::sptr m_worker;
    bool m_running {false};
};

} // namespace sight::module::compute::detail
