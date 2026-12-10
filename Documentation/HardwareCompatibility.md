# Hardware Compatibility Matrix

Reference target: **MacBook Pro 15-inch 2017 (MacBookPro14,3 — Intel Core i7 + Radeon Pro 560)**.

| Platform / Backend | Device Detection | Sensor Read | Fan RPM Read | Manual Control | Fan Curve | Status |
|---|---|---|---|---|---|---|
| Simulation (`MockHardwareBackend`) | Simulated | Yes | Yes | Yes (Simulated) | Yes (Simulated) | Active for UI/Core dev |
| macOS (`AppleSMC` / `IOKit`) | Implemented (read-only) | Implemented (read-only) | Implemented (read-only) | Disabled (pending MacBook hardware validation) | Disabled | Needs real macOS Intel test |
| Windows Boot Camp (`WindowsBootCampBackend`) | SMBIOS / Registry probe | Pending Boot Camp driver validation | Pending Boot Camp driver validation | Disabled (no generic EC writes) | Disabled | Read-only probe only |
