# DRIFT // APEX

**90s drifting on steroids. Handbrake, countersteer, throttle, one more run.**

[Polska wersja opisu](README.pl.md)

![Neon District at night](docs/neon.jpg)

A free drift racing game for Windows, built on Unreal Engine 5.8. Its own 240 Hz car physics, seven tracks plus a randomly built endless road, eight cars, ten groups of tuning parts and seven cameras.

| | |
|---|---|
| ![Akiyama Pass](docs/akiyama.jpg) | ![Alpine Reverse](docs/alpine.jpg) |
| ![Red Canyon](docs/canyon.jpg) | ![Tsuyu Road](docs/storm.jpg) |
| ![Frostbite Pass](docs/frost.jpg) | ![Mud Valley](docs/mud.jpg) |

## Download

**[DRIFT // APEX 0.6.0 beta](https://github.com/Gartom91/drift-apex-game/releases/latest)**, free, for 64-bit Windows 10 and 11.

The game is about 11.8 GB to download and 13 GB on disk, so it comes as seven ZIP files.

1. Download all seven parts.
2. Extract every part into the same folder. Each ZIP contains the same `DRIFT-APEX-0.6.0-beta` folder, and Windows merges them.
3. Run `DriftApex.exe`.

There is no installer. The program is not signed, so Windows may show a warning on first launch. The game prepares shaders for your graphics card, so the first start takes about a minute on our test computer and longer on slower processors. The first load of each track is also slower than later ones.

**This is a beta.** It was tested on one computer: GeForce RTX 5070 Laptop (8 GB), 64 GB of RAM, Windows 11. Other graphics cards are untested. Known issues are listed in [docs/port-ue5.md](docs/port-ue5.md) (in Polish).

### Moving your profile to 0.6.0

When upgrading to 0.6.0, extract the new folder alongside `DRIFT-APEX-0.5.2-beta`. At first launch, the game copies the first valid `DriftApex\Saved\profil.json` it finds, checking the current installation first and then neighboring older beta folders in descending version order. The original stays in its folder. If `%LOCALAPPDATA%\DriftApex\Saved\profil.json` already exists, that file takes priority.

If you install 0.6.0 elsewhere, you can copy the old `DriftApex\Saved\profil.json` to `%LOCALAPPDATA%\DriftApex\Saved\` before first launch, provided the destination has no profile yet.

## Tracks

| Track | Surface | Length | Corners |
|---|---|---|---|
| Akiyama Pass | dry asphalt, autumn sunset | 4.3 km | 38 |
| Neon District | wet city street at night, two tunnels | 3.5 km | 35 |
| Alpine Reverse | mountain road in morning mist | 5.3 km | 48 |
| Red Canyon | hot asphalt, long fast bends | 4.7 km | 30 |
| Tsuyu Road | forest road in a summer downpour | 4.0 km | 38 |
| Frostbite Pass | packed snow and ice | 3.8 km | 25 |
| Mud Valley | rally stage, deep ruts | 3.6 km | 26 |
| Endless Drift | one of the seven types above, shuffled on every start | ∞ | ∞ |

Wet asphalt, puddles, snow, ice, mud and the verge all grip differently. Wheels cut ruts and carry mud, snow and water onto the next surface, and grass and trees react to the car.

## Modes and difficulty

Free Drift, Drift Attack, Time Attack, races against rivals, Endless Drift and a career with 25 events.

- **Easy**: drift assist, calm rivals.
- **Medium**: no assist. Countersteer and throttle are up to you.
- **Hard**: too much throttle spins the car. Faster rivals, bigger rewards.

Crashes leave marks: bodywork bends, lights break, parts fall off, and a badly damaged car drives worse. Rivals follow the same rules: you can spin them and push them off the road. R puts the car back on the road, but costs time and unbanked points.

## Controls

| Action | Keyboard | Gamepad |
|---|---|---|
| Throttle | W / ↑ | RT, analogue |
| Brake, reverse | S / ↓ | LT, analogue |
| Steering | A D / ← → | left stick |
| Handbrake | Space | A or B |
| Gear down / up | Shift or Q / Ctrl or E | LB / RB |
| Back to the road | R | X |
| Camera | C | Y |
| Assist level | V | View |
| Pause | Esc | Menu |
| Restart, FPS counter, full screen | Backspace, F, F11 | |

Your first drift: get to 60 km/h, turn in, pull the handbrake for a moment and stay on the throttle. More throttle means more angle; steering out of the corner straightens the car.

## Graphics

Five presets: LOW, MEDIUM, HIGH, ULTRA and REALISTIC. REALISTIC adds optional **path tracing** on hardware ray tracing cores. NVIDIA DLSS, DLAA and DLSS Frame Generation work on GeForce RTX cards.

Average FPS over four seconds of driving with the chase camera, GeForce RTX 5070 Laptop (8 GB) at 1920×1200, REALISTIC preset, DLSS Quality, no frame generation:

| Track | Path tracing on | Path tracing off |
|---|---|---|
| Akiyama Pass | 62 | 93 |
| Neon District | 58 | 90 |
| Alpine Reverse | 61 | 82 |
| Red Canyon | 79 | 96 |
| Tsuyu Road | 58 | 82 |
| Frostbite Pass | 62 | 82 |
| Mud Valley | 69 | 81 |
| Endless Drift | 55 | 78 |

Other cameras cost more with path tracing: 53–60 FPS from the cockpit, and 46 FPS from above in Neon District. With DLSS Frame Generation on AUTO and a 165 Hz screen, Neon District shows about 160 frames per second with path tracing and 165 without it. You can switch path tracing on and off while driving; the picture freezes for about one to three seconds.

## Languages

English, Polski, Deutsch, Français, Español, Italiano, Português (Brasil), Українська, Русский, Türkçe, 日本語, 简体中文, 한국어.

## Working on the game

Commands are described in [docs/praca.md](docs/praca.md); the move from the previous engine, measurements and known gaps are in [docs/port-ue5.md](docs/port-ue5.md) (both in Polish).

The repository holds the code, the shaders and the scripts that generate tracks, cars and textures. The finished engine files (about 8 GB) are not included: the scripts create them. You need Unreal Engine 5.8, Visual Studio 2022 or 2026 with the MSVC 14.44 toolset, Node 22 and Blender 5.3, plus NVIDIA's plugin, downloaded separately into `Plugins`, for DLSS.

The scripts read track shapes and some textures from the data of an earlier prototype, which is not part of this repository. Without it you can read and change the code, but you cannot rebuild every asset from scratch.

## Assets and licences

Textures, scanned models and HDR skies: [Poly Haven](https://polyhaven.com), CC0. People: Microsoft Rocketbox, MIT, with some reactions from the CMU motion capture database (mocap.cs.cmu.edu). Animals: Microsoft Rocketbox and Quaternius, plus models by Alexei Ostapenko, FourthGreen, PixelMannen, tomkranis, AsoboStudio and scurest, CC BY 4.0 or CC0, modified. Engine: Unreal Engine 5, Epic Games. Fonts: Saira Condensed and Barlow Condensed, SIL Open Font License 1.1. The Windows build contains NVIDIA DLSS libraries, distributed under the NVIDIA RTX SDKs License. NVIDIA and DLSS are trademarks of NVIDIA Corporation. Unreal is a trademark of Epic Games, Inc. in the United States of America and elsewhere. Full licence texts are in `LICENCJE.txt` next to the game.

All cars, brands and places in the game are fictional.
