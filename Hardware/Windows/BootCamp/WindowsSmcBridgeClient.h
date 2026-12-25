#pragma once

#include <QString>
#include <cstdint>
#include <optional>

namespace mbfcc::hardware {

struct BridgeInfo {
    uint32_t protocolVersion = 0;
    bool readOnlyOnly = true;
    uint8_t rawCmdPortStatus = 0;
    uint16_t smcIoBase = 0;
    uint16_t smcIoLength = 0;
};

struct BridgeSmcValue {
    QString dataType;
    uint8_t dataSize = 0;
    uint8_t bytes[32] = {};
};

/**
 * @brief User-mode client for the read-only MbfccSmcBridge KMDF driver (\\.\MbfccSmcBridge).
 */
class WindowsSmcBridgeClient {
public:
    WindowsSmcBridgeClient() = default;
    ~WindowsSmcBridgeClient();

    bool open(QString* errorOut = nullptr);
    void close();
    bool isOpen() const { return m_handle != nullptr; }
    bool hasWriteAccess() const { return m_writeAccess; }

    std::optional<BridgeInfo> getBridgeInfo(QString* errorOut = nullptr) const;
    QString runDiagProbe() const;
    std::optional<BridgeSmcValue> readKey(
        const char* key4,
        uint8_t expectedSize = 0,
        const char* expectedType4 = nullptr,
        QString* errorOut = nullptr) const;
    std::optional<double> readTemperatureC(const char* key4, QString* errorOut = nullptr) const;
    std::optional<int> readFanRpm(const char* key4, QString* errorOut = nullptr) const;
    std::optional<int> readUInt8(const char* key4, QString* errorOut = nullptr) const;
    std::optional<uint16_t> readUInt16BE(const char* key4, QString* errorOut = nullptr) const;

    bool writeKey2Bytes(const char* key4, uint8_t b0, uint8_t b1, QString* errorOut = nullptr) const;
    bool setFanForceMask(uint16_t mask, QString* errorOut = nullptr) const;
    bool setFanTargetRpm(int fanIndex, int targetRpm, QString* errorOut = nullptr) const;
    bool restoreSystemAuto(int fanIndex = -1, QString* errorOut = nullptr) const;

    // Pure decoding helpers (also unit-tested independently of kernel driver)
    static std::optional<double> decodeTemperatureSp78(const BridgeSmcValue& val);
    static std::optional<int> decodeFanRpm(const BridgeSmcValue& val);

private:
    void* m_handle = nullptr;
    bool m_writeAccess = false;
};

} // namespace mbfcc::hardware
