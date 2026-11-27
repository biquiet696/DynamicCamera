# Dynamic Camera

Camera roll in turns and camera shake at speed for **Need for Speed: Most Wanted (2005) v1.3**.
It's an ASI plugin. Settings are in `DynamicCamera.ini` (comments in Russian).

> Status: **0.3.0, test build.** The defaults are meant to be subtle and still need tuning in game.

## What it does

* **Roll.** In a turn, the chase camera leans into the turn (or out of it, if you set `Direction = -1`). The angle comes from how hard the car is turning: sideways g, worked out from the car's velocity. It fades in with speed, has a hard limit and is smoothed. A crash or a car reset does not kick the camera.
* **Shake.** Above `StartSpeed`, the camera is buffeted as if by a strong head wind: quick jolts on pitch, yaw and roll, and the camera itself is thrown sideways and up and down around the car (`Move`). It grows evenly up to `FullSpeed`. The noise is smooth in time rather than random per frame, so it looks the same at any frame rate.
* Both effects use the real frame time, so they look the same at 30, 60 and 144 fps.
* Only the driving camera is changed, and only on the cameras listed in `Cameras`. NIS scenes, replays, menus, the rear-view mirror and photo mode are not touched. `ToggleKey` (Home by default) turns the effects on and off in game.

## Install

Requires an ASI loader (for example dinput8.dll). Copy `DynamicCamera.asi` and `DynamicCamera.ini` to the `scripts` folder. The plugin writes `DynamicCamera.log` next to itself.

## How it works

The plugin changes one instruction. In `CubicCameraMover::Update` (0x47D3C0), the driving camera's update function, the call at 0x47DDFE passes the finished camera matrix to `Camera::SetCameraMatrix` (0x4700D0). This call now goes through a small code cave. The cave rotates the matrix in view space, around the camera's own axes, so the camera's position doesn't change. Then it continues into the original function.

The plugin checks the five original bytes before writing. If another plugin already changed them, it changes nothing and says so.

## Build

`./build.sh` on Linux with clang, lld and llvm. There's no Windows SDK and no C runtime.

Tests:

* `tests/run.sh` runs the maths tests natively.
* `python3 tests/check_site.py speed.exe` checks every game address against an untouched speed.exe.

## License

GPL-3.0-or-later. This mod was written with AI assistance.
