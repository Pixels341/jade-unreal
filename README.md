# Jade Unreal

Jade in Unreal Engine 5: walk, sprint, shoot and drive around the parking lot with the paint shop.
This is the start of the Unreal version of [Jade Walking Studio](https://github.com/Pixels341/jade-walking-studio), the browser game. It is a small part of that game so far.

## What is in it

- Jade with her strands of hair and 24 recorded movements: walking, sprinting, crouching, jumping, aiming, sitting
- One rifle, with recoil, reloading and bullet holes
- One car, Dandelion, with its inside, doors, lamps and seven paint colors
- The parking lot with the shops around it, sun, sky, clouds and hills
- Three views: over the shoulder, further back, through her eyes

Not in it yet: the other people and cars, two players, outfits, battle royale, Last Stop, bowling, tennis, the arcade and the rest of the map.

## Playing it

Download **Jade-Unreal.zip** from [the newest release](https://github.com/Pixels341/jade-unreal/releases/latest), unpack it and start `JadeSample.exe`. You do not need Unreal for that.
You need Windows 10 or 11 and a graphics card that can run DirectX 12. The first start takes longer, because it prepares the surfaces for your graphics card.
Windows may warn about an unknown publisher: choose "More info", then "Run anyway".

## Building it yourself

You need about 60 GB of free space.

1. Install **Unreal Engine 5.9** with the Epic Games Launcher.
2. Install **Visual Studio 2022** with "Game development with C++". In the installer, also tick ".NET Framework 4.8 SDK" under "Individual components".
3. Download this repository and double click `Build sample.bat`. It compiles the code, brings in the models and makes the map.
4. Double click `Play sample.bat`.

`Build sample.bat` takes a while the first time and the Unreal window does not move while it works. That is normal.

## Keys

| On foot | |
|---|---|
| W A S D, Shift | Walk, sprint |
| Space, C | Jump, crouch |
| Mouse | Look, shoot, aim |
| R, 1 | Reload, rifle away or out |
| V, X | View, other shoulder |
| F | Get into the car |
| Esc | Pause, quit |

| In the car | |
|---|---|
| W, S | Gas, brake and reverse |
| A, D | Steer |
| Space | Handbrake |
| V, L | Inside or outside, lights |
| Q, E | Paint color, inside the paint shop |
| R, F | Back on its wheels, get out |

## Folders

- `Source` – the game code (C++)
- `Import` – models, pictures, sounds and movements
- `Tools` – `build_sample.py` makes the materials and the map inside Unreal; `tours` are lists of key presses that play the game by themselves and take pictures, for testing
