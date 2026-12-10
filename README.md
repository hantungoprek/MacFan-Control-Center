# MacBook Fan Control Center

Free and open-source desktop application (Qt 6 + C++) for monitoring temperatures and controlling fans on Intel-based MacBooks running **macOS** or **Windows via Apple Boot Camp**.

> **Safety First:** Write/control operations are strictly gated behind validated backend capabilities. Unvalidated hardware paths run in **read-only** or **simulation (mock)** mode and never issue unsafe register writes.

## Architecture

- `Core/` — Platform-independent models, `FanEngine`, `FanCurveEngine`, `SafetyController`, `ProfileManager`, and `DiagnosticLogger`.
- `Hardware/` — Hardware abstraction (`IHardwareBackend`), `MockHardwareBackend`, macOS `AppleSMC` / `IOKit` read-only backend, and Windows Boot Camp read-only probe.
- `Services/` — `mbfcc_diag` read-only CLI diagnostic utility (and future privileged helper/service).
- `UI/` — Qt 6 Widgets desktop interface (Dashboard, Manual Fan Control, Automatic Fan Curve, Sensors, Profiles, Diagnostics).
- `Tests/` — Qt Test unit and integration suites.

## Building (Windows MSVC + Qt 6)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

To run the UI with simulated MacBook Pro 15-inch 2017 hardware data:

```powershell
.\build\Release\MacBookFanControlCenter.exe --mock
```
