#include "Hardware/Common/BackendFactory.h"
#include "Hardware/Common/MockHardwareBackend.h"

#if defined(__APPLE__)
#include "Hardware/macOS/IOKit/MacOSHardwareBackend.h"
#elif defined(_WIN32)
#include "Hardware/Windows/BootCamp/WindowsBootCampBackend.h"
#endif

namespace mbfcc::hardware {

std::unique_ptr<IHardwareBackend> BackendFactory::createBackend(bool useMock)
{
    if (useMock) {
        return std::make_unique<MockHardwareBackend>();
    }

#if defined(__APPLE__)
    return std::make_unique<MacOSHardwareBackend>();
#elif defined(_WIN32)
    return std::make_unique<WindowsBootCampBackend>();
#else
    return std::make_unique<MockHardwareBackend>();
#endif
}

} // namespace mbfcc::hardware
