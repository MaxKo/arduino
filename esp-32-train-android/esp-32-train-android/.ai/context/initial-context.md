# Initial Context

## Project
ESP32 train turnout controller for HO gauge model railway.

## Workspace
- Folder: d:\Projects\iot\arduino\esp-32-train-android\esp-32-train-android
- Files in project:
  - esp-32-train-android.ino
  - interface.h
  - platformio.ini
  - servo_control.h
  - src/esp-32-train-android.cpp
  - include/User_Setup.h
  - sketch_aug11a.ino-temp

## Current goal
The device should work inside the local intranet, not only in its own AP mode.

## Key behavior
- ESP32 connects to WiFi in station mode (STA) using saved credentials.
- If credentials are absent or connection fails, it falls back to AP mode with a captive fallback network.
- Device exposes a config page and WebSocket interface for control.
- TFT display shows network status and last command.

## Important issue
The display still shows an old IP address (192.168.4.1) while the Serial Monitor shows the real intranet IP (for example 192.168.50.118).

## Current status
- Build succeeds in PlatformIO.
- Upload succeeds when COM port is free.
- WiFi connects to the network and the device is remotely controllable.
- Serial Monitor shows the correct connected IP.
- TFT display remains stuck on stale AP IP.

## Relevant files
- src/esp-32-train-android.cpp — main firmware logic
- src/servo_control.h — servo commands and state handling
- src/interface.h — browser UI served by the device
- include/User_Setup.h — TFT_eSPI and LilyGo T-Display configuration

## Known facts
- The display photo is rotated; the display itself is otherwise working.
- The stale IP appears to be cached or not refreshed correctly on the TFT screen.
- The system is a dual-mode WiFi setup: AP fallback + STA intranet mode.
- The user wants the IP shown on screen to match the real local network IP once connected.

## Notes from debugging
- Serial Monitor output confirms the correct network IP and connection status.
- The display issue is isolated to UI refresh logic.
- The code was adjusted to avoid checking only WiFi status and instead check actual local IP state.
- Port access errors can occur when VS Code serial monitor is still holding COM3.

## Next likely task
- Close the serial monitor if COM port is busy.
- Reflash the updated firmware.
- Confirm the TFT display shows the actual intranet IP instead of the AP fallback address.
