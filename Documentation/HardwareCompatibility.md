# Hardware Compatibility Matrix

Reference target: **MacBook Pro 15-inch 2017 (MacBookPro14,3 — Intel Core i7 + Radeon Pro 560)**.

| Platform / Backend | Device Detection | Sensor Read | Fan RPM Read | Manual Control | Fan Curve | Status |
|---|---|---|---|---|---|---|
| Simulation (`MockHardwareBackend`) | Simulated | Yes | Yes | Yes (Simulated) | Yes (Simulated) | Active for UI/Core dev |
| macOS (`AppleSMC` / `IOKit`) | Implemented (read-only) | Implemented (read-only) | Implemented (read-only) | Disabled (pending MacBook hardware validation) | Disabled | Needs real macOS Intel test |
| Windows Boot Camp (`WindowsBootCampBackend` + `MbfccSmcBridge.sys` v0.2.2.0 / Proto v12) | Verified (`MacBookPro14,3`) | **Verified (12/12 sensors)** | **Verified (Left/Right Fan RPM, min/max/target)** | **Verified (Admin, allowlisted `FS! `, `F0Tg`, `F1Tg`, auto-restore)** | **Supported (Admin)** | Verified on real hardware (`MacBookPro14,3`) |
