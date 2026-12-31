# Dead Mile

**One thumb, an endless road and a gun that always fires straight ahead.** Drag to aim, weave through hordes and pick a gate before it passes. Every time you move to dodge a charge, you also move your line of fire.

[**Download v2.0 for Android · 1.83 MiB**](https://github.com/KrisoMoriso/DeadMile/releases/download/v2.0/DeadMile-2.0.apk) · [Release notes](https://github.com/KrisoMoriso/DeadMile/releases/tag/v2.0) · [Player guide](docs/playing.md) · [Code walkthrough](GUIDE.md) · [Performance audit](docs/performance-v2.0.md)

<p align="center">
  <img src="docs/gates.png" width="31%" alt="Electric rounds arc through a horde above the Rapid and Heavy upgrade gates">
  <img src="docs/evolution.png" width="31%" alt="A Mk 3 weapon choice between Cryo and Electric">
  <img src="docs/juggernaut.png" width="31%" alt="The survivor dodges the Juggernaut’s red charge lane on wave 10">
</p>

I built Dead Mile because I wanted to play the zombie survival game I kept seeing in mobile ads, especially on trips. It runs entirely offline, requests **zero Android permissions** and has no ads, analytics, accounts or in-app purchases.

**Status** · v2.0 is feature complete. Requires Android 8.0+ and OpenGL ES 3.0. Phones play in portrait. Tablets can rotate, with a centered 9:16 playfield on wide screens.

## Play

Open the signed APK on Android. If prompted, allow installation from the app that opened it. You can turn that permission off afterward. Install updates over the existing release to keep your records, coins and unlocks.

- **Classic Gates** lets you steer through one of two upgrades. Take Heavy for more damage at a slower fire rate, or keep the pressure on with Rapid.
- **Upgrade Lane** puts the upgrades in a stack at the edge of the road. Every shot you spend unlocking the next one gives the horde time to advance.

Both modes have three difficulties and separate records. Choose two of seven weapon evolutions over a run, survive special waves and meet the first of six bosses on wave 10. The scenery loops after 30 waves. Difficulty keeps climbing.

[Explore upgrades, enemies, boss tactics and unlocks →](docs/playing.md)

## Engineering

The game uses **C++20, the Android NDK and OpenGL ES 3.0**. A small Java layer handles touch, sound, storage and the Android lifecycle. The simulation also runs on a desktop without Android or a graphics context.

| Design choice | How it works |
| --- | --- |
| One draw call per frame | [The renderer](app/src/main/cpp/renderer.cpp) builds characters, scenery, lettering and particles from colored rectangles, then submits one instanced batch. |
| Fixed simulation rate | [The JNI bridge](app/src/main/cpp/native-lib.cpp) advances the game at 60 ticks per second. [Display callbacks](app/src/main/java/me/krisomoriso/zombies/Pacer.java) pace rendering at 30, 60 or 120 FPS. Static menus redraw on demand. |
| Bounded entity storage | [Contiguous pools](app/src/main/cpp/game.h) hold up to 512 enemies, 768 projectiles, 220 sparks and 40 damage numbers. Simulation and rendering share one GL thread. |
| Local collision searches | [A spatial grid](app/src/main/cpp/game.cpp) narrows the targets for each shot and explosion. Swept segments catch fast bullets. Enemy removal waits until chain reactions finish so grid indices stay valid. |

For a first read, open **[Reading Dead Mile](GUIDE.md)**. Follow a finger drag from Java into C++, step through a bomber chain in GDB, or trace a [boss attack](app/src/main/cpp/bosses.cpp) from its warning to impact.

### How I worked with Codex

I chose the native C++ architecture, set the constraints for offline play, battery use and memory, and directed performance testing. I used OpenAI Codex to implement features, write regression tests and run simulations.

I kept design discussions separate from implementation. Once I settled on a design, development happened on a dedicated `feature` branch. I required automated checks, hands-on playtesting and my approval before merging gameplay changes into `main`.

One playtest changed how the weapon works. I could survive for minutes without steering because multishot covered most of the road. I narrowed the spread and capped permanent volleys at three shots, keeping five as a temporary crate reward. That brought aiming back into the game.

I also decided which optimizations to leave out. In a [road-rendering experiment](docs/performance-v2.0.md#presentation-and-graphics-comparison), drawing only the visible strips along the asphalt halved estimated geometry coverage in Normal Classic. On my phone, frames finished sooner at 30 and 120 FPS, but the results at the default 60 FPS were inconsistent and slower on average. I kept the original renderer pending a repeatable improvement at 60 FPS.

## Performance on the Samsung Galaxy S25 FE

Battery use was a design constraint from the start. The default is **60 FPS**. Choose **30 FPS** for Eco or **120 FPS** for High on compatible displays.

| Measurement | Result |
| --- | ---: |
| Presented FPS at 30 / 60 / 120 targets | 30.00 / 59.93 / 119.85 |
| Whole-phone current at 120 FPS | 288 mA |
| Whole-phone current on the idle home screen | 179 mA |

These results come from short tests on one device. Presentation rates come from a separate EGL timing test comparing two road-rendering variants. The unplugged battery test used the same brightness for three minutes of scripted gameplay and three minutes on the launcher, with sound off and effects on. The difference was **109 mA**. Display content and background activity also affect the readings.

[Read the full audit, test conditions and limitations →](docs/performance-v2.0.md)

## Build and run

Open the project root in Android Studio, sync Gradle and run **app** on an Android device with OpenGL ES 3.0. For a command-line build, configure the Android SDK with `ANDROID_HOME` or `sdk.dir` in a local `local.properties`.

| Component | Project configuration |
| --- | --- |
| Android SDK | Minimum 26, compile and target 37 |
| Native toolchain | NDK 28.2.13676358, CMake 3.22.1, C++20 |
| Gradle | Included wrapper 9.6.0, daemon JVM 25 |
| Device tools | Android SDK Platform-Tools for `adb` |

Run from the root with an authorized device connected. On Windows PowerShell, use `.\gradlew.bat` in place of `./gradlew`.

```sh
./gradlew :app:assembleDev :app:testDebugUnitTest
adb install -r app/build/outputs/apk/dev/app-dev.apk
adb shell am start -W -n me.krisomoriso.zombies.dev/me.krisomoriso.zombies.MainActivity
```

Use `dev` for optimized playtesting and `debug` for breakpoints and the performance overlay. Both install as **Dead Mile Dev** and share saves. The published game keeps its own progress.

<details>
<summary>Desktop checks and Android tests</summary>

## Verification

The Gradle command above runs the [JVM pacing test](app/src/test/java/me/krisomoriso/zombies/ExampleUnitTest.java) with synthetic 60, 90, 120 and 144 Hz display callbacks. The portable [simulation checks](app/src/main/cpp/checks.cpp) run separately with a host C++20 compiler and assertions enabled.

```sh
cmake -S app/src/main/cpp -B build/host -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --config Debug
./build/host/checks
```

On Windows with MinGW-w64, select the generator explicitly if CMake defaults to NMake. Put `g++` and `mingw32-make` on PATH and run these commands in PowerShell.

```powershell
cmake -S app/src/main/cpp -B build/host-mingw -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host-mingw
.\build\host-mingw\checks.exe
```

For a multi-configuration Windows generator, the first build produces `.\build\host\Debug\checks.exe`. The checks cover mode switching, lane costs, side entries, horde placement, weapon caps, blast chains, pause, restart, records and full collision pools. The desktop stress timing includes scene copying.

</details>

## Device profiling

The [audit](docs/performance-v2.0.md) covers short runs. Use longer, repeated sessions to check sustained battery use and thermal behavior.

In debug builds tap the upper-left score area to toggle counters. Z counts
enemies, B counts bullets, FX counts sparks. Frame time is the average interval
between submitted frame timestamps. SIM and GL are CPU elapsed milliseconds
for updates and render preparation/submission. GL includes driver calls and
excludes buffer swapping. It does not measure GPU execution or presentation.

<details>
<summary>Repeat the profiling workflow</summary>

1. In Android Studio Profiler capture a System Trace during a busy wave.
   Find **Mile simulation** and **Mile GL submission** on the GL thread.
   Check FrameTimeline, SurfaceFlinger and available GPU tracks for late frames.
   Repeat while paused and backgrounded to check for idle behavior.
2. Compare 30, 60 and 120 FPS in separate runs at equal brightness and starting
   temperature. Keep sound, effects, movement and gate choices consistent.
   Use multiple 15-minute sessions with runs restarted promptly on death.
   Record frame interval percentiles and thermal status early and late.
3. For battery tests unplug USB. Record charge-counter changes and elapsed
   time at the beginning and end of each run, using wireless debugging if
   needed. Compare against an idle screen at the same brightness. Use Android
   Studio power rails when supported. Battery percentage alone is coarse.
   Avoid extrapolating power from FPS or desktop CPU time.

</details>

## License

Copyright © 2026 KrisoMoriso. Dead Mile is distributed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). See [NOTICE](NOTICE) for attribution and warranty information. Each GitHub release links to the source used to build its APK.
