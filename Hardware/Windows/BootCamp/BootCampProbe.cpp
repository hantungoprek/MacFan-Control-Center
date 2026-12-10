#include "Hardware/Windows/BootCamp/BootCampProbe.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <setupapi.h>
#endif

namespace mbfcc::hardware {

namespace {

#ifdef _WIN32
QString readRegistryString(HKEY root, const wchar_t* subKey, const wchar_t* valueName)
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return QString();
    }

    DWORD type = 0;
    DWORD dataSize = 0;
    QString result;
    if (RegQueryValueExW(hKey, valueName, nullptr, &type, nullptr, &dataSize) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && dataSize > 0) {
        std::wstring buf(dataSize / sizeof(wchar_t), L'\0');
        if (RegQueryValueExW(hKey, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &dataSize) == ERROR_SUCCESS) {
            while (!buf.empty() && buf.back() == L'\0') {
                buf.pop_back();
            }
            result = QString::fromStdWString(buf);
        }
    }
    RegCloseKey(hKey);
    return result.trimmed();
}

bool registryKeyExists(HKEY root, const wchar_t* subKey)
{
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true;
    }
    return false;
}

void probeAcpiAppleSmcDevice(BootCampSystemInfo& info)
{
    HDEVINFO devInfo = SetupDiGetClassDevsW(nullptr, L"ACPI", nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (devInfo == INVALID_HANDLE_VALUE) {
        return;
    }

    SP_DEVINFO_DATA devData{};
    devData.cbSize = sizeof(SP_DEVINFO_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInfo(devInfo, i, &devData); ++i) {
        wchar_t instanceId[512] = {};
        if (!SetupDiGetDeviceInstanceIdW(devInfo, &devData, instanceId, 512, nullptr)) {
            continue;
        }
        const QString idStr = QString::fromWCharArray(instanceId);
        if (!idStr.contains(QStringLiteral("APP0001"), Qt::CaseInsensitive)) {
            continue;
        }

        info.acpiSmcDevicePresent = true;

        wchar_t desc[256] = {};
        if (SetupDiGetDeviceRegistryPropertyW(devInfo, &devData, SPDRP_DEVICEDESC, nullptr,
                                              reinterpret_cast<PBYTE>(desc), sizeof(desc), nullptr)) {
            info.acpiSmcDeviceDesc = QString::fromWCharArray(desc).trimmed();
        }

        HKEY drvKey = SetupDiOpenDevRegKey(devInfo, &devData, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_READ);
        if (drvKey != INVALID_HANDLE_VALUE) {
            DWORD type = 0;
            wchar_t ver[128] = {};
            DWORD verSize = sizeof(ver);
            if (RegQueryValueExW(drvKey, L"DriverVersion", nullptr, &type, reinterpret_cast<LPBYTE>(ver), &verSize) == ERROR_SUCCESS) {
                info.acpiSmcDriverVersion = QString::fromWCharArray(ver).trimmed();
            }
            RegCloseKey(drvKey);
        }
        break;
    }

    SetupDiDestroyDeviceInfoList(devInfo);
}
#endif

} // namespace

BootCampSystemInfo BootCampProbe::probeSystem()
{
    BootCampSystemInfo info;
#ifdef _WIN32
    const wchar_t* biosKey = L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    info.systemManufacturer = readRegistryString(HKEY_LOCAL_MACHINE, biosKey, L"SystemManufacturer");
    info.systemProductName = readRegistryString(HKEY_LOCAL_MACHINE, biosKey, L"SystemProductName");
    info.biosVendor = readRegistryString(HKEY_LOCAL_MACHINE, biosKey, L"BIOSVendor");
    info.biosVersion = readRegistryString(HKEY_LOCAL_MACHINE, biosKey, L"BIOSVersion");

    info.isAppleHardware = info.systemManufacturer.contains(QStringLiteral("Apple"), Qt::CaseInsensitive) ||
                           info.biosVendor.contains(QStringLiteral("Apple"), Qt::CaseInsensitive);

    info.bootCampRegistryPresent =
        registryKeyExists(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Apple Inc.\\Boot Camp") ||
        registryKeyExists(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\BootCamp");

    info.appleSmcDriverPresent =
        registryKeyExists(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\AppleSMC") ||
        registryKeyExists(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\AppleSMBus");

    probeAcpiAppleSmcDevice(info);
#endif
    return info;
}

} // namespace mbfcc::hardware
