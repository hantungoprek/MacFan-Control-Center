#pragma once

#ifdef _KERNEL_MODE
#include <ntddk.h>
typedef UINT32 mbfcc_u32;
typedef UINT16 mbfcc_u16;
typedef UINT8  mbfcc_u8;
#else
#include <windows.h>
#include <winioctl.h>
#include <stdint.h>
typedef uint32_t mbfcc_u32;
typedef uint16_t mbfcc_u16;
typedef uint8_t  mbfcc_u8;
#endif

// Device name & symbolic link for the read-only MacBook Fan Control Center SMC bridge
#define MBFCC_SMC_DEVICE_NAME     L"\\Device\\MbfccSmcBridge"
#define MBFCC_SMC_DOS_DEVICE_NAME L"\\DosDevices\\MbfccSmcBridge"
#define MBFCC_SMC_USER_PATH       L"\\\\.\\MbfccSmcBridge"

#define FILE_DEVICE_MBFCC_SMC 0x8000u

// Read-only IOCTLs (Milestone 2 / Milestone 4)
#define IOCTL_MBFCC_GET_BRIDGE_INFO \
    CTL_CODE(FILE_DEVICE_MBFCC_SMC, 0x800, METHOD_BUFFERED, FILE_READ_ACCESS)

#define IOCTL_MBFCC_READ_SMC_KEY \
    CTL_CODE(FILE_DEVICE_MBFCC_SMC, 0x801, METHOD_BUFFERED, FILE_READ_ACCESS)

#define IOCTL_MBFCC_PROBE_DIAG \
    CTL_CODE(FILE_DEVICE_MBFCC_SMC, 0x802, METHOD_BUFFERED, FILE_READ_ACCESS)

// Restricted write IOCTL (Milestone 5): kernel strictly allowlists FS! , F0Tg, F1Tg
// and enforces hardware [minRpm, maxRpm] bounds before any write.
#define IOCTL_MBFCC_WRITE_SMC_KEY \
    CTL_CODE(FILE_DEVICE_MBFCC_SMC, 0x803, METHOD_BUFFERED, FILE_WRITE_ACCESS)

#pragma pack(push, 1)

typedef struct _MBFCC_SMC_WRITE_REQUEST {
    char key[4];                // Allowlisted only: "FS! ", "F0Tg", "F1Tg"
    mbfcc_u8 dataSize;          // Must be 2 for all allowlisted keys
    mbfcc_u8 bytes[32];
} MBFCC_SMC_WRITE_REQUEST;

typedef struct _MBFCC_SMC_WRITE_RESPONSE {
    mbfcc_u8 status;            // 0 = OK, 1 = blocked/invalid, 2 = SMC/IO error, 3 = RPM out of bounds
    mbfcc_u8 smcErr31E;
    mbfcc_u8 port304;
    mbfcc_u8 step;
} MBFCC_SMC_WRITE_RESPONSE;

typedef struct _MBFCC_DIAG_PROBE {
    mbfcc_u8  pioFNumStatus;     // 0 = OK
    mbfcc_u8  pioFNumVal;
    mbfcc_u8  pioFNumErr31E;
    mbfcc_u8  pioFNumPort304;
    mbfcc_u8  pioHashKeyStatus;  // 0 = OK
    mbfcc_u8  pioHashKeyBytes[4];
    mbfcc_u8  pioHashKeyErr31E;
    mbfcc_u8  pioIdx0Status;     // 0 = OK
    mbfcc_u8  pioIdx0Bytes[4];
    mbfcc_u8  pioIdx0Err31E;
    mbfcc_u8  mmioMapped;        // 1 if MmMapIoSpace(0xFEF00000) succeeded
    mbfcc_u8  mmioStatus4005;
    mbfcc_u32 mmioData0;
    mbfcc_u32 mmioReg78;
} MBFCC_DIAG_PROBE;

typedef struct _MBFCC_BRIDGE_INFO {
    mbfcc_u32 protocolVersion;   // 1
    mbfcc_u32 readOnlyOnly;      // Always 1 in Milestone 2/4
    mbfcc_u16 smcIoBase;         // Expected 0x0300 on Intel MacBookPro14,3
    mbfcc_u16 smcIoLength;       // Expected 0x20 (32 bytes)
} MBFCC_BRIDGE_INFO;

typedef struct _MBFCC_SMC_READ_REQUEST {
    char key[4];                // 4-char AppleSMC key, e.g. "TC0P", "F0Ac"
    mbfcc_u8 expectedSize;      // 0 = query key info (0x13); >0 = direct PIO read (0x10)
    char expectedType[5];       // Optional 4CC type, e.g. "sp78", "fpe2", "ui8 "
} MBFCC_SMC_READ_REQUEST;

typedef struct _MBFCC_SMC_READ_RESPONSE {
    mbfcc_u8 status;             // 0 = OK, non-zero = SMC/protocol error
    mbfcc_u8 dataSize;           // 0..32
    char dataType[5];            // Null-terminated 4-char type, e.g. "sp78", "fpe2"
    mbfcc_u8 bytes[32];
} MBFCC_SMC_READ_RESPONSE;

#pragma pack(pop)
