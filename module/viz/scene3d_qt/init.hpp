/************************************************************************
 *
 * Copyright (C) 2023-2026 IRCAD France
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

// cspell:ignore HGLRC HWND glrc hwnd
#pragma once

#include <viz/scene3d/utils.hpp>

#include <OgreRenderWindow.h>
#include <OgreRoot.h>
#include <OgreException.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <GL/gl.h>
#include <cstdint>
#endif

namespace sight::module::viz::scene3d_qt
{

//------------------------------------------------------------------------------

inline Ogre::NameValuePairList make_gl_context_parameters([[maybe_unused]] bool _require_external_window)
{
    Ogre::NameValuePairList parameters {
        {"hidden", "true"}
    };

#ifdef _WIN32
    const HDC current_hdc    = ::wglGetCurrentDC();
    const HGLRC current_glrc = ::wglGetCurrentContext();
    const HWND current_hwnd  = current_hdc == nullptr ? nullptr : ::WindowFromDC(current_hdc);

    if(current_hdc != nullptr && current_glrc != nullptr && current_hwnd != nullptr)
    {
        parameters["externalWindowHandle"] =
            std::to_string(reinterpret_cast<std::uintptr_t>(current_hwnd));
        parameters["externalGLContext"] =
            std::to_string(reinterpret_cast<std::uintptr_t>(current_glrc));
        parameters["externalGLControl"] = "true";
    }
    else if(_require_external_window)
    {
        OGRE_EXCEPT(
            Ogre::Exception::ERR_RENDERINGAPI_ERROR,
            "Could not get the HWND and WGL context for the current Qt OpenGL surface",
            "make_gl_context_parameters"
        );
    }
#else
    parameters["currentGLContext"]  = "true";
    parameters["externalGLControl"] = "true";
#endif

    return parameters;
}

//------------------------------------------------------------------------------

inline void init_resources(bool _require_external_window = false)
{
    static Ogre::RenderWindow* s_render_window {};
    static std::mutex s_mutex;

    std::unique_lock lock(s_mutex);
    if(s_render_window == nullptr)
    {
        const Ogre::NameValuePairList params = make_gl_context_parameters(_require_external_window);

        auto* ogre_root = sight::viz::scene3d::utils::get_ogre_root();
        try
        {
            s_render_window = ogre_root->createRenderWindow("Dummy", 1, 1, false, &params);
        }
        catch(Ogre::Exception& e)
        {
            SIGHT_ERROR("OGRE CREATE WND FAILED: " << e.getFullDescription());
            throw;
        }
        s_render_window->setVisible(false);
        s_render_window->setAutoUpdated(false);
        Ogre::ResourceGroupManager::getSingleton().initialiseAllResourceGroups();
    }
}

} // namespace sight::module::viz::scene3d_qt
