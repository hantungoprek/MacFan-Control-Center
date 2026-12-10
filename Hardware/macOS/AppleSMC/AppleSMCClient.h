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
 * @brief Read-only AppleSMC IOKit client for Intel MacBooks on macOS.
 * Milestone 1: strictly read-only; no write commands are issued.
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

private:
    uint32_t m_connection = 0;
};

} // namespace mbfcc::hardware
