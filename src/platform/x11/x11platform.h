#pragma once

#include "platform/platform.h"

namespace ec {

/// Backend for X11 and for XWayland, where the game runs through Proton.
/// Returns null if the X server cannot be reached or lacks XTEST.
std::unique_ptr<Platform> createX11Platform();

} // namespace ec
