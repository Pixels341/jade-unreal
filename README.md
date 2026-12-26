# Jade Unreal

Jade in Unreal Engine 5: four people with 65 outfits, twelve cars, a motorbike, a four-wheeler, a helicopter, a car that drives itself and two players, in a country three kilometers wide.
This is the start of the Unreal version of [Jade Walking Studio](https://github.com/Pixels341/jade-walking-studio), the browser game. It is a small part of that game so far.

## What is in it

- Four people to play: Jade, D, Pixels and Robin, each with strands of hair and 34 recorded movements of their own: walking, sprinting, crouching, jumping, aiming, sitting, riding
- 65 outfits: everybody has a wardrobe of their own, from flannel shirts to school uniforms and evening dresses. The cloth has its own weave and folds, and skirts and dresses swing, fall over the knees and are pushed by the legs. The game remembers what everybody wears
- One rifle, with recoil, reloading and bullet holes
- Twelve cars with their insides: Dandelion, Lakeside, Timewing, Goldfinch, Jukebox, Blue Heron, Peppermint, Undertow, Velvet, Cassette, Paper Crane and Nightshift. Each has its own power, weight, brakes, grip and engine sound; soft tops, pop-up lamps and gullwing doors work, and so do the back doors of Peppermint
- Mudlark, the motorbike: it leans into bends and whoever rides it puts a foot down when it stands. Packhorse, the four-wheeler, for hills and trails. Both have room for a second player
- Maple Key, the helicopter: it holds its height by itself and lands where it is flat
- Sundial, the car that drives itself: get in, choose one of 16 places and it takes you there
- Eight paint colors in the paint shop
- Two players over the internet with a 4-digit code: walk, shoot at each other, drive, and ride along in each other's cars
- The whole country: the valley with the lake, the coast road along the sea, the village on the cliffs, the pier, the lighthouse, farms, woods and muddy trails. Grass and small plants grow around you wherever you go
- Three views: over the shoulder, further back, through their eyes

Not in it yet: mixing outfits and putting your own pictures on them, getting dirty in the mud, battle royale, Last Stop, bowling, tennis and the arcade.

## Playing it

Download **Jade-Unreal.zip** from [the newest release](https://github.com/Pixels341/jade-unreal/releases/latest), unpack it and start `JadeSample.exe`. You do not need Unreal for that.
You need Windows 10 or 11 and a graphics card that can run DirectX 12. The very first start takes a few minutes, because it prepares everything for your graphics card; a bar shows how far it is. After that it starts quickly.
Windows may warn about an unknown publisher: choose "More info", then "Run anyway".

## Two players

Both need the same version. One presses Esc and then H, and tells the other the four digits on the screen. The other presses Esc, then J, and types them.
The two computers then talk directly to each other; the public PeerJS server only introduces them, and two public servers (Google and Cloudflare) tell each computer its own address on the internet. In some networks, such as at schools or on phones, a direct connection is not possible.

## Building it yourself

You need about 60 GB of free space.

1. Install **Unreal Engine 5.9** with the Epic Games Launcher.
2. Install **Visual Studio 2022** with "Game development with C++". In the installer, also tick ".NET Framework 4.8 SDK" under "Individual components".
3. Download this repository and double click `Build sample.bat`. It compiles the code, brings in the models and makes the map.
4. Double click `Play sample.bat`.

`Build sample.bat` takes a while the first time and the Unreal window does not move while it works. That is normal.

The models of the outfits are too big for this repository. A version you build yourself works without them: everybody keeps their own clothes on. The finished game under [Releases](https://github.com/Pixels341/jade-unreal/releases/latest) has them all.

## Keys

| On foot | |
|---|---|
| W A S D, Shift | Walk, sprint |
| Space, C | Jump, crouch |
| Mouse | Look, shoot, aim |
| R, 1 | Reload, rifle away or out |
| V, X | View, other shoulder |
| F | Get into the nearest car, or on the bike, the four-wheeler and into the helicopter |
| E | Open or close the back doors of Peppermint |
| Esc | Menu: 1 to 4 choose the person, C opens the wardrobe, H and J are for two players, Q quits |

| In the car | |
|---|---|
| W, S | Gas, brake and reverse |
| A, D | Steer |
| Space | Handbrake |
| V, L | Inside or outside, lights |
| T | Soft top up or down, in the open cars |
| Q, E | Paint color, inside the paint shop |
| R, F | Back on its wheels, get out |

| On the motorbike and the four-wheeler | |
|---|---|
| W, S | Gas, brake and backwards |
| A, D | Steer and lean |
| Space | Back brake |
| V, L, F | View, lights, get off |

| In the helicopter | |
|---|---|
| Space | Up (hold it to take off) |
| C or Ctrl | Down, and land |
| W, S | Forward and back |
| A, D | Turn |
| V, F | View, get out (on the ground) |

| In Sundial | |
|---|---|
| W, S or the wheel | Choose a place |
| Enter or E | Go |
| Space | Stop |
| V, F | View, get out |

| In the wardrobe | |
|---|---|
| W, S or the wheel | Next and previous outfit |
| A, D | Turn |
| 1 to 4 | Person |
| Enter | Done |

## Folders

- `Source` – the game code (C++)
- `Import` – models, pictures, sounds and movements
- `Tools` – `build_sample.py` makes the materials and the map inside Unreal; `tours` are lists of key presses that play the game by themselves and take pictures, for testing
