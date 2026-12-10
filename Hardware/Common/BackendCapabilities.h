#pragma once

#include <QString>

namespace mbfcc::hardware {

struct BackendCapabilities {
    QString backendName;          // e.g. "MockHardwareBackend", "MacOSAppleSMC", "WindowsBootCamp"
    QString platformName;         // e.g. "macOS", "Windows Boot Camp", "Simulation"
    QString deviceModel;          // e.g. "MacBookPro14,3"
    bool isSimulated = false;
    bool supportsSensorRead = false;
    bool supportsFanRpmRead = false;
    bool supportsManualControl = false;
    bool supportsFanCurve = false;
    bool supportsRestoreDefault = false;
    QString validationStatus;     // Honest summary of what is validated vs unvalidated
};

} // namespace mbfcc::hardware
