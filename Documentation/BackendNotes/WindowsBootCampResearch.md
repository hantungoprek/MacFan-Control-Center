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
