#pragma once

#include <QString>
#include <cstdint>
#include <optional>

namespace mbfcc::hardware {

struct SmcValue {
    QString dataType; // e.g. "sp78", "fpe2", "ui8 ", "flt "
    uint32_t dataSize = 0;
    uint8_t bytes[32] = {};
};

/**
 * @brief AppleSMC IOKit client for Intel MacBooks on macOS.
 * Supports reading SMC keys and safe allowlisted fan-control writes when run with root privileges.
 */
class AppleSMCClient {
public:
    AppleSMCClient() = default;
    ~AppleSMCClient();

    bool open(QString* errorOut = nullptr);
    void close();
    bool isOpen() const { return m_connection != 0; }

    std::optional<SmcValue> readKey(const char* key4, QString* errorOut = nullptr) const;
    std::optional<double> readTemperatureC(const char* key4, QString* errorOut = nullptr) const;
    std::optional<int> readFanRpm(const char* key4, QString* errorOut = nullptr) const;
    std::optional<int> readUInt8(const char* key4, QString* errorOut = nullptr) const;
    std::optional<uint16_t> readUInt16BE(const char* key4, QString* errorOut = nullptr) const;

    bool writeKey(const char* key4, const uint8_t* bytes, uint32_t dataSize, QString* errorOut = nullptr);
    bool writeFanRpm(const char* key4, int rpm, QString* errorOut = nullptr);
    bool writeUInt16BE(const char* key4, uint16_t value, QString* errorOut = nullptr);

private:
    bool readKeyInfo(const char* key4, uint32_t& outDataSize, QString& outDataType, QString* errorOut = nullptr) const;

    uint32_t m_connection = 0;
};

} // namespace mbfcc::hardware
