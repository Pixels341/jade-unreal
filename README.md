# Jade Unreal

Jade in Unreal Engine 5: four people with 65 outfits and twelve hairstyles, twelve cars, a motorbike, a four-wheeler, a helicopter, a car that drives itself, a race track with computer drivers, a skate park, a barber shop, an arcade with bowling, pool, air hockey and hoops, the zombie game Last Stop, a battle royale, tennis and up to four players, in a country three kilometers wide.
This is the start of the Unreal version of [Jade Walking Studio](https://github.com/Pixels341/jade-walking-studio), the browser game. It is a small part of that game so far.

## What is in it

- Four people to play: Jade, D, Pixels and Robin, each with strands of hair and more than 90 recorded movements of their own: walking, sprinting, crouching, jumping, aiming, loading, fighting, sitting, riding
- 65 outfits: everybody has a wardrobe of their own, from flannel shirts to school uniforms and evening dresses. The cloth has its own weave and folds, and skirts and dresses swing, fall over the knees and are pushed by the legs. The game remembers what everybody wears
- Weapons: Goshawk the rifle, Nightjar the pistol, Lanner the sniper rifle with a scope that zooms from 6 to 12 times, Talon the knife, claymores, and bare fists. Slides, bolts and magazines move, casings fly and ring on the ground, and every hit shows
- A shooting range beside the diner, with steel plates, cans, bottles and a target
- Twelve cars with their insides: Dandelion, Lakeside, Timewing, Goldfinch, Jukebox, Blue Heron, Peppermint, Undertow, Velvet, Cassette, Paper Crane and Nightshift. Each has its own power, weight, brakes, grip and engine sound; soft tops, pop-up lamps and gullwing doors work, and so do the back doors of Peppermint
- Mudlark, the motorbike: it leans into bends and whoever rides it puts a foot down when it stands. Packhorse, the four-wheeler, for hills and trails. Both have room for a second person
- Maple Key, the helicopter: it holds its height by itself and lands where it is flat
- Sundial, the car that drives itself: get in, choose one of 16 places and it takes you there
- **Last Stop**, for one to four players: the dead come up into an underground station, wave after wave. Chains, a pot to put away in time, flares, an overdrive, a roulette and an upgrade after every wave
- **The battle royale**, for one to four players against 3 to 11 computer opponents in three strengths, by day or night: a plane flies over the valley, you jump out when you like, open a parachute of your own design, look for weapons, armor and crates, and stay inside the zone until one is left. An announcer calls it, and there is no music
- **Your parachute**: three shapes, patterns, three colors and colored smoke, all in the battle's menu with a view of how it will look
- **The race track**, a circuit one mile long with stands, garages and floodlights: one to ten laps by day or night, for one to four players and up to seven computer drivers in three strengths. All twelve cars can race, and the best lap in each car is kept
- **Tennis** at the court by the lake, against the computer in three strengths or one on one against another player: you run by yourself and only swing, and swinging early or late aims the ball. Real points, games and tiebreaks, a power serve, lobs and slices, and the score on the boards above both ends
- **Mud**: forty holes full of it, beside the car park and along the trails. It keeps footprints and ruts, puddles run into them, and wheels that lose their grip sink in and throw it behind them. People and vehicles get dirty where the mud touches them, and whoever is covered in it gets heavier. Crawling through the grass rubs it off, and the lake washes it off; then you are wet, and a little heavier too, until you are dry
- **The car wash** beside the paint shop: take the water hose off its reel and wash cars, the motorbike, the four-wheeler or each other. The mud comes off where the water hits, the ground gets wet, and the hose lies on the ground behind you and winds itself up again
- **The skateboard and the skate park** beside the first road: push, lean into turns, jump, kickflips, shove-its and 360 flips, grabs, and grinds on every rail and edge. There are a bowl, curves on three sides, stairs, a funbox and a rail. Tricks in a row multiply their points, and falling off loses them. The board also works on every road
- **The barber shop** Fresh Cuts beside the first road: walk in, sit down in one of the three chairs and see yourself in the mirror while you choose. Twelve hairstyles that everybody can wear: long waves, high ponytail, big pigtails, moon buns, bob with bangs, pixie, two braids, buzz cut, crop fade, slicked back, curls and top bun, in sixteen colors or your own. They are single strands with locks that swing when you move and stay off the body
- **The arcade** Neon Alley: walk in through the sliding doors. Two pool tables with real eight-ball rules, spin on the white ball and lines that help you aim, two air hockey tables, first to seven, four bowling lanes with pins that really knock each other over, a score sheet, a film camera and replays, and hoops against the clock. Alone you play against the computer; walk up to somebody else's table and you join in, one on one. The camera glides along with every shot, and the balls that are down roll into the tray under the table
- Eight paint colors in the paint shop
- Two to four players over the internet with one 4-digit code: walk, shoot at each other, drive, and ride along in each other's cars
- The whole country: the valley with the lake, the coast road along the sea, the village on the cliffs, the pier, the lighthouse, farms, woods and muddy trails. Grass and small plants grow around you wherever you go
- Three views: over the shoulder, further back, through their eyes

Not in it yet: mixing outfits and putting your own pictures on them, and in the arcade the machines, which stand there already but cannot be played.

## Playing it

Download **Jade-Unreal.zip** from [the newest release](https://github.com/Pixels341/jade-unreal/releases/latest), unpack it and start `JadeSample.exe`. You do not need Unreal for that.
You need Windows 10 or 11 and a graphics card that can run DirectX 12. The very first start takes a few minutes, because it prepares everything for your graphics card; a bar shows how far it is. After that it starts quickly.
Windows may warn about an unknown publisher: choose "More info", then "Run anyway".

## Playing together

Everybody needs the same version. One presses Esc and then H, and tells the others the four digits on the screen. Up to three others press Esc, then J, and type them; they can also come in later.
The computers then talk directly to the one that made the game; the public PeerJS server only introduces them, and two public servers (Google and Cloudflare) tell each computer its own address on the internet. In some networks, such as at schools or on phones, a direct connection is not possible.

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
| Space | Jump |
| C (hold), Ctrl (tap) | Crouch: C as long as you hold it, Ctrl stays down until the next tap |
| Ctrl (hold) | Lie down and crawl; while sprinting or with Shift held, dive forward straight into the crawl |
| Shift + A or D | Roll sideways while lying down |
| Space, C or Ctrl | Get up again |
| Mouse | Look, shoot, aim |
| R | Reload |
| 1, 2, 3, 4 | Rifle, pistol, knife, sniper rifle; the same number once more puts it away |
| H | Weapon away or out. With empty hands the left mouse button punches |
| Q, E | Put down a claymore, take it back |
| Scope: wheel, Shift | Closer or farther, hold your breath |
| V, X | View, other shoulder |
| F | Get into the nearest car, or on the bike, the four-wheeler and into the helicopter |
| E | Open or close the back doors of Peppermint |
| J | Get on the skateboard |
| Esc | Menu: 1 to 4 choose the person, C opens the wardrobe, L starts Last Stop or leaves it, R goes to the race track or leaves it, T opens tennis, B opens the battle royale or leaves it, H and J are for playing together, Q quits |

| In Last Stop, besides the keys on foot | |
|---|---|
| B | Put the points away |
| G, F | Throw a flare, flashlight |
| T | Overdrive, when it is charged |
| Y | Roulette for 1,500 points |
| E | Boxes; hold it to help a friend up |
| 1, 2, 3 | Choose an upgrade after a wave |
| H | Rifle away or out |

| In the battle royale, besides the keys on foot | |
|---|---|
| Space | Jump out of the plane, then open the parachute |
| Mouse, W, A D | In free fall: where to, dive, sideways |
| A D, W, S | Under the parachute: steer, faster, slower |
| E | Take what lies there, open a crate |
| A, D | Watch somebody else, after you are out |
| Enter | Play again, after the end |
| Esc, then N or B | New round, leave |

| At the race track, besides the keys in the car | |
|---|---|
| R | Back on the track |
| Enter | Race again, after the finish |

| On the tennis court | |
|---|---|
| E, or Esc then T | The menu: against whom, how long, how strong |
| Left mouse button or Space, or a flick of the mouse | Throw the ball up, swing. A ring closes around your feet: swing when it meets the inner one. Early or late aims the ball |
| Right mouse button, Q | Lob, slice |
| V, E twice | View, leave |

| On the skateboard | |
|---|---|
| W, Shift | Push, push harder |
| A, D | Turn; in the air, spin |
| S | Brake |
| Space | Hold it to crouch, let go to jump |
| Q, E, both | In the air: kickflip, shove-it, 360 flip |
| C | In the air: grab the board |
| J | Get off |

Land on a rail or an edge to grind along it.

| In the barber's chair | |
|---|---|
| W, S or wheel | Hairstyle |
| A, D | Color |
| Mouse | Look around |
| Left or right mouse button | Hold it to turn the chair |
| E | Stand up |

| At the pool table | |
|---|---|
| Mouse | Aim |
| Left mouse button | Hold it for a harder shot, let go to shoot |
| A, D | Aim finely, with Shift even finer |
| Arrow keys | Spin on the white ball |
| V | See the table from the side |
| E, Enter | Leave, play again |

After a foul by the other side you put the white ball down yourself: move it with the mouse and click.

| At air hockey | |
|---|---|
| Mouse or W, A, S, D | Move your mallet |
| E, Enter | Leave, play again |

| At the bowling lane | |
|---|---|
| Mouse | Aim |
| Left mouse button | Hold it for more speed, let go to throw. The green part of the bar is best |
| A, D | Step aside |
| Left and right arrow | Curve |
| F, B | Another ball, bumpers up or down |
| C | Before the first ball: play against the computer |
| V | Camera |
| Click | Skip the replay |
| E, Enter | Leave, play again |

| At the hoops | |
|---|---|
| Mouse | Aim |
| Left mouse button | Hold it, let go to throw. Let go in the green part of the bar |
| E, Enter | Leave, play again |

Hair can also be changed in the wardrobe: Q and E for the style, Z and X for the color.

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
