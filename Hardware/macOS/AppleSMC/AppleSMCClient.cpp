#include "Hardware/macOS/AppleSMC/AppleSMCClient.h"

#ifdef __APPLE__
#include <IOKit/IOKitLib.h>
#include <cstring>

namespace {

constexpr uint32_t kKernelIndexSmc = 2;
constexpr uint8_t kSmcCmdReadBytes = 5;
constexpr uint8_t kSmcCmdWriteBytes = 6;
constexpr uint8_t kSmcCmdReadKeyInfo = 9;

struct SMCKeyData_vers_t {
    uint8_t major;
    uint8_t minor;
    uint8_t build;
    uint8_t reserved[1];
    uint16_t release;
};

struct SMCKeyData_pLimitData_t {
    uint16_t version;
    uint16_t length;
    uint32_t cpuPLimit;
    uint32_t gpuPLimit;
    uint32_t memPLimit;
};

struct SMCKeyData_keyInfo_t {
    uint32_t dataSize;
    uint32_t dataType;
    uint8_t dataAttributes;
};

struct SMCKeyData_t {
    uint32_t key;
    SMCKeyData_vers_t vers;
    SMCKeyData_pLimitData_t pLimitData;
    SMCKeyData_keyInfo_t keyInfo;
    uint8_t result;
    uint8_t status;
    uint8_t data8;
    uint32_t data32;
    uint8_t bytes[32];
};

uint32_t strToFourCC(const char* str)
{
    return (static_cast<uint32_t>(static_cast<uint8_t>(str[0])) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(str[1])) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(str[2])) << 8) |
           static_cast<uint32_t>(static_cast<uint8_t>(str[3]));
}

QString fourCCToStr(uint32_t val)
{
    char buf[5] = {
        static_cast<char>((val >> 24) & 0xFF),
        static_cast<char>((val >> 16) & 0xFF),
        static_cast<char>((val >> 8) & 0xFF),
        static_cast<char>(val & 0xFF),
        '\0'
    };
    return QString::fromLatin1(buf);
}

} // namespace
#endif

namespace mbfcc::hardware {

AppleSMCClient::~AppleSMCClient()
{
    close();
}

bool AppleSMCClient::open(QString* errorOut)
{
#ifdef __APPLE__
    if (m_connection != 0) {
        return true;
    }

    CFMutableDictionaryRef matching = IOServiceMatching("AppleSMC");
    if (!matching) {
        if (errorOut) *errorOut = QStringLiteral("IOServiceMatching(AppleSMC) failed.");
        return false;
    }

    io_service_t service = IOServiceGetMatchingService(kIOMainPortDefault, matching);
    if (!service) {
        if (errorOut) *errorOut = QStringLiteral("AppleSMC service not found.");
        return false;
    }

    io_connect_t conn = 0;
    const kern_return_t kr = IOServiceOpen(service, mach_task_self(), 0, &conn);
    IOObjectRelease(service);
    if (kr != kIOReturnSuccess) {
        if (errorOut) *errorOut = QStringLiteral("IOServiceOpen(AppleSMC) failed: %1").arg(kr);
        return false;
    }

    m_connection = static_cast<uint32_t>(conn);
    return true;
#else
    if (errorOut) *errorOut = QStringLiteral("AppleSMC is only available on macOS.");
    return false;
#endif
}

void AppleSMCClient::close()
{
#ifdef __APPLE__
    if (m_connection != 0) {
        IOServiceClose(static_cast<io_connect_t>(m_connection));
        m_connection = 0;
    }
#endif
}

bool AppleSMCClient::readKeyInfo(const char* key4, uint32_t& outDataSize, QString& outDataType, QString* errorOut) const
{
#ifdef __APPLE__
    if (m_connection == 0 || !key4 || std::strlen(key4) != 4) {
        if (errorOut) *errorOut = QStringLiteral("SMC not open or invalid 4-char key.");
        return false;
    }

    SMCKeyData_t input{};
    SMCKeyData_t output{};
    size_t outputSize = sizeof(SMCKeyData_t);

    input.key = strToFourCC(key4);
    input.data8 = kSmcCmdReadKeyInfo;

    const kern_return_t kr = IOConnectCallStructMethod(
        static_cast<io_connect_t>(m_connection),
        kKernelIndexSmc,
        &input,
        sizeof(SMCKeyData_t),
        &output,
        &outputSize);

    if (kr != kIOReturnSuccess || output.result != 0) {
        if (errorOut) {
            *errorOut = QStringLiteral("SMC key info read failed for '%1' (kr=0x%2, res=0x%3).")
                            .arg(QString::fromLatin1(key4))
                            .arg(static_cast<uint32_t>(kr), 0, 16)
                            .arg(output.result, 0, 16);
        }
        return false;
    }

    outDataSize = output.keyInfo.dataSize;
    outDataType = fourCCToStr(output.keyInfo.dataType);
    return true;
#else
    Q_UNUSED(key4);
    Q_UNUSED(outDataSize);
    Q_UNUSED(outDataType);
    if (errorOut) *errorOut = QStringLiteral("AppleSMC is only available on macOS.");
    return false;
#endif
}

std::optional<SmcValue> AppleSMCClient::readKey(const char* key4, QString* errorOut) const
{
#ifdef __APPLE__
    SmcValue val;
    if (!readKeyInfo(key4, val.dataSize, val.dataType, errorOut)) {
        return std::nullopt;
    }

    SMCKeyData_t input{};
    SMCKeyData_t output{};
    size_t outputSize = sizeof(SMCKeyData_t);

    input.key = strToFourCC(key4);
    input.keyInfo.dataSize = val.dataSize;
    input.data8 = kSmcCmdReadBytes;

    const kern_return_t kr = IOConnectCallStructMethod(
        static_cast<io_connect_t>(m_connection),
        kKernelIndexSmc,
        &input,
        sizeof(SMCKeyData_t),
        &output,
        &outputSize);

    if (kr != kIOReturnSuccess || output.result != 0) {
        if (errorOut) {
            *errorOut = QStringLiteral("SMC byte read failed for '%1' (kr=0x%2, res=0x%3).")
                            .arg(QString::fromLatin1(key4))
                            .arg(static_cast<uint32_t>(kr), 0, 16)
                            .arg(output.result, 0, 16);
        }
        return std::nullopt;
    }

    std::memcpy(val.bytes, output.bytes, sizeof(val.bytes));
    return val;
#else
    Q_UNUSED(key4);
    if (errorOut) *errorOut = QStringLiteral("AppleSMC is only available on macOS.");
    return std::nullopt;
#endif
}

std::optional<double> AppleSMCClient::readTemperatureC(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, errorOut);
    if (!val.has_value()) {
        return std::nullopt;
    }
    if (val->dataType == QStringLiteral("sp78") && val->dataSize >= 2) {
        const int16_t raw = static_cast<int16_t>((val->bytes[0] << 8) | val->bytes[1]);
        return static_cast<double>(raw) / 256.0;
    }
    return std::nullopt;
}

std::optional<int> AppleSMCClient::readFanRpm(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, errorOut);
    if (!val.has_value()) {
        return std::nullopt;
    }
    if (val->dataType == QStringLiteral("fpe2") && val->dataSize >= 2) {
        const uint16_t raw = static_cast<uint16_t>((val->bytes[0] << 8) | val->bytes[1]);
        return static_cast<int>(raw >> 2);
    }
    if (val->dataType == QStringLiteral("flt ") && val->dataSize >= 4) {
        float f = 0.0f;
        std::memcpy(&f, val->bytes, sizeof(float));
        return static_cast<int>(f);
    }
    return std::nullopt;
}

std::optional<int> AppleSMCClient::readUInt8(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, errorOut);
    if (!val.has_value() || val->dataSize < 1) {
        return std::nullopt;
    }
    return static_cast<int>(val->bytes[0]);
}

std::optional<uint16_t> AppleSMCClient::readUInt16BE(const char* key4, QString* errorOut) const
{
    const auto val = readKey(key4, errorOut);
    if (!val.has_value() || val->dataSize < 2) {
        return std::nullopt;
    }
    return static_cast<uint16_t>((static_cast<uint16_t>(val->bytes[0]) << 8) |
                                 static_cast<uint16_t>(val->bytes[1]));
}

bool AppleSMCClient::writeKey(const char* key4, const uint8_t* bytes, uint32_t dataSize, QString* errorOut)
{
#ifdef __APPLE__
    if (!bytes || dataSize == 0 || dataSize > 32) {
        if (errorOut) *errorOut = QStringLiteral("Invalid SMC write payload size.");
        return false;
    }

    uint32_t actualSize = 0;
    QString actualType;
    if (!readKeyInfo(key4, actualSize, actualType, errorOut)) {
        return false;
    }
    if (actualSize != dataSize) {
        if (errorOut) {
            *errorOut = QStringLiteral("SMC key '%1' expects %2 bytes, got %3.")
                            .arg(QString::fromLatin1(key4))
                            .arg(actualSize)
                            .arg(dataSize);
        }
        return false;
    }

    SMCKeyData_t input{};
    SMCKeyData_t output{};
    size_t outputSize = sizeof(SMCKeyData_t);

    input.key = strToFourCC(key4);
    input.keyInfo.dataSize = dataSize;
    input.data8 = kSmcCmdWriteBytes;
    std::memcpy(input.bytes, bytes, dataSize);

    const kern_return_t kr = IOConnectCallStructMethod(
        static_cast<io_connect_t>(m_connection),
        kKernelIndexSmc,
        &input,
        sizeof(SMCKeyData_t),
        &output,
        &outputSize);

    if (kr != kIOReturnSuccess || output.result != 0) {
        if (errorOut) {
            *errorOut = QStringLiteral("SMC write failed for '%1' (kr=0x%2, res=0x%3). Root privileges may be required.")
                            .arg(QString::fromLatin1(key4))
                            .arg(static_cast<uint32_t>(kr), 0, 16)
                            .arg(output.result, 0, 16);
        }
        return false;
    }
    return true;
#else
    Q_UNUSED(key4);
    Q_UNUSED(bytes);
    Q_UNUSED(dataSize);
    if (errorOut) *errorOut = QStringLiteral("AppleSMC is only available on macOS.");
    return false;
#endif
}

bool AppleSMCClient::writeFanRpm(const char* key4, int rpm, QString* errorOut)
{
    if (rpm < 0) {
        if (errorOut) *errorOut = QStringLiteral("Target RPM must be non-negative.");
        return false;
    }

    uint32_t dataSize = 0;
    QString dataType;
    if (!readKeyInfo(key4, dataSize, dataType, errorOut)) {
        return false;
    }

    if (dataType == QStringLiteral("fpe2") && dataSize == 2) {
        const uint16_t encoded = static_cast<uint16_t>(rpm << 2);
        const uint8_t payload[2] = {
            static_cast<uint8_t>((encoded >> 8) & 0xFF),
            static_cast<uint8_t>(encoded & 0xFF)
        };
        return writeKey(key4, payload, 2, errorOut);
    }

    if (dataType == QStringLiteral("flt ") && dataSize == 4) {
        const float f = static_cast<float>(rpm);
        uint8_t payload[4] = {};
        std::memcpy(payload, &f, sizeof(float));
        return writeKey(key4, payload, 4, errorOut);
    }

    if (errorOut) {
        *errorOut = QStringLiteral("Unsupported SMC fan RPM type '%1' (size %2) for key '%3'.")
                        .arg(dataType)
                        .arg(dataSize)
                        .arg(QString::fromLatin1(key4));
    }
    return false;
}

bool AppleSMCClient::writeUInt16BE(const char* key4, uint16_t value, QString* errorOut)
{
    const uint8_t payload[2] = {
        static_cast<uint8_t>((value >> 8) & 0xFF),
        static_cast<uint8_t>(value & 0xFF)
    };
    return writeKey(key4, payload, 2, errorOut);
}

} // namespace mbfcc::hardware
