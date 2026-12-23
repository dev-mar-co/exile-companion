#include "platform/null/nullplatform.h"
#include "platform/platform.h"

#ifdef EC_HAVE_X11
#include "platform/x11/x11platform.h"
#endif

#include <QGuiApplication>

namespace ec {

std::unique_ptr<Platform> createPlatform()
{
#ifdef EC_HAVE_X11
    if (QGuiApplication::platformName() == QLatin1StringView("xcb")) {
        if (auto platform = createX11Platform())
            return platform;
    }
#endif
    return createNullPlatform();
}

} // namespace ec
