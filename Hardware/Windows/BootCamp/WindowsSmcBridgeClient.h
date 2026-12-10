#pragma once

#include <QString>
#include <cstdint>
#include <optional>

namespace mbfcc::hardware {

struct BridgeInfo {
    uint32_t protocolVersion = 0;
    bool readOnlyOnly = true;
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

    std::optional<BridgeInfo> getBridgeInfo(QString* errorOut = nullptr) const;
    std::optional<BridgeSmcValue> readKey(const char* key4, QString* errorOut = nullptr) const;
    std::optional<double> readTemperatureC(const char* key4, QString* errorOut = nullptr) const;
    std::optional<int> readFanRpm(const char* key4, QString* errorOut = nullptr) const;
    std::optional<int> readUInt8(const char* key4, QString* errorOut = nullptr) const;

    // Pure decoding helpers (also unit-tested independently of kernel driver)
    static std::optional<double> decodeTemperatureSp78(const BridgeSmcValue& val);
    static std::optional<int> decodeFanRpm(const BridgeSmcValue& val);

private:
    void* m_handle = nullptr;
};

} // namespace mbfcc::hardware
