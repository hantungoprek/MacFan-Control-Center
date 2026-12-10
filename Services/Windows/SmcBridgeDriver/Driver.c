/*
 * MbfccSmcBridge - Minimal Read-Only KMDF Driver for AppleSMC (ACPI\APP0001)
 *
 * Milestone 2 / Milestone 4:
 *   - Strictly READ-ONLY: exposes only IOCTL_MBFCC_GET_BRIDGE_INFO and
 *     IOCTL_MBFCC_READ_SMC_KEY.
 *   - Requires Windows Driver Kit (WDK) 10/11 to compile into a .sys binary
 *     and test-signing (or EV code signing) to load on Windows x64.
 */

#include <ntddk.h>
#include <wdf.h>
#include "MbfccSmcIoctl.h"

#define SMC_PORT_DATA      0x00
#define SMC_PORT_CMD       0x04
#define SMC_CMD_READ_BYTES 0x05
#define SMC_CMD_READ_INFO  0x09

#define SMC_STATUS_IBF     0x02
#define SMC_STATUS_OBF     0x01

typedef struct _DEVICE_CONTEXT {
    PUCHAR ioBase;
    USHORT ioPortBase;
    USHORT ioPortLength;
    WDFSPINLOCK smcLock;
} DEVICE_CONTEXT, *PDEVICE_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(DEVICE_CONTEXT, GetDeviceContext)

DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD MbfccEvtDeviceAdd;
EVT_WDF_DEVICE_PREPARE_HARDWARE MbfccEvtPrepareHardware;
EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL MbfccEvtIoDeviceControl;

static NTSTATUS SmcWaitStatusClear(USHORT portBase, UCHAR mask)
{
    for (ULONG i = 0; i < 10000; ++i) {
        UCHAR st = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
        if ((st & mask) == 0) {
            return STATUS_SUCCESS;
        }
        KeStallExecutionProcessor(10);
    }
    return STATUS_IO_TIMEOUT;
}

static NTSTATUS SmcWaitStatusSet(USHORT portBase, UCHAR mask)
{
    for (ULONG i = 0; i < 10000; ++i) {
        UCHAR st = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
        if ((st & mask) != 0) {
            return STATUS_SUCCESS;
        }
        KeStallExecutionProcessor(10);
    }
    return STATUS_IO_TIMEOUT;
}

static NTSTATUS SmcWriteByte(USHORT portBase, USHORT offset, UCHAR val)
{
    NTSTATUS st = SmcWaitStatusClear(portBase, SMC_STATUS_IBF);
    if (!NT_SUCCESS(st)) return st;
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + offset), val);
    return STATUS_SUCCESS;
}

static NTSTATUS SmcReadByte(USHORT portBase, USHORT offset, PUCHAR outVal)
{
    NTSTATUS st = SmcWaitStatusSet(portBase, SMC_STATUS_OBF);
    if (!NT_SUCCESS(st)) return st;
    *outVal = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + offset));
    return STATUS_SUCCESS;
}

static NTSTATUS SmcReadKeyInternal(PDEVICE_CONTEXT ctx, const char key[4], MBFCC_SMC_READ_RESPONSE* resp)
{
    NTSTATUS st;
    UCHAR dataSize = 0;
    UCHAR typeBytes[4] = {0};
    UCHAR attrByte = 0;

    RtlZeroMemory(resp, sizeof(*resp));
    if (ctx->ioPortBase == 0) {
        resp->status = 1;
        return STATUS_DEVICE_NOT_READY;
    }

    WdfSpinLockAcquire(ctx->smcLock);

    // Drain any stale OBF byte before issuing a new SMC command
    for (int d = 0; d < 32; ++d) {
        UCHAR stPort = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(ctx->ioPortBase + SMC_PORT_CMD));
        if ((stPort & SMC_STATUS_OBF) == 0) {
            break;
        }
        (void)READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(ctx->ioPortBase + SMC_PORT_DATA));
    }

    // 1. Query key info (6 bytes: size, 4CC type, attributes)
    st = SmcWriteByte(ctx->ioPortBase, SMC_PORT_CMD, SMC_CMD_READ_INFO);
    if (!NT_SUCCESS(st)) goto done;
    for (int i = 0; i < 4; ++i) {
        st = SmcWriteByte(ctx->ioPortBase, SMC_PORT_DATA, (UCHAR)key[i]);
        if (!NT_SUCCESS(st)) goto done;
    }
    st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &dataSize);
    if (!NT_SUCCESS(st)) goto done;
    for (int i = 0; i < 4; ++i) {
        st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &typeBytes[i]);
        if (!NT_SUCCESS(st)) goto done;
    }
    st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &attrByte);
    if (!NT_SUCCESS(st)) goto done;

    if (dataSize > 32) {
        st = STATUS_BUFFER_OVERFLOW;
        goto done;
    }

    // 2. Read key bytes
    st = SmcWriteByte(ctx->ioPortBase, SMC_PORT_CMD, SMC_CMD_READ_BYTES);
    if (!NT_SUCCESS(st)) goto done;
    for (int i = 0; i < 4; ++i) {
        st = SmcWriteByte(ctx->ioPortBase, SMC_PORT_DATA, (UCHAR)key[i]);
        if (!NT_SUCCESS(st)) goto done;
    }
    st = SmcWriteByte(ctx->ioPortBase, SMC_PORT_DATA, dataSize);
    if (!NT_SUCCESS(st)) goto done;

    for (UCHAR i = 0; i < dataSize; ++i) {
        st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &resp->bytes[i]);
        if (!NT_SUCCESS(st)) goto done;
    }

    resp->status = 0;
    resp->dataSize = dataSize;
    RtlCopyMemory(resp->dataType, typeBytes, 4);
    resp->dataType[4] = '\0';

done:
    WdfSpinLockRelease(ctx->smcLock);
    if (!NT_SUCCESS(st)) {
        resp->status = 2;
    }
    return st;
}

NTSTATUS DriverEntry(_In_ PDRIVER_OBJECT DriverObject, _In_ PUNICODE_STRING RegistryPath)
{
    WDF_DRIVER_CONFIG config;
    WDF_DRIVER_CONFIG_INIT(&config, MbfccEvtDeviceAdd);
    return WdfDriverCreate(DriverObject, RegistryPath, WDF_NO_OBJECT_ATTRIBUTES, &config, WDF_NO_HANDLE);
}

NTSTATUS MbfccEvtDeviceAdd(_In_ WDFDRIVER Driver, _Inout_ PWDFDEVICE_INIT DeviceInit)
{
    UNREFERENCED_PARAMETER(Driver);

    WDF_PNPPOWER_EVENT_CALLBACKS pnpCallbacks;
    WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&pnpCallbacks);
    pnpCallbacks.EvtDevicePrepareHardware = MbfccEvtPrepareHardware;
    WdfDeviceInitSetPnpPowerEventCallbacks(DeviceInit, &pnpCallbacks);

    WDF_OBJECT_ATTRIBUTES attrs;
    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&attrs, DEVICE_CONTEXT);

    WDFDEVICE device;
    NTSTATUS st = WdfDeviceCreate(&DeviceInit, &attrs, &device);
    if (!NT_SUCCESS(st)) return st;

    PDEVICE_CONTEXT ctx = GetDeviceContext(device);
    RtlZeroMemory(ctx, sizeof(*ctx));
    st = WdfSpinLockCreate(WDF_NO_OBJECT_ATTRIBUTES, &ctx->smcLock);
    if (!NT_SUCCESS(st)) return st;

    UNICODE_STRING symLink;
    RtlInitUnicodeString(&symLink, MBFCC_SMC_DOS_DEVICE_NAME);
    st = WdfDeviceCreateSymbolicLink(device, &symLink);
    if (!NT_SUCCESS(st)) return st;

    WDF_IO_QUEUE_CONFIG queueConfig;
    WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&queueConfig, WdfIoQueueDispatchSequential);
    queueConfig.EvtIoDeviceControl = MbfccEvtIoDeviceControl;

    return WdfIoQueueCreate(device, &queueConfig, WDF_NO_OBJECT_ATTRIBUTES, WDF_NO_HANDLE);
}

NTSTATUS MbfccEvtPrepareHardware(
    _In_ WDFDEVICE Device,
    _In_ WDFCMRESLIST ResourcesRaw,
    _In_ WDFCMRESLIST ResourcesTranslated)
{
    UNREFERENCED_PARAMETER(ResourcesRaw);
    PDEVICE_CONTEXT ctx = GetDeviceContext(Device);

    ULONG count = WdfCmResourceListGetCount(ResourcesTranslated);
    for (ULONG i = 0; i < count; ++i) {
        PCM_PARTIAL_RESOURCE_DESCRIPTOR desc = WdfCmResourceListGetDescriptor(ResourcesTranslated, i);
        if (desc->Type == CmResourceTypePort && desc->u.Port.Length >= 0x10) {
            ctx->ioPortBase = (USHORT)desc->u.Port.Start.LowPart;
            ctx->ioPortLength = (USHORT)desc->u.Port.Length;
            break;
        }
    }
    if (ctx->ioPortBase == 0) {
        // Root-enumerated fallback for verified Intel MacBook AppleSMC I/O window (0x300-0x31F)
        ctx->ioPortBase = 0x0300;
        ctx->ioPortLength = 0x0020;
    }
    return STATUS_SUCCESS;
}

VOID MbfccEvtIoDeviceControl(
    _In_ WDFQUEUE Queue,
    _In_ WDFREQUEST Request,
    _In_ size_t OutputBufferLength,
    _In_ size_t InputBufferLength,
    _In_ ULONG IoControlCode)
{
    WDFDEVICE device = WdfIoQueueGetDevice(Queue);
    PDEVICE_CONTEXT ctx = GetDeviceContext(device);
    NTSTATUS st = STATUS_INVALID_DEVICE_REQUEST;
    size_t bytesReturned = 0;

    if (IoControlCode == IOCTL_MBFCC_GET_BRIDGE_INFO) {
        if (OutputBufferLength < sizeof(MBFCC_BRIDGE_INFO)) {
            st = STATUS_BUFFER_TOO_SMALL;
        } else {
            MBFCC_BRIDGE_INFO* outInfo = NULL;
            st = WdfRequestRetrieveOutputBuffer(Request, sizeof(MBFCC_BRIDGE_INFO), (PVOID*)&outInfo, NULL);
            if (NT_SUCCESS(st)) {
                outInfo->protocolVersion = 1;
                outInfo->readOnlyOnly = 1;
                outInfo->smcIoBase = ctx->ioPortBase;
                outInfo->smcIoLength = ctx->ioPortLength;
                bytesReturned = sizeof(MBFCC_BRIDGE_INFO);
            }
        }
    } else if (IoControlCode == IOCTL_MBFCC_READ_SMC_KEY) {
        if (InputBufferLength < sizeof(MBFCC_SMC_READ_REQUEST) || OutputBufferLength < sizeof(MBFCC_SMC_READ_RESPONSE)) {
            st = STATUS_BUFFER_TOO_SMALL;
        } else {
            MBFCC_SMC_READ_REQUEST* req = NULL;
            MBFCC_SMC_READ_RESPONSE* resp = NULL;
            st = WdfRequestRetrieveInputBuffer(Request, sizeof(MBFCC_SMC_READ_REQUEST), (PVOID*)&req, NULL);
            if (NT_SUCCESS(st)) {
                st = WdfRequestRetrieveOutputBuffer(Request, sizeof(MBFCC_SMC_READ_RESPONSE), (PVOID*)&resp, NULL);
            }
            if (NT_SUCCESS(st)) {
                st = SmcReadKeyInternal(ctx, req->key, resp);
                if (NT_SUCCESS(st)) {
                    bytesReturned = sizeof(MBFCC_SMC_READ_RESPONSE);
                }
            }
        }
    }

    WdfRequestCompleteWithInformation(Request, st, bytesReturned);
}
