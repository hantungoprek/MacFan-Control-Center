#pragma once

#include <QString>

namespace mbfcc::hardware {

struct BootCampSystemInfo {
    QString systemManufacturer;
    QString systemProductName;
    QString biosVendor;
    QString biosVersion;
    bool isAppleHardware = false;
    bool bootCampRegistryPresent = false;
    bool appleSmcDriverPresent = false;
    bool acpiSmcDevicePresent = false;
    QString acpiSmcDeviceDesc;
    QString acpiSmcDriverVersion;
};

/**
 * @brief Read-only Windows SMBIOS/Registry/SetupAPI probe for Apple Boot Camp detection.
 * Never performs EC, ACPI, or I/O port writes.
 */
class BootCampProbe {
public:
    static BootCampSystemInfo probeSystem();
};

} // namespace mbfcc::hardware
