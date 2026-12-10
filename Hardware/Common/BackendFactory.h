#pragma once

#include "Hardware/Common/IHardwareBackend.h"

#include <memory>

namespace mbfcc::hardware {

class BackendFactory {
public:
    static std::unique_ptr<IHardwareBackend> createBackend(bool useMock);
};

} // namespace mbfcc::hardware
