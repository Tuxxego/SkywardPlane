# Skyward Plane

A VISE native plugin for local-player fixed-wing aircraft. Above the configured
world altitude, it assists upward flight by gradually correcting vertical
velocity when the nose points up. A small HUD card indicates when the
high-altitude assist is active.

## Build

From this folder, with Visual Studio C++ and CMake installed:

```powershell
cmake -S . -B build -A x64 -DVISE_SDK_INCLUDE_DIR=../../VISE/sdk/include
cmake --build build --config Release
```

If the SDK is elsewhere, pass its absolute include directory instead.

## Install

Copy `build/Release/skyward_plane.asi` and `skyward_plane.ini` into the
VISE `plugins` directory. The build also produces an identical `.dll` for
inspection or other compatible hosts. Install only the `.asi` for VISE.
Enable VISE's overlay for the HUD indicator. Change `Threshold` in the INI
to adjust the activation altitude (world Z, 100–10000 game units), then reload
the plugin or restart the game.

The plugin affects only the plane driven by the local player. It preserves
horizontal velocity and permits normal descent. It uses a bounded velocity
assist. If upward progress remains blocked while the plane is moving and pitched up,
it also applies a small, rate-limited altitude correction. This may cause
visible stepping at a hard ceiling. It does not patch engine world boundaries
or guarantee flight beyond them. The default threshold is an estimate and may need tuning
for the game build. Live in-game behavior has not been verified.

## Requirements

VISE with script ticks, natives and overlay drawing support for the GTA VI
1.0.2.1 SDK. Use in an offline environment where mods are permitted.

