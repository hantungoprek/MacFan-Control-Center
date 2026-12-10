#include "Hardware/macOS/AppleSMC/AppleSMCClient.h"

#ifdef __APPLE__
#include <IOKit/IOKitLib.h>
#include <cstring>

namespace {

constexpr uint32_t kKernelIndexSmc = 2;
constexpr uint8_t kSmcCmdReadBytes = 5;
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

std::optional<SmcValue> AppleSMCClient::readKey(const char* key4, QString* errorOut) const
{
#ifdef __APPLE__
    if (m_connection == 0 || !key4 || std::strlen(key4) != 4) {
        if (errorOut) *errorOut = QStringLiteral("SMC not open or invalid 4-char key.");
        return std::nullopt;
    }

    SMCKeyData_t input{};
    SMCKeyData_t output{};
    size_t outputSize = sizeof(SMCKeyData_t);

    input.key = strToFourCC(key4);
    input.data8 = kSmcCmdReadKeyInfo;

    kern_return_t kr = IOConnectCallStructMethod(
        static_cast<io_connect_t>(m_connection),
        kKernelIndexSmc,
        &input,
        sizeof(SMCKeyData_t),
        &output,
        &outputSize);

    if (kr != kIOReturnSuccess) {
        if (errorOut) *errorOut = QStringLiteral("SMC key info read failed.");
        return std::nullopt;
    }

    SmcValue val;
    val.dataSize = output.keyInfo.dataSize;
    val.dataType = fourCCToStr(output.keyInfo.dataType);

    std::memset(&input, 0, sizeof(input));
    std::memset(&output, 0, sizeof(output));
    outputSize = sizeof(SMCKeyData_t);

    input.key = strToFourCC(key4);
    input.keyInfo.dataSize = val.dataSize;
    input.data8 = kSmcCmdReadBytes;

    kr = IOConnectCallStructMethod(
        static_cast<io_connect_t>(m_connection),
        kKernelIndexSmc,
        &input,
        sizeof(SMCKeyData_t),
        &output,
        &outputSize);

    if (kr != kIOReturnSuccess) {
        if (errorOut) *errorOut = QStringLiteral("SMC byte read failed.");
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

} // namespace mbfcc::hardware
