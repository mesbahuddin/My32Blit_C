# Physical D-pad release and joystick hysteresis

14 October 2026. The user reported that Prince was stationary initially, but
pressing physical RIGHT made it keep running after release. LEFT temporarily
overrode the movement, which then returned to RIGHT.

Live hands-off measurements showed an uncalibrated joystick X near +0.39,
with firmware-generated RIGHT becoming active. Calibration remained at the
default centre (32768), with no loaded calibration. The previous conversion
used the combined, debounced D-pad state to choose joystick hysteresis:
activation above 0.45, continued hold above 0.35. A physical RIGHT press therefore
primed the lower stick threshold, causing a stick in the hysteresis band to
keep generating RIGHT after the physical button was released.

`bsp_input_update` now keeps a separate `joystick_dpad_state` containing only
stick-generated directions. Physical directions are combined afterward. The
stick state is reset at input initialization and while joystick/D-pad coupling
is disabled. Activation/release thresholds are unchanged.

The maintained verifier compiles the production helper into an ARM fixture and
executes three regressions: physical press/release in all four hysteresis bands,
actual stick activation/hold/release including diagonals, and clearing synthetic
state when decoupling while preserving physical buttons. Full fresh verification
ran 21 tests: 17 passed and the four previously known P2 defects remained expected
failures. Both negative linker fixtures also passed their rejection checks.

Report: workspace
`.audit-20261014/input-fix-verification/20261014T190426677785Z/verification.json`.
Firmware download verification succeeded. Binary SHA256:
`59C1E48CB8512E9C1CE5732D56CD6C6BA15F0F5D54A75020C2922CE6E8D0AE19`.
Input reproduction and flash logs are in `.audit-20261014/device-p1/`.
Physical release confirmation remains pending.

This fix isolates input sources; it does not recalibrate the stick. Separately,
the existing calibration loader treats `blit_load_data`'s boolean success as a
byte count and compares it with 24, so it cannot accept a saved record. Calibration
saves also depend on the current app's identity, rather than a board-owned
settings path. Persistent calibration needs a dedicated follow-up; no existing
game saves or calibration records were changed by this fix.
