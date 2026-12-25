# MacBook Fan Control Center

Free and open-source desktop application (**Qt 6 + C++**) for monitoring temperatures and controlling fans on **Intel-based MacBooks** running **macOS** or **Windows via Apple Boot Camp**.

> **Safety First:** Write/control operations are strictly gated behind validated backend capabilities and kernel-level allowlists. Unvalidated hardware paths run in **read-only** or **simulation (`--mock`)** mode and never issue unsafe register writes.

## Validated Hardware Status

| Platform / Backend | Status |
|---|---|
| **Windows Boot Camp** (`MacBookPro14,3` + `MbfccSmcBridge.sys` v0.2.2.0 / Proto v12) | **Verified on real hardware:** 12 temperature sensors, Left/Right Fan RPM, manual RPM control (Admin), and automatic `FS! = 0x0000` restore (including kernel `EvtFileCleanup` recovery on exit/crash). |
| **Simulation** (`MockHardwareBackend`) | Active for UI/Core development and automated testing (`--mock`). |
| **macOS Intel** (`AppleSMCClient` / IOKit) | Read-only implementation ready; pending build and hardware validation on macOS. |

See [Documentation/HardwareCompatibility.md](Documentation/HardwareCompatibility.md) and [Documentation/SafetyDesign.md](Documentation/SafetyDesign.md) for full details.

## Project Structure

- `Core/` — Platform-independent `FanEngine`, `FanCurveEngine`, `SafetyController`, `ProfileManager`, `DiagnosticLogger`, and sensor/fan models.
- `Hardware/` — `IHardwareBackend`, `MockHardwareBackend`, macOS `AppleSMC` read-only backend, and Windows Boot Camp probe + `WindowsSmcBridgeClient`.
- `Services/Windows/SmcBridgeDriver/` — Minimal KMDF driver (`MbfccSmcBridge.sys`) with direct AppleSMC LPC PIO (`0x10`/`0x11` on `0x0300`), kernel allowlist (`FS! `, `F0Tg`, `F1Tg`), hardware `[minRpm, maxRpm]` enforcement, and `MbfccEvtFileCleanup` recovery.
- `Services/DiagnosticsCli/` — `mbfcc_diag` CLI diagnostic utility.
- `UI/` — Qt 6 Widgets desktop app (Dashboard, Manual Control, Fan Curve, Sensors, Profiles, Diagnostics).
- `Tests/` — Qt Test unit and integration suites.
- `Packaging/` — Windows portable packager (`Packaging/Windows/package_portable.ps1`) and macOS DMG template (`Packaging/macOS/build_dmg.sh`).

## Building on Windows (MSVC + Qt 6 + WDK)

```powershell
# 1. Build Qt 6 app, CLI diagnostics, and tests
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure

# 2. Build KMDF driver (requires Windows Driver Kit 10.0.26100+)
powershell -ExecutionPolicy Bypass -File "Services\Windows\SmcBridgeDriver\build_driver.ps1"

# 3. Create Windows portable package
powershell -ExecutionPolicy Bypass -File "Packaging\Windows\package_portable.ps1"
```

## Installing & Running on Windows Boot Camp (`MacBookPro14,3`)

1. Enable test-signing (requires Administrator + reboot) or sign `MbfccSmcBridge.sys`/`.cat` with a trusted code-signing certificate:
   ```powershell
   bcdedit /set testsigning on
   ```
2. Sign and install the driver as Administrator:
   ```powershell
   powershell -ExecutionPolicy Bypass -File "Services\Windows\SmcBridgeDriver\sign_test_driver.ps1"
   powershell -ExecutionPolicy Bypass -File "Services\Windows\SmcBridgeDriver\install_test_driver.ps1"
   ```
3. Run diagnostics or the desktop app:
   - **Standard user:** opens `\\.\MbfccSmcBridge` in **Read-Only monitoring** mode.
   - **Administrator:** enables validated **Manual Control** & **Automatic Fan Curve** on `MacBookPro14,3`.
   - **Simulation mode:** `.\build\Release\MacBookFanControlCenter.exe --mock`

## Building on macOS Intel

```bash
chmod +x Packaging/macOS/build_dmg.sh
./Packaging/macOS/build_dmg.sh
```

## Catatan Pengembangan
100 persen dibuat pakai AI, tidak 100 persen sempurna, banyak revisinya ini.

## License

MIT — see [LICENSE](LICENSE).
