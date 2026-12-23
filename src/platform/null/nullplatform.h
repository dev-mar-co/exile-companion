#pragma once

#include "platform/platform.h"

namespace ec {

/// Used where no backend exists yet. Does nothing and says so.
std::unique_ptr<Platform> createNullPlatform();

} // namespace ec
