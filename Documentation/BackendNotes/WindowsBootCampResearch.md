# Windows Boot Camp Hardware Research (Milestone 2)

**Reference Device Tested:** `MacBookPro14,3` (MacBook Pro 15-inch 2017, Apple Inc.) running Windows 10 x64 via Apple Boot Camp.

## 1. Findings Summary

| Interface / Path | Availability on MacBookPro14,3 (Boot Camp) | Notes |
|---|---|---|
| `Win32_Fan` (WMI `root\cimv2`) | Empty | No fan objects exposed by Windows/Boot Camp |
| `Win32_TemperatureProbe` (WMI `root\cimv2`) | Empty | No temperature probes exposed |
| `MSAcpi_ThermalZoneTemperature` (WMI `root\wmi`) | `Not supported` | Standard ACPI thermal zones are not exposed |
| `ACPI\PNP0C09\0` | Present (`OK`) | Microsoft ACPI-Compliant Embedded Controller |
| `ACPI\APP0001\4&14EF900&0` | Present (`OK`) | **Apple SMC device** (Driver: `Apple Inc. 6.1.8100.0`, no active user-mode service) |

### Allocated Hardware Resources for `ACPI\APP0001`
- **I/O Port Range:** `0x00000300 - 0x0000031F`
- **Device Memory (MMIO):** `0xFEF00000 - 0xFEF0FFFF`
- **Interrupt:** `IRQ 6`

## 2. Technical Constraints

1. **No User-Mode Direct Hardware Access:** On Windows x64, user-mode applications cannot execute `IN`/`OUT` instructions for I/O ports (`0x300-0x31F`) or map physical MMIO (`0xFEF00000-0xFEF0FFFF`).
2. **Apple Placeholder Driver:** Apple's Boot Camp driver (`6.1.8100.0`) for `ACPI\APP0001` does not expose a documented user-mode IOCTL API for reading SMC keys (`TC0P`, `F0Ac`, etc.) or setting fan targets (`F0Tg`, `FS! `).
3. **Safety Policy Compliance:** Generic Embedded Controller (`ACPI\PNP0C09`) register writes are prohibited.

## 3. Recommended Next Architecture for Windows Boot Camp

1. **Read-Only Kernel Bridge (KMDF):** Implement a minimal signed Windows KMDF driver (`Services/Windows/FanControlService/` or `SmcBridgeDriver`) that safely synchronizes with the AppleSMC I/O/MMIO protocol and exposes a **read-only IOCTL** first (`IOCTL_MBFCC_READ_SMC_KEY`).
2. **Validation Phase:** Verify stable reading of `FNum`, `F0Ac`, `F0Mn`, `F0Mx`, `F1Ac`, `F1Mn`, `F1Mx`, and temperature keys (`TC0P`, `TG0P`, etc.) on `MacBookPro14,3`.
3. **Controlled Write Gate:** Only after read stability and `restoreSystemAuto` (`FS! `) are proven on real hardware should write IOCTLs be enabled behind explicit model-allowlist checks.

## 4. Validated Read-Only Results (`MbfccSmcBridge.sys` v0.2.1.0 / Proto v11)

- **Transport:** Root-enumerated KMDF driver (`Root\MbfccSmcBridge`) using direct AppleSMC LPC PIO command `0x10` (`SMC_CMD_READ_BYTES`) on I/O base `0x0300`.
- **Note on `0x13` (`APPLESMC_GET_KEY_TYPE_CMD`):** Rejected on this `MacBookPro14,3` over PIO; direct `0x10` reads with explicit byte size succeeded cleanly.
- **Note on `METHOD_BUFFERED`:** Request struct must be copied to stack before zeroing the aliased response buffer.
- **Live Key Probe:** `FNum = 2`, `#KEY = 0x038F` (911 keys), index `0 = "#KEY"`.
- **Live Sensors Verified (12/13):** `TC0P` (52.4 C), `TC0E` (67.7 C), `TC0F` (70.4 C), `TC1C`-`TC4C` (56.0-57.0 C), `TG0P` (49.7 C), `TG0D` (54.3 C), `TB0T` (33.2 C), `Ts0P` (30.9 C), `TPCD` (41.0 C). `Tm0P` returned `0x84` (unavailable on this model).
- **Live Fans Verified:** `fan0` = 2162–3694 RPM (`2160`–`5927`), `fan1` = 2004–3429 RPM (`2000`–`5489`).
- **Write Control Status (Milestone 5 — `MbfccSmcBridge.sys` v0.2.2.0 / Proto v12):** **Verified on `MacBookPro14,3`.** Both Left Fan and Right Fan respond to manual RPM targets and restore cleanly to System Auto via `FS! = 0x0000` (including kernel-level `MbfccEvtFileCleanup` recovery on exit/crash). Kernel strictly allowlists `FS! `, `F0Tg`, and `F1Tg` and enforces hardware `[minRpm, maxRpm]` bounds.
