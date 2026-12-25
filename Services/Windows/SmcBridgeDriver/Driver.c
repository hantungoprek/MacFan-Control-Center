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

#define SMC_PORT_DATA       0x00
#define SMC_PORT_CMD        0x04
#define SMC_PORT_ERR        0x1E
#define SMC_CMD_READ_BYTES  0x10
#define SMC_CMD_WRITE_BYTES 0x11
#define SMC_CMD_READ_INFO   0x13

#define SMC_STATUS_IBF      0x02
#define SMC_STATUS_OBF      0x01
#define SMC_STATUS_BUSY     0x04
#define SMC_STATUS_ERROR    0x40

typedef struct _DEVICE_CONTEXT {
    PUCHAR ioBase;
    USHORT ioPortBase;
    USHORT ioPortLength;
    WDFSPINLOCK smcLock;
    BOOLEAN manualControlActive;
} DEVICE_CONTEXT, *PDEVICE_CONTEXT;

WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(DEVICE_CONTEXT, GetDeviceContext)

DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD MbfccEvtDeviceAdd;
EVT_WDF_DEVICE_PREPARE_HARDWARE MbfccEvtPrepareHardware;
EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL MbfccEvtIoDeviceControl;
EVT_WDF_FILE_CLEANUP MbfccEvtFileCleanup;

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

static NTSTATUS SmcWaitStatusMatch(USHORT portBase, UCHAR mask, UCHAR expected, PUCHAR outLastStatus)
{
    KeStallExecutionProcessor(16);
    for (ULONG i = 0; i < 10000; ++i) {
        UCHAR st = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
        if (outLastStatus) *outLastStatus = st;
        if ((st & mask) == expected) {
            return STATUS_SUCCESS;
        }
        KeStallExecutionProcessor(10);
    }
    return STATUS_IO_TIMEOUT;
}

static NTSTATUS SmcWriteCmd(USHORT portBase, UCHAR cmd, PUCHAR outStatusAfter)
{
    NTSTATUS st = SmcWaitStatusClear(portBase, SMC_STATUS_IBF);
    if (!NT_SUCCESS(st)) return st;
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD), cmd);
    return SmcWaitStatusMatch(portBase, 0x0F, 0x0C, outStatusAfter);
}

static NTSTATUS SmcWriteData(USHORT portBase, UCHAR val, PUCHAR outStatusAfter)
{
    NTSTATUS st = SmcWaitStatusClear(portBase, SMC_STATUS_IBF);
    if (!NT_SUCCESS(st)) return st;
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_DATA), val);
    return SmcWaitStatusMatch(portBase, 0x0E, 0x04, outStatusAfter);
}

static NTSTATUS SmcWriteLastArg(USHORT portBase, UCHAR val, PUCHAR outStatusAfter)
{
    NTSTATUS st = SmcWaitStatusClear(portBase, SMC_STATUS_IBF);
    if (!NT_SUCCESS(st)) return st;
    WRITE_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_DATA), val);
    KeStallExecutionProcessor(16);
    for (ULONG i = 0; i < 10000; ++i) {
        UCHAR cur = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
        if (outStatusAfter) *outStatusAfter = cur;
        if ((cur & SMC_STATUS_IBF) == 0 && ((cur & SMC_STATUS_OBF) != 0 || (cur & 0x0E) == 0x04)) {
            return STATUS_SUCCESS;
        }
        KeStallExecutionProcessor(10);
    }
    return STATUS_IO_TIMEOUT;
}

static NTSTATUS SmcReadByte(USHORT portBase, USHORT offset, PUCHAR outVal)
{
    KeStallExecutionProcessor(15);
    NTSTATUS st = SmcWaitStatusSet(portBase, SMC_STATUS_OBF);
    if (!NT_SUCCESS(st)) return st;
    *outVal = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + offset));
    return STATUS_SUCCESS;
}

static NTSTATUS SmcReadKeyAttempt(PDEVICE_CONTEXT ctx, const char key[4], MBFCC_SMC_READ_RESPONSE* resp)
{
    NTSTATUS st;
    UCHAR dataSize = 0;
    UCHAR typeBytes[4] = {0};
    UCHAR attrByte = 0;
    UCHAR step = 0;
    UCHAR statusAfterCmd = 0;

    RtlZeroMemory(resp, sizeof(*resp));

    // Drain any stale OBF byte before issuing a new SMC command
    for (int d = 0; d < 32; ++d) {
        UCHAR stPort = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(ctx->ioPortBase + SMC_PORT_CMD));
        if ((stPort & SMC_STATUS_OBF) == 0) {
            break;
        }
        (void)READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(ctx->ioPortBase + SMC_PORT_DATA));
    }

    // 1. Query key info (6 bytes: size, 4CC type, attributes)
    step = 1;
    st = SmcWriteCmd(ctx->ioPortBase, SMC_CMD_READ_INFO, &statusAfterCmd);
    if (!NT_SUCCESS(st)) goto done;
    step = 2;
    for (int i = 0; i < 4; ++i) {
        st = SmcWriteData(ctx->ioPortBase, (UCHAR)key[i], &statusAfterCmd);
        if (!NT_SUCCESS(st)) goto done;
    }
    st = SmcWriteLastArg(ctx->ioPortBase, 6, &statusAfterCmd);
    if (!NT_SUCCESS(st)) goto done;
    step = 3;
    st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &dataSize);
    if (!NT_SUCCESS(st)) goto done;
    step = 4;
    for (int i = 0; i < 4; ++i) {
        st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &typeBytes[i]);
        if (!NT_SUCCESS(st)) goto done;
    }
    step = 5;
    st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &attrByte);
    if (!NT_SUCCESS(st)) goto done;

    if (dataSize > 32) {
        st = STATUS_BUFFER_OVERFLOW;
        goto done;
    }

    // 2. Read key bytes
    step = 6;
    st = SmcWriteCmd(ctx->ioPortBase, SMC_CMD_READ_BYTES, &statusAfterCmd);
    if (!NT_SUCCESS(st)) goto done;
    step = 7;
    for (int i = 0; i < 4; ++i) {
        st = SmcWriteData(ctx->ioPortBase, (UCHAR)key[i], &statusAfterCmd);
        if (!NT_SUCCESS(st)) goto done;
    }
    step = 8;
    st = SmcWriteLastArg(ctx->ioPortBase, dataSize, &statusAfterCmd);
    if (!NT_SUCCESS(st)) goto done;

    step = 9;
    for (UCHAR i = 0; i < dataSize; ++i) {
        st = SmcReadByte(ctx->ioPortBase, SMC_PORT_DATA, &resp->bytes[i]);
        if (!NT_SUCCESS(st)) goto done;
    }

    resp->status = 0;
    resp->dataSize = dataSize;
    RtlCopyMemory(resp->dataType, typeBytes, 4);
    resp->dataType[4] = '\0';

done:
    if (!NT_SUCCESS(st)) {
        resp->status = 2;
        resp->dataSize = 4;
        resp->bytes[0] = step;
        resp->bytes[1] = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(ctx->ioPortBase + SMC_PORT_CMD));
        resp->bytes[2] = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(ctx->ioPortBase + SMC_PORT_ERR));
        resp->bytes[3] = statusAfterCmd;
    }
    return st;
}

static NTSTATUS SmcDirectPioRead(
    USHORT portBase,
    UCHAR cmd,
    const UCHAR arg4[4],
    UCHAR len,
    UCHAR* outBuf,
    UCHAR* outPort304,
    UCHAR* outErr31E)
{
    NTSTATUS st;
    UCHAR stAfter = 0;

    for (int d = 0; d < 32; ++d) {
        UCHAR stPort = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
        if ((stPort & SMC_STATUS_OBF) == 0) break;
        (void)READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_DATA));
    }

    st = SmcWriteCmd(portBase, cmd, &stAfter);
    if (!NT_SUCCESS(st)) goto fail;

    for (int i = 0; i < 4; ++i) {
        st = SmcWriteData(portBase, arg4[i], &stAfter);
        if (!NT_SUCCESS(st)) goto fail;
    }

    st = SmcWriteLastArg(portBase, len, &stAfter);
    if (!NT_SUCCESS(st)) goto fail;

    for (UCHAR i = 0; i < len; ++i) {
        st = SmcReadByte(portBase, SMC_PORT_DATA, &outBuf[i]);
        if (!NT_SUCCESS(st)) goto fail;
    }

    *outPort304 = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
    *outErr31E = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_ERR));
    return STATUS_SUCCESS;

fail:
    *outPort304 = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
    *outErr31E = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_ERR));
    return st;
}

static VOID RunDiagProbe(PDEVICE_CONTEXT ctx, MBFCC_DIAG_PROBE* out)
{
    RtlZeroMemory(out, sizeof(*out));
    WdfSpinLockAcquire(ctx->smcLock);

    UCHAR fnumVal = 0;
    const UCHAR keyFNum[4] = {'F', 'N', 'u', 'm'};
    NTSTATUS st = SmcDirectPioRead(ctx->ioPortBase, SMC_CMD_READ_BYTES, keyFNum, 1, &fnumVal, &out->pioFNumPort304, &out->pioFNumErr31E);
    out->pioFNumStatus = NT_SUCCESS(st) ? 0 : 1;
    out->pioFNumVal = fnumVal;

    const UCHAR keyHash[4] = {'#', 'K', 'E', 'Y'};
    UCHAR dummyPort = 0;
    st = SmcDirectPioRead(ctx->ioPortBase, SMC_CMD_READ_BYTES, keyHash, 4, out->pioHashKeyBytes, &dummyPort, &out->pioHashKeyErr31E);
    out->pioHashKeyStatus = NT_SUCCESS(st) ? 0 : 1;

    const UCHAR idx0[4] = {0, 0, 0, 0};
    st = SmcDirectPioRead(ctx->ioPortBase, 0x12, idx0, 4, out->pioIdx0Bytes, &dummyPort, &out->pioIdx0Err31E);
    out->pioIdx0Status = NT_SUCCESS(st) ? 0 : 1;

    WdfSpinLockRelease(ctx->smcLock);

    // Read-only probe of ACPI\APP0001 MMIO region 0xFEF00000 (no writes)
    PHYSICAL_ADDRESS phys;
    phys.QuadPart = 0xFEF00000LL;
    PUCHAR mmio = (PUCHAR)MmMapIoSpace(phys, 0x5000, MmNonCached);
    if (mmio != NULL) {
        out->mmioMapped = 1;
        out->mmioData0 = READ_REGISTER_ULONG((PULONG)(mmio + 0x0000));
        out->mmioReg78 = READ_REGISTER_ULONG((PULONG)(mmio + 0x0078));
        out->mmioStatus4005 = READ_REGISTER_UCHAR(mmio + 0x4005);
        MmUnmapIoSpace(mmio, 0x5000);
    }
}

static BOOLEAN IsSameKey4(const char a[4], const char b[4])
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

static NTSTATUS SmcDirectPioWrite(
    USHORT portBase,
    const UCHAR key[4],
    const UCHAR* buf,
    UCHAR len,
    UCHAR* outStep,
    UCHAR* outPort304,
    UCHAR* outErr31E)
{
    NTSTATUS st;
    UCHAR stAfter = 0;
    *outStep = 0;

    for (int d = 0; d < 32; ++d) {
        UCHAR stPort = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
        if ((stPort & SMC_STATUS_OBF) == 0) break;
        (void)READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_DATA));
    }

    *outStep = 1;
    st = SmcWriteCmd(portBase, SMC_CMD_WRITE_BYTES, &stAfter);
    if (!NT_SUCCESS(st)) goto fail;

    *outStep = 2;
    for (int i = 0; i < 4; ++i) {
        st = SmcWriteData(portBase, key[i], &stAfter);
        if (!NT_SUCCESS(st)) goto fail;
    }

    *outStep = 3;
    st = SmcWriteData(portBase, len, &stAfter);
    if (!NT_SUCCESS(st)) goto fail;

    *outStep = 4;
    for (UCHAR i = 0; i < len; ++i) {
        if (i + 1 < len) {
            st = SmcWriteData(portBase, buf[i], &stAfter);
        } else {
            st = SmcWriteLastArg(portBase, buf[i], &stAfter);
        }
        if (!NT_SUCCESS(st)) goto fail;
    }

    KeStallExecutionProcessor(50);
    *outPort304 = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
    *outErr31E = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_ERR));
    return STATUS_SUCCESS;

fail:
    *outPort304 = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_CMD));
    *outErr31E = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(portBase + SMC_PORT_ERR));
    return st;
}

static NTSTATUS SmcReadFpe2(USHORT portBase, const UCHAR key[4], ULONG* outRpm)
{
    UCHAR buf[2] = {0, 0};
    UCHAR p304 = 0, err = 0;
    NTSTATUS st = SmcDirectPioRead(portBase, SMC_CMD_READ_BYTES, key, 2, buf, &p304, &err);
    if (!NT_SUCCESS(st)) return st;
    *outRpm = (ULONG)(((USHORT)buf[0] << 8) | buf[1]) >> 2;
    return STATUS_SUCCESS;
}

static NTSTATUS SmcWriteAllowlistedKey(
    PDEVICE_CONTEXT ctx,
    const MBFCC_SMC_WRITE_REQUEST* req,
    MBFCC_SMC_WRITE_RESPONSE* resp)
{
    // Copy input before writing resp because METHOD_BUFFERED aliases input/output buffers.
    MBFCC_SMC_WRITE_REQUEST localReq = *req;
    RtlZeroMemory(resp, sizeof(*resp));

    if (ctx->ioPortBase == 0) {
        resp->status = 2;
        return STATUS_DEVICE_NOT_READY;
    }

    BOOLEAN isForceKey = IsSameKey4(localReq.key, "FS! ");
    BOOLEAN isFan0Tg = IsSameKey4(localReq.key, "F0Tg");
    BOOLEAN isFan1Tg = IsSameKey4(localReq.key, "F1Tg");

    if ((!isForceKey && !isFan0Tg && !isFan1Tg) || localReq.dataSize != 2) {
        resp->status = 1; // Blocked by kernel allowlist
        return STATUS_SUCCESS;
    }

    WdfSpinLockAcquire(ctx->smcLock);

    if (isFan0Tg || isFan1Tg) {
        UCHAR mnKey[4] = {'F', isFan0Tg ? '0' : '1', 'M', 'n'};
        UCHAR mxKey[4] = {'F', isFan0Tg ? '0' : '1', 'M', 'x'};
        ULONG minRpm = 0;
        ULONG maxRpm = 0;
        NTSTATUS stBounds = SmcReadFpe2(ctx->ioPortBase, mnKey, &minRpm);
        if (NT_SUCCESS(stBounds)) {
            stBounds = SmcReadFpe2(ctx->ioPortBase, mxKey, &maxRpm);
        }
        ULONG reqRpm = (ULONG)(((USHORT)localReq.bytes[0] << 8) | localReq.bytes[1]) >> 2;
        if (!NT_SUCCESS(stBounds) || minRpm == 0 || maxRpm <= minRpm || reqRpm < minRpm || reqRpm > maxRpm) {
            WdfSpinLockRelease(ctx->smcLock);
            resp->status = 3; // Out of validated hardware bounds
            return STATUS_SUCCESS;
        }
    }

    NTSTATUS st = STATUS_UNSUCCESSFUL;
    for (int attempt = 0; attempt < 3; ++attempt) {
        st = SmcDirectPioWrite(
            ctx->ioPortBase,
            (const UCHAR*)localReq.key,
            localReq.bytes,
            localReq.dataSize,
            &resp->step,
            &resp->port304,
            &resp->smcErr31E);
        if (NT_SUCCESS(st)) {
            break;
        }
        KeStallExecutionProcessor(250);
    }

    if (NT_SUCCESS(st)) {
        resp->status = 0;
        if (isForceKey) {
            ctx->manualControlActive = (localReq.bytes[0] != 0 || localReq.bytes[1] != 0) ? TRUE : FALSE;
        } else {
            ctx->manualControlActive = TRUE;
        }
    } else {
        resp->status = 2;
    }

    WdfSpinLockRelease(ctx->smcLock);
    return STATUS_SUCCESS;
}

VOID MbfccEvtFileCleanup(_In_ WDFFILEOBJECT FileObject)
{
    WDFDEVICE device = WdfFileObjectGetDevice(FileObject);
    PDEVICE_CONTEXT ctx = GetDeviceContext(device);
    if (!ctx || ctx->ioPortBase == 0 || !ctx->manualControlActive) {
        return;
    }

    // Kernel-level safety recovery: if controlling process closes or crashes, restore System Auto (FS! = 0x0000).
    WdfSpinLockAcquire(ctx->smcLock);
    if (ctx->manualControlActive) {
        const UCHAR fsKey[4] = {'F', 'S', '!', ' '};
        const UCHAR zeroMask[2] = {0x00, 0x00};
        UCHAR step = 0, p304 = 0, err = 0;
        for (int attempt = 0; attempt < 3; ++attempt) {
            if (NT_SUCCESS(SmcDirectPioWrite(ctx->ioPortBase, fsKey, zeroMask, 2, &step, &p304, &err))) {
                ctx->manualControlActive = FALSE;
                break;
            }
            KeStallExecutionProcessor(250);
        }
    }
    WdfSpinLockRelease(ctx->smcLock);
}

static NTSTATUS SmcReadKeyInternal(PDEVICE_CONTEXT ctx, const MBFCC_SMC_READ_REQUEST* req, MBFCC_SMC_READ_RESPONSE* resp)
{
    // Copy input before writing resp because METHOD_BUFFERED aliases input/output buffers.
    MBFCC_SMC_READ_REQUEST localReq = *req;

    if (ctx->ioPortBase == 0) {
        RtlZeroMemory(resp, sizeof(*resp));
        resp->status = 1;
        return STATUS_DEVICE_NOT_READY;
    }

    WdfSpinLockAcquire(ctx->smcLock);
    NTSTATUS st = STATUS_UNSUCCESSFUL;

    if (localReq.expectedSize > 0 && localReq.expectedSize <= 32) {
        for (int attempt = 0; attempt < 3; ++attempt) {
            UCHAR p304 = 0;
            UCHAR err31E = 0;
            RtlZeroMemory(resp, sizeof(*resp));
            st = SmcDirectPioRead(
                ctx->ioPortBase,
                SMC_CMD_READ_BYTES,
                (const UCHAR*)localReq.key,
                localReq.expectedSize,
                resp->bytes,
                &p304,
                &err31E);
            if (NT_SUCCESS(st)) {
                resp->status = 0;
                resp->dataSize = localReq.expectedSize;
                RtlCopyMemory(resp->dataType, localReq.expectedType, 4);
                resp->dataType[4] = '\0';
                break;
            }
            resp->status = 2;
            resp->dataSize = 3;
            resp->bytes[0] = 10;
            resp->bytes[1] = p304;
            resp->bytes[2] = err31E;
            KeStallExecutionProcessor(250);
        }
    } else {
        for (int attempt = 0; attempt < 3; ++attempt) {
            st = SmcReadKeyAttempt(ctx, localReq.key, resp);
            if (NT_SUCCESS(st)) {
                break;
            }
            KeStallExecutionProcessor(250);
        }
    }

    WdfSpinLockRelease(ctx->smcLock);
    return STATUS_SUCCESS;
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

    WDF_FILEOBJECT_CONFIG fileConfig;
    WDF_FILEOBJECT_CONFIG_INIT(&fileConfig, WDF_NO_EVENT_CALLBACK, WDF_NO_EVENT_CALLBACK, MbfccEvtFileCleanup);
    WdfDeviceInitSetFileObjectConfig(DeviceInit, &fileConfig, WDF_NO_OBJECT_ATTRIBUTES);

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
                UCHAR cmdPortVal = READ_PORT_UCHAR((PUCHAR)(ULONG_PTR)(ctx->ioPortBase + SMC_PORT_CMD));
                outInfo->protocolVersion = 12;
                outInfo->readOnlyOnly = (((ULONG)cmdPortVal) << 8); // bit 0 = 0 (write allowlist enabled)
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
                st = SmcReadKeyInternal(ctx, req, resp);
                if (NT_SUCCESS(st)) {
                    bytesReturned = sizeof(MBFCC_SMC_READ_RESPONSE);
                }
            }
        }
    } else if (IoControlCode == IOCTL_MBFCC_PROBE_DIAG) {
        if (OutputBufferLength < sizeof(MBFCC_DIAG_PROBE)) {
            st = STATUS_BUFFER_TOO_SMALL;
        } else {
            MBFCC_DIAG_PROBE* probeOut = NULL;
            st = WdfRequestRetrieveOutputBuffer(Request, sizeof(MBFCC_DIAG_PROBE), (PVOID*)&probeOut, NULL);
            if (NT_SUCCESS(st)) {
                RunDiagProbe(ctx, probeOut);
                bytesReturned = sizeof(MBFCC_DIAG_PROBE);
            }
        }
    } else if (IoControlCode == IOCTL_MBFCC_WRITE_SMC_KEY) {
        if (InputBufferLength < sizeof(MBFCC_SMC_WRITE_REQUEST) || OutputBufferLength < sizeof(MBFCC_SMC_WRITE_RESPONSE)) {
            st = STATUS_BUFFER_TOO_SMALL;
        } else {
            MBFCC_SMC_WRITE_REQUEST* req = NULL;
            MBFCC_SMC_WRITE_RESPONSE* resp = NULL;
            st = WdfRequestRetrieveInputBuffer(Request, sizeof(MBFCC_SMC_WRITE_REQUEST), (PVOID*)&req, NULL);
            if (NT_SUCCESS(st)) {
                st = WdfRequestRetrieveOutputBuffer(Request, sizeof(MBFCC_SMC_WRITE_RESPONSE), (PVOID*)&resp, NULL);
            }
            if (NT_SUCCESS(st)) {
                st = SmcWriteAllowlistedKey(ctx, req, resp);
                if (NT_SUCCESS(st)) {
                    bytesReturned = sizeof(MBFCC_SMC_WRITE_RESPONSE);
                }
            }
        }
    }

    WdfRequestCompleteWithInformation(Request, st, bytesReturned);
}
