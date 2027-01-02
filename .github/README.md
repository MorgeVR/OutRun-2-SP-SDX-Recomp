> ## ⬇️ [Download the VR version for PC and Quest 3](https://github.com/MorgeVR/OutRun-2-SP-SDX-Recomp/releases)
> This fork by **MorgeVR** adds VR, either from your PC or directly on a Quest 3.
>
> The downloads are under **Assets** on that page. · [Code](https://github.com/MorgeVR/OutRun-2-SP-SDX-Recomp/tree/vr-headset)
>
> Everything below is the original project's page.

<div align="center">

# OutRun 2 SP SDX Recomp

**Two players. One PC. One more race.**

Bring the thrill of two linked arcade cabinets to one screen. Race a friend in **4K split-screen**, chase your fastest run in **Time Attack Deluxe**, or take the long way round with **Custom Radio**.

**[Download RC4 for Windows x64](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/releases/download/v0.8.0-rc4/SDX-Portable-win64-0.8.0-rc4.zip)** · [Quick start](#start-a-race) · [Release notes and checksums](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/releases/tag/v0.8.0-rc4) · [Setup guide](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/README.md) · [Build from source](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/BUILD.md)

</div>

> **Bring your own OutRun 2 SP SDX 1.003 arcade files.** This unofficial Windows project builds the game locally on your PC. The download contains the setup tool and source code. You supply the original game files.

## Settle it on the coast

**Split Screen** puts you in the same race with a view of your own. Choose side by side or top to bottom. Grab two controllers or give Player 2 the keyboard. If a controller disconnects, the race pauses for both of you.

**One race or a Versus Cup?** Go straight for a rematch or play a best-of-three or best-of-five series. Driver profiles track wins, cups, mileage, top speed and favourite cars. Hit 300 km/h to earn one of six badges.

**Who had the inside line?** Pause mid-pass and switch between both drivers’ cameras in **Photo Mode**. Hide the HUD, adjust depth of field and exposure, then save a clean PNG.

## Chase your best time

In **Time Attack Deluxe**, your fastest run returns as a 3D ghost. Brake a little later into a bend and check the gap at the next checkpoint. The ghost fades when your cars overlap, keeping the road in view.

Compare stage times and keep your five fastest runs for each route and difficulty. If you take a different fork, the game stops showing splits for the old route.

## Choose your look

| Graphics profile | What you’ll see |
| --- | --- |
| **Arcade Original** | The arcade look with the extra Deluxe effects switched off. |
| **Arcade Plus** | Softer shadows, subtle bloom and a little more depth to the paintwork. |
| **Deluxe** | Richer reflections, enhanced water, shafts of sunlight and more vivid colours. |
| **Sunset Edition** | The Deluxe effects with warmer colours and stronger rays of sunlight. |

Tune reflections, shadow softness and draw distance from the pause menu. Pick **FXAA**, **SMAA 1x** or one of **three TAA strengths**. For a vintage cabinet look, try the **SD 29″ FST** or **DX 46″** CRT shader.

Choose **4K** or **ultrawide**. In 4K split-screen, both players share one 3840 × 2160 frame. Optional **120 Hz** presentation interpolates frames between 60 Hz simulation steps in solo and split-screen play. Performance depends on your hardware.

## Tune the drive

- **Custom Radio** — Drop FLAC or WAV files into `Local/Custom Radio`. Tap **LB / RB** to change tracks mid-drift and see the song title. Mix music, engine, voices and effects separately.
- **Dynamic Camera** — Set how much the view widens at speed and how the camera follows you through corners.
- **Controls** — Remap buttons and keys, set steering sensitivity and dead zones, and dial in controller vibration for road feel, drifts, impacts and gear changes.
- **Arcade settings** — Set the difficulty and starting time, choose the cabinet region and switch on Free Play.

## Start a race

1. Extract the **Portable** ZIP into a short, writable folder such as `D:\Games\SDX`, separate from your arcade files. Open **Start.exe** inside the extracted SDX folder.
2. Select your extracted `or2g`, `disk0` or `Jennifer` folder. Choose **Verify** to check all 2,063 files against the supported revision.
3. Choose your display, resolution and graphics profile. Select **Build & install**. The first build downloads about 117 MB of tools and may take a few minutes.
4. Choose **Save & play** and pick **Single Player** or **Split Screen**. Press **Start** during a race to pause, restart or return to the start menu to change modes. Hold **Shift** when launching to reopen setup.

Use Windows 11 x64, at least 3.2 GB of free space and a current graphics driver with an OpenGL 4.5 compatibility profile and the required ARB extensions. See the [full requirements and upgrade instructions](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/README.md).

## Release candidate 4

RC4 adds three TAA strengths and prepares shaders during loading to reduce start-line stutter. Testing on physical AMD and Intel GPUs is still pending. In a Windows VM, Mesa D3D12 on Microsoft Basic Render Driver passed the graphics check but failed at game launch. See [RC4 test notes](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/releases/tag/v0.8.0-rc4) for details.

[Report an issue](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/issues/new/choose) with your game mode, GPU, driver and steps to reproduce it. Remove personal paths from any log excerpts. Keep your game files, installed `Local` folder, saves and music private.

## Credits and notices

Built on [lindberghrecomp](https://github.com/lialan/lindberghrecomp) and [lindbergh-recomp-ports](https://github.com/lialan/lindbergh-recomp-ports). See the [project notices](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/NOTICE.md) and [third-party terms](https://github.com/davidptrssvea/OutRun-2-SP-SDX-Recomp/blob/main/THIRD-PARTY.txt).

An independent fan project with no affiliation with or endorsement from SEGA or the vehicle manufacturers.
