# MbfccSmcBridge (Read-Only KMDF Driver)

Minimal Windows Kernel-Mode Driver Framework (KMDF) driver targeting `ACPI\APP0001` (Apple SMC device) on Intel MacBooks running Windows Boot Camp.

- **Read-Only Only:** Exposes `IOCTL_MBFCC_GET_BRIDGE_INFO` and `IOCTL_MBFCC_READ_SMC_KEY` (`FILE_READ_ACCESS`). No fan write IOCTLs exist in this driver.
- **Prerequisites to Build:**
  - Visual Studio 2022 + Windows Driver Kit (WDK) 10/11 (not installed in the current environment).
  - Test-signing enabled (`bcdedit /set testsigning on`) or an EV driver signature to load on Windows x64.
