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

#pragma pack(push, 1)

typedef struct _MBFCC_BRIDGE_INFO {
    mbfcc_u32 protocolVersion;   // 1
    mbfcc_u32 readOnlyOnly;      // Always 1 in Milestone 2/4
    mbfcc_u16 smcIoBase;         // Expected 0x0300 on Intel MacBookPro14,3
    mbfcc_u16 smcIoLength;       // Expected 0x20 (32 bytes)
} MBFCC_BRIDGE_INFO;

typedef struct _MBFCC_SMC_READ_REQUEST {
    char key[4];                // 4-char AppleSMC key, e.g. "TC0P", "F0Ac"
} MBFCC_SMC_READ_REQUEST;

typedef struct _MBFCC_SMC_READ_RESPONSE {
    mbfcc_u8 status;             // 0 = OK, non-zero = SMC/protocol error
    mbfcc_u8 dataSize;           // 0..32
    char dataType[5];            // Null-terminated 4-char type, e.g. "sp78", "fpe2"
    mbfcc_u8 bytes[32];
} MBFCC_SMC_READ_RESPONSE;

#pragma pack(pop)
