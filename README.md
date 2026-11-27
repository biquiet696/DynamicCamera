# Dynamic Camera

![Dynamic Camera](assets/poster.jpg)

Camera roll in turns and wind buffeting at speed for **Need for Speed: Most Wanted (2005) v1.3**.
It's an ASI plugin, configured in `DynamicCamera.ini`.

## Features

* **Roll into turns.** The chase camera leans into the turn, up to 6 degrees. The angle comes from how hard the car is actually turning (sideways g, worked out from the car's velocity). It's smoothed, it fades in with speed and it is limited, so a crash or a car reset never kicks the camera.
* **Wind buffeting at speed.** From 120 mph the camera starts to get hit as if by a strong head wind: quick jolts up and down, side to side and in roll, and the camera itself is thrown around the car by up to 12 cm. It grows evenly to full force at 190 mph.
* **Chase cameras only.** Only the near and far chase cameras get the effects by default. Bumper, hood, replays, cutscenes, menus, the rear-view mirror and photo mode are untouched.
* **Same feel at any frame rate.** Everything runs on real frame time, so 30, 60 and 144 fps look the same.
* **Home** turns the effects on and off in game.

## Screenshots

Taken in game with the mod at its default settings; the horizon tilt is the camera leaning into the turn.

![Wind farm, 132 mph](assets/screens/windmills.jpg)
![Toll booth, 133 mph](assets/screens/tollbooth.jpg)
![Turn at 131 mph](assets/screens/turn.jpg)
![Highway, 152 mph](assets/screens/highway.jpg)

## Download

Get `DynamicCamera_v0.3.1.zip` from [Releases](https://github.com/biquiet696/DynamicCamera/releases).

## Install

1. You need an ASI loader, for example `dinput8.dll`.
2. Copy `DynamicCamera.asi` and `DynamicCamera.ini` into the `scripts` folder.

To remove the mod, delete both files.

The mod was tested with NFSMW WideScreenMode, NOS Trail Fix and ChaseGuard.

## Settings

All settings are in `DynamicCamera.ini`, with a comment above each one.

| Section | Key | Default | Meaning |
|---|---|---|---|
| GENERAL | `Enabled` | 1 | 0 turns the mod off completely |
| GENERAL | `ToggleKey` | 0x24 | In-game on/off key (Windows key code, 0x24 = Home, 0 = none) |
| GENERAL | `Cameras` | 2,3 | 0 bumper, 1 hood, 2 near chase, 3 far chase |
| ROLL | `Strength` | 5.0 | Degrees of roll per 1 g of sideways force |
| ROLL | `MaxAngle` | 6.0 | Maximum roll, degrees |
| ROLL | `Smoothing` | 0.25 | Seconds; higher = softer and later |
| ROLL | `StartSpeed` / `FullSpeed` | 30 / 90 | km/h: no roll below, full roll above |
| ROLL | `Direction` | 1 | 1 = into the turn, -1 = out of the turn |
| SHAKE | `Strength` | 0.9 | Jolts at full shake, degrees |
| SHAKE | `Move` | 0.12 | How far the camera is thrown around, metres |
| SHAKE | `StartSpeed` / `FullSpeed` | 193 / 306 | km/h (120 / 190 mph) |
| SHAKE | `Frequency` | 1.0 | How often it jolts |

## How it works

The plugin changes one instruction. `CubicCameraMover::Update` (0x47D3C0) is the driving camera's update function. Its call at 0x47DDFE hands the finished camera matrix to `Camera::SetCameraMatrix` (0x4700D0), and that call now goes through a small code cave. The cave adds a rotation and a small offset in the camera's own space, then continues into the original function.

The plugin checks the original bytes first. If another plugin has already changed them, it changes nothing and shows a message.

## Build

`./build.sh` on Linux with clang, lld and llvm. No Windows SDK and no C runtime are needed. `./build.sh dev` builds a development version that writes `DynamicCamera.log`.

Tests:

* `tests/run.sh` runs the maths tests natively.
* `python3 tests/check_site.py speed.exe` checks every game address against an untouched speed.exe.

## License

GPL-3.0-or-later. The code was written with AI assistance.
