# Safety Design

1. **Read-Only First:** Hardware backends default to read-only unless write support is explicitly validated for the detected OS and MacBook model.
2. **Sensor Validation:** Out-of-range (`< -20°C` or `> 130°C`), NaN/Inf, or stale sensor readings are rejected and never drive fan curves.
3. **Validated RPM Bounds:** Target RPM is clamped to the hardware-reported `[minRpm, maxRpm]` range.
4. **Ramp Limiting:** Step changes in target RPM are capped per update tick to prevent sudden acoustic/mechanical spikes.
5. **Hysteresis:** Fan curve transitions require temperature to cross a configurable hysteresis deadband before stepping down.
6. **Critical Override:** Exceeding the critical temperature threshold (`>= 95°C` by default) overrides any user profile or manual target and commands `maxRpm` (when control is supported) or raises a critical alert.
7. **Watchdog & Restore Default:** Loss of backend communication or watchdog timeout triggers safe recovery / restore to system automatic control.
8. **No Unsafe Fallback:** If backend capability `supportsManualControl` is `false`, write commands are blocked in both `SafetyController` and `FanEngine`.
