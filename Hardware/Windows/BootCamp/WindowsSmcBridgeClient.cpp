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
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);

    if (h != INVALID_HANDLE_VALUE) {
        m_handle = h;
        m_writeAccess = true;
        return true;
    }

    // Least-privilege fallback: standard users can open read-only for monitoring
    h = CreateFileW(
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
    m_writeAccess = false;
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
        m_writeAccess = false;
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
    info.readOnlyOnly = ((raw.readOnlyOnly & 0xFFu) != 0);
    info.rawCmdPortStatus = static_cast<uint8_t>((raw.readOnlyOnly >> 8) & 0xFFu);
    info.smcIoBase = raw.smcIoBase;
    info.smcIoLength = raw.smcIoLength;
    return info;
#else
    Q_UNUSED(errorOut);
    return std::nullopt;
#endif
}

QString WindowsSmcBridgeClient::runDiagProbe() const
{
#ifdef _WIN32
    if (m_handle == nullptr) return QString();
    MBFCC_DIAG_PROBE p{};
    DWORD bytesReturned = 0;
    if (!DeviceIoControl(
            static_cast<HANDLE>(m_handle),
            IOCTL_MBFCC_PROBE_DIAG,
            nullptr,
            0,
            &p,
            sizeof(p),
            &bytesReturned,
            nullptr)) {
        return QStringLiteral("Probe IOCTL failed (%1)").arg(GetLastError());
    }
    return QStringLiteral("PIO_FNum(st=%1,val=%2,err=0x%3,p304=0x%4) PIO_#KEY(st=%5,err=0x%6,%7%8%9%10) PIO_Idx0(st=%11,err=0x%12,%13%14%15%16) MMIO(map=%17,st4005=0x%18,d0=0x%19,r78=0x%20)")
        .arg(p.pioFNumStatus)
        .arg(p.pioFNumVal)
        .arg(p.pioFNumErr31E, 2, 16, QLatin1Char('0'))
        .arg(p.pioFNumPort304, 2, 16, QLatin1Char('0'))
        .arg(p.pioHashKeyStatus)
        .arg(p.pioHashKeyErr31E, 2, 16, QLatin1Char('0'))
        .arg(p.pioHashKeyBytes[0], 2, 16, QLatin1Char('0'))
        .arg(p.pioHashKeyBytes[1], 2, 16, QLatin1Char('0'))
        .arg(p.pioHashKeyBytes[2], 2, 16, QLatin1Char('0'))
        .arg(p.pioHashKeyBytes[3], 2, 16, QLatin1Char('0'))
        .arg(p.pioIdx0Status)
        .arg(p.pioIdx0Err31E, 2, 16, QLatin1Char('0'))
        .arg(p.pioIdx0Bytes[0], 2, 16, QLatin1Char('0'))
        .arg(p.pioIdx0Bytes[1], 2, 16, QLatin1Char('0'))
        .arg(p.pioIdx0Bytes[2], 2, 16, QLatin1Char('0'))
        .arg(p.pioIdx0Bytes[3], 2, 16, QLatin1Char('0'))
        .arg(p.mmioMapped)
        .arg(p.mmioStatus4005, 2, 16, QLatin1Char('0'))
        .arg(p.mmioData0, 8, 16, QLatin1Char('0'))
        .arg(p.mmioReg78, 8, 16, QLatin1Char('0'));
#else
    return QString();
#endif
}

std::optional<BridgeSmcValue> WindowsSmcBridgeClient::readKey(
    const char* key4,
    uint8_t expectedSize,
    const char* expectedType4,
    QString* errorOut) const
{
#ifdef _WIN32
    if (m_handle == nullptr || !key4 || std::strlen(key4) != 4) {
        if (errorOut) *errorOut = QStringLiteral("Bridge not open or invalid 4-char key.");
        return std::nullopt;
    }
    MBFCC_SMC_READ_REQUEST req{};
    std::memcpy(req.key, key4, 4);
    req.expectedSize = expectedSize;
    if (expectedType4 && std::strlen(expectedType4) >= 4) {
        std::memcpy(req.expectedType, expectedType4, 4);
        req.expectedType[4] = '\0';
    }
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
        if (errorOut) *errorOut = QStringLiteral("IOCTL_MBFCC_READ_SMC_KEY failed (Win32 error %1).").arg(GetLastError());
        return std::nullopt;
    }
    if (resp.status != 0) {
        if (errorOut) {
            if (resp.dataSize >= 4) {
                *errorOut = QStringLiteral("SMC read status %1 at step %2 (Port0x304=0x%3, Err0x31E=0x%4, After=0x%5).")
                                .arg(resp.status)
                                .arg(resp.bytes[0])
                                .arg(resp.bytes[1], 2, 16, QLatin1Char('0'))
                                .arg(resp.bytes[2], 2, 16, QLatin1Char('0'))
                                .arg(resp.bytes[3], 2, 16, QLatin1Char('0'));
            } else if (resp.dataSize >= 3) {
                *errorOut = QStringLiteral("SMC read status %1 at step %2 (Port0x304=0x%3, Err0x31E=0x%4).")
                                .arg(resp.status)
                                .arg(resp.bytes[0])
                                .arg(resp.bytes[1], 2, 16, QLatin1Char('0'))
                                .arg(resp.bytes[2], 2, 16, QLatin1Char('0'));
            } else if (resp.dataSize >= 2) {
                *errorOut = QStringLiteral("SMC read status %1 at step %2 (Port0x304=0x%3).")
                                .arg(resp.status)
                                .arg(resp.bytes[0])
                                .arg(resp.bytes[1], 2, 16, QLatin1Char('0'));
            } else {
                *errorOut = QStringLiteral("SMC read returned status %1.").arg(resp.status);
            }
        }
        return std::nullopt;
    }

    BridgeSmcValue val;
    val.dataSize = resp.dataSize;
    val.dataType = QString::fromLatin1(resp.dataType, 4);
    std::memcpy(val.bytes, resp.bytes, sizeof(val.bytes));
    return val;
#else
    Q_UNUSED(key4);
    Q_UNUSED(expectedSize);
    Q_UNUSED(expectedType4);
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
    const auto val = readKey(key4, 2, "sp78", errorOut);
    return val.has_value() ? decodeTemperatureSp78(*val) : std::nullopt;
}

std::optional<int> WindowsSmcBridgeClient::readFanRpm(const char* key4, QString* errorOut) const
{
    auto val = readKey(key4, 2, "fpe2", errorOut);
    if (val.has_value()) {
        return decodeFanRpm(*val);
    }
    val = readKey(key4, 4, "flt ", errorOut);
    return val.has_value() ? decodeFanRpm(*val) : std::nullopt;
}

std::optional<int> WindowsSmcBridgeClient::readUInt8(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, 1, "ui8 ", errorOut);
    if (!val.has_value() || val->dataSize < 1) {
        return std::nullopt;
    }
    return static_cast<int>(val->bytes[0]);
}

std::optional<uint16_t> WindowsSmcBridgeClient::readUInt16BE(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, 2, "ui16", errorOut);
    if (!val.has_value() || val->dataSize < 2) {
        return std::nullopt;
    }
    return static_cast<uint16_t>((val->bytes[0] << 8) | val->bytes[1]);
}

bool WindowsSmcBridgeClient::writeKey2Bytes(const char* key4, uint8_t b0, uint8_t b1, QString* errorOut) const
{
#ifdef _WIN32
    if (m_handle == nullptr || !m_writeAccess) {
        if (errorOut) *errorOut = QStringLiteral("Write access requires running as Administrator.");
        return false;
    }
    if (!key4 || std::strlen(key4) != 4) {
        if (errorOut) *errorOut = QStringLiteral("Invalid 4-char SMC key.");
        return false;
    }

    MBFCC_SMC_WRITE_REQUEST req{};
    std::memcpy(req.key, key4, 4);
    req.dataSize = 2;
    req.bytes[0] = b0;
    req.bytes[1] = b1;

    MBFCC_SMC_WRITE_RESPONSE resp{};
    DWORD bytesReturned = 0;
    if (!DeviceIoControl(
            static_cast<HANDLE>(m_handle),
            IOCTL_MBFCC_WRITE_SMC_KEY,
            &req,
            sizeof(req),
            &resp,
            sizeof(resp),
            &bytesReturned,
            nullptr)) {
        if (errorOut) *errorOut = QStringLiteral("IOCTL_MBFCC_WRITE_SMC_KEY failed (Win32 error %1).").arg(GetLastError());
        return false;
    }
    if (resp.status != 0) {
        if (errorOut) {
            *errorOut = QStringLiteral("SMC write rejected (status=%1, step=%2, Port0x304=0x%3, Err0x31E=0x%4).")
                            .arg(resp.status)
                            .arg(resp.step)
                            .arg(resp.port304, 2, 16, QLatin1Char('0'))
                            .arg(resp.smcErr31E, 2, 16, QLatin1Char('0'));
        }
        return false;
    }
    return true;
#else
    Q_UNUSED(key4);
    Q_UNUSED(b0);
    Q_UNUSED(b1);
    if (errorOut) *errorOut = QStringLiteral("WindowsSmcBridgeClient is only available on Windows.");
    return false;
#endif
}

bool WindowsSmcBridgeClient::setFanForceMask(uint16_t mask, QString* errorOut) const
{
    return writeKey2Bytes(
        "FS! ",
        static_cast<uint8_t>((mask >> 8) & 0xFFu),
        static_cast<uint8_t>(mask & 0xFFu),
        errorOut);
}

bool WindowsSmcBridgeClient::setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut) const
{
    if (fanIndex < 0 || fanIndex > 1) {
        if (errorOut) *errorOut = QStringLiteral("Unsupported fan index: %1").arg(fanIndex);
        return false;
    }
    if (targetRpm < 0 || targetRpm > 8000) {
        if (errorOut) *errorOut = QStringLiteral("Target RPM %1 out of safe range.").arg(targetRpm);
        return false;
    }

    const uint16_t currentMask = readUInt16BE("FS! ", nullptr).value_or(0);
    const uint16_t newMask = static_cast<uint16_t>(currentMask | (1u << fanIndex));
    if (!setFanForceMask(newMask, errorOut)) {
        return false;
    }

    const uint16_t fpe2 = static_cast<uint16_t>(targetRpm << 2);
    const char* tgKey = (fanIndex == 0) ? "F0Tg" : "F1Tg";
    return writeKey2Bytes(
        tgKey,
        static_cast<uint8_t>((fpe2 >> 8) & 0xFFu),
        static_cast<uint8_t>(fpe2 & 0xFFu),
        errorOut);
}

bool WindowsSmcBridgeClient::restoreSystemAuto(int fanIndex, QString* errorOut) const
{
    if (fanIndex < 0) {
        return setFanForceMask(0x0000, errorOut);
    }
    if (fanIndex > 1) {
        if (errorOut) *errorOut = QStringLiteral("Unsupported fan index: %1").arg(fanIndex);
        return false;
    }
    const uint16_t currentMask = readUInt16BE("FS! ", nullptr).value_or(0);
    const uint16_t newMask = static_cast<uint16_t>(currentMask & ~(1u << fanIndex));
    return setFanForceMask(newMask, errorOut);
}

} // namespace mbfcc::hardware
