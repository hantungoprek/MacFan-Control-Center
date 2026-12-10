#include "Hardware/Windows/BootCamp/WindowsSmcBridgeClient.h"
#include "Services/Windows/SmcBridgeDriver/MbfccSmcIoctl.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstring>
#endif

namespace mbfcc::hardware {

WindowsSmcBridgeClient::~WindowsSmcBridgeClient()
{
    close();
}

bool WindowsSmcBridgeClient::open(QString* errorOut)
{
#ifdef _WIN32
    if (m_handle != nullptr) {
        return true;
    }

    HANDLE h = CreateFileW(
        MBFCC_SMC_USER_PATH,
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);

    if (h == INVALID_HANDLE_VALUE) {
        if (errorOut) {
            *errorOut = QStringLiteral("MbfccSmcBridge kernel driver is not loaded (error %1).").arg(GetLastError());
        }
        return false;
    }

    m_handle = h;
    return true;
#else
    if (errorOut) *errorOut = QStringLiteral("WindowsSmcBridgeClient is only available on Windows.");
    return false;
#endif
}

void WindowsSmcBridgeClient::close()
{
#ifdef _WIN32
    if (m_handle != nullptr) {
        CloseHandle(static_cast<HANDLE>(m_handle));
        m_handle = nullptr;
    }
#endif
}

std::optional<BridgeInfo> WindowsSmcBridgeClient::getBridgeInfo(QString* errorOut) const
{
#ifdef _WIN32
    if (m_handle == nullptr) {
        if (errorOut) *errorOut = QStringLiteral("Bridge not open.");
        return std::nullopt;
    }
    MBFCC_BRIDGE_INFO raw{};
    DWORD bytesReturned = 0;
    if (!DeviceIoControl(
            static_cast<HANDLE>(m_handle),
            IOCTL_MBFCC_GET_BRIDGE_INFO,
            nullptr,
            0,
            &raw,
            sizeof(raw),
            &bytesReturned,
            nullptr)) {
        if (errorOut) *errorOut = QStringLiteral("IOCTL_MBFCC_GET_BRIDGE_INFO failed.");
        return std::nullopt;
    }
    BridgeInfo info;
    info.protocolVersion = raw.protocolVersion;
    info.readOnlyOnly = (raw.readOnlyOnly != 0);
    info.smcIoBase = raw.smcIoBase;
    info.smcIoLength = raw.smcIoLength;
    return info;
#else
    Q_UNUSED(errorOut);
    return std::nullopt;
#endif
}

std::optional<BridgeSmcValue> WindowsSmcBridgeClient::readKey(const char* key4, QString* errorOut) const
{
#ifdef _WIN32
    if (m_handle == nullptr || !key4 || std::strlen(key4) != 4) {
        if (errorOut) *errorOut = QStringLiteral("Bridge not open or invalid 4-char key.");
        return std::nullopt;
    }
    MBFCC_SMC_READ_REQUEST req{};
    std::memcpy(req.key, key4, 4);
    MBFCC_SMC_READ_RESPONSE resp{};
    DWORD bytesReturned = 0;
    if (!DeviceIoControl(
            static_cast<HANDLE>(m_handle),
            IOCTL_MBFCC_READ_SMC_KEY,
            &req,
            sizeof(req),
            &resp,
            sizeof(resp),
            &bytesReturned,
            nullptr)) {
        if (errorOut) *errorOut = QStringLiteral("IOCTL_MBFCC_READ_SMC_KEY failed.");
        return std::nullopt;
    }
    if (resp.status != 0) {
        if (errorOut) *errorOut = QStringLiteral("SMC read returned status %1.").arg(resp.status);
        return std::nullopt;
    }

    BridgeSmcValue val;
    val.dataSize = resp.dataSize;
    val.dataType = QString::fromLatin1(resp.dataType, 4);
    std::memcpy(val.bytes, resp.bytes, sizeof(val.bytes));
    return val;
#else
    Q_UNUSED(key4);
    Q_UNUSED(errorOut);
    return std::nullopt;
#endif
}

std::optional<double> WindowsSmcBridgeClient::decodeTemperatureSp78(const BridgeSmcValue& val)
{
    if (val.dataType == QStringLiteral("sp78") && val.dataSize >= 2) {
        const int16_t raw = static_cast<int16_t>((val.bytes[0] << 8) | val.bytes[1]);
        return static_cast<double>(raw) / 256.0;
    }
    return std::nullopt;
}

std::optional<int> WindowsSmcBridgeClient::decodeFanRpm(const BridgeSmcValue& val)
{
    if (val.dataType == QStringLiteral("fpe2") && val.dataSize >= 2) {
        const uint16_t raw = static_cast<uint16_t>((val.bytes[0] << 8) | val.bytes[1]);
        return static_cast<int>(raw >> 2);
    }
    if (val.dataType == QStringLiteral("flt ") && val.dataSize >= 4) {
        float f = 0.0f;
        std::memcpy(&f, val.bytes, sizeof(float));
        return static_cast<int>(f);
    }
    return std::nullopt;
}

std::optional<double> WindowsSmcBridgeClient::readTemperatureC(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, errorOut);
    return val.has_value() ? decodeTemperatureSp78(*val) : std::nullopt;
}

std::optional<int> WindowsSmcBridgeClient::readFanRpm(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, errorOut);
    return val.has_value() ? decodeFanRpm(*val) : std::nullopt;
}

std::optional<int> WindowsSmcBridgeClient::readUInt8(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, errorOut);
    if (!val.has_value() || val->dataSize < 1) {
        return std::nullopt;
    }
    return static_cast<int>(val->bytes[0]);
}

} // namespace mbfcc::hardware
