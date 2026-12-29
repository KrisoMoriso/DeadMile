# Dead Mile

**An offline, one-thumb zombie survival game for Android.** Drag across the road to line up shots, detonate red bombers inside a crowd, and dodge walkers coming through side doors. Your gun fires straight ahead, so moving to collect an upgrade can leave a horde unchecked.

Dead Mile is a playable prototype built with C++20, the Android NDK and OpenGL ES 3.0. It runs in portrait on Android 8.0 or later. No accounts, network permissions, ads, analytics or in-app purchases.

Phones use portrait orientation. Tablets follow the device orientation. On wide screens the game fills the height with a centered 9:16 playfield and dark side margins.

## Download

[Download the latest signed APK](https://github.com/KrisoMoriso/DeadMile/releases/latest) from GitHub Releases. Open the APK on Android and allow installation from the app you used to open it if prompted. You can turn that permission off again after installation.

Install newer releases over the existing release to keep local records. Dead Mile Dev installs alongside the published app with independent saves. The features below describe this branch. See the release notes for the published version.

## Two ways to survive

Both modes use 20-second waves between boss fights. Choose a difficulty on the main menu. Each mode and difficulty tracks its own best score, highest wave and most coins collected in one run. Existing v1.1 records belong to Easy.

| Difficulty | Enemy behavior | Coins per chest |
| --- | --- | --- |
| Easy | Original v1.1 combat tuning | 1 |
| Normal | Faster packs, earlier pursuit and more health per wave | 3 |
| Hard | Fastest packs, longest pursuit and steepest health growth | 5 |

A gold coin chest travels down the road once per non-boss wave, or three times during Gold Rush. Land six projectiles before it passes to bank the reward. The six lights show how many hits remain. The counter beside the pause button tracks this run. Your wallet carries over between runs, modes and difficulties.

Open **Locker** and select **Suits** or **Weapons**. Tap an item to preview it with your other equipped piece. **Buy + Equip** spends coins once. Switching between owned items is free. Cosmetics change the appearance of the survivor, weapon and tracers without changing combat stats. Previous purchases, wallet balances and coin records carry over.

Each item is priced separately. Crate counts assume Normal difficulty and a starting balance of zero.

| Suit | Weapon skin | Coins each | Normal crates each |
| --- | --- | ---: | ---: |
| Ice | Steel | Free | 0 |
| Navy | Admiral | 90 | 30 |
| Mint | Plasma | 150 | 50 |
| Ember | Frost | 225 | 75 |
| Rose | Viper | 330 | 110 |
| Violet | Flare | 450 | 150 |
| Onyx | Chrome | 660 | 220 |
| Gold | Eclipse | 900 | 300 |

| Mode | How to upgrade | Trade-off |
| --- | --- | --- |
| **Classic Gates** | Move into one of two gates as it reaches the survivor. Shoot supply crates three times for a six-second boost. | Choose between two bonuses while keeping a safe route through the crowd. |
| **Upgrade Lane** | Shoot the lowest target in the right-hand stack. The upper two show what comes next. | Spend time firing into the stack or move away to clear enemies. Partial progress stays. |

Drag anywhere to steer. A purple helmet marks a heavy, orange runners move quickly, and red door lights give 0.85 seconds of warning before a side ambush. Kill enemies within 2.2 seconds of each other to keep a streak alive. The multiplier reaches 5× at 20 kills.

- **Split** adds a projectile at the cost of 15% damage. At three permanent shots, Split stops appearing.
- **Classic crates** add two shots (cyan) or double damage (gold) for six seconds. Cyan shots stack on top of permanent shots for up to five per volley. The SHOTS meter shows permanent shots in green and temporary shots in cyan.
- **Lane targets** start at 15 hits. Each projectile contributes one hit regardless of damage or penetration. When a new target becomes active, its price locks at `ceil(volleys per second × projectiles per volley × (2.5 + 0.4 × completed waves))`. This keeps faster weapons from clearing the entire queue in seconds.
- **Weapon tiers** change the gun model at 3, 10 and 40 weapon upgrades. The Mk tile shows your progress. Medkits do not count.

### Weapon evolutions

At **Mk 3** and **Mk 4**, play pauses while you choose one of two abilities. Each run offers four distinct cards across the two milestones. Your picks stack for the rest of that run in either mode. The pause screen lists your current build.

| Evolution | Effect |
| --- | --- |
| Incendiary | Burns a surviving target for four quarter-damage ticks over one second. Repeated hits do not stack burns. |
| Electric | Each direct hit has a 25% chance to arc to up to two nearby enemies for half damage each. |
| Explosive | Every tenth volley carries one round that explodes on first enemy contact. |
| Cryo | Slows ground movement by 45% for 1.5 seconds. Leapers keep their jump timing. |
| Ricochet | After its last hit, a round can bank off a road edge and hit one more enemy for half damage. Shields absorb it. |
| Railgun | Every eighteenth volley adds a straight beam dealing triple damage through the crowd up to the first shield. |
| Critical | Each round has a one-in-eight chance to deal triple damage, shown in red with effects enabled. |

Primary fire stays straight ahead. Evolution effects cannot farm extra hits on crates or Lane targets. The volley counter starts over when you choose a card.

Tap the top-right pause button to reach settings. Sound, effects and the frame cap are saved locally. Returning from the background pauses play. An unfinished run ends if the process exits.

In Settings, tap the frame rate to cycle between 60 FPS (default), 120 FPS (High) and 30 FPS (Eco). High requests 120 Hz during play and smooths motion between fixed 60 Hz simulation ticks. The display, Android power settings and thermal limits can reduce the actual rate.

## Road encounters

Special events appear on wave 5, then on waves 12, 17, 22 and every five waves after that. A banner gives three seconds of warning. The same event cannot occur twice in succession. Enemies already on the road keep moving.

| Event | What to expect |
| --- | --- |
| Stampede | Dense packs of fragile walkers |
| Blitz | Runners approaching at speed |
| Demolition | Bomber clusters that can set off long chains |
| Ambush | Groups emerging through the flashing side doors |
| Armored Division | Slow packs of purple heavies |
| The Swarm | Crowds of small zombies that deal 8 contact damage |
| Gold Rush | Faster packs and three chances to open a chest |

Coin chests, weapon crates, road objects and acid pools stay fixed to the pavement as it scrolls past you. Shoot **red barrels** to detonate nearby bombers. **Cars** take five hits and have a larger blast. A **blue transformer** stuns nearby enemies for two seconds. The **striped barricade** is indestructible. It holds back zombies while your shots pass over it. Stay behind it to vault over automatically as you reach it. A **green ammo box** fires 24 rounds in a circle.

In ordinary waves, watch for pink **splitters** that release two small zombies when killed away from the player. **Shield bearers** have 54 base HP and carry a broad blue shield with a white chevron. They intercept shots for nearby zombies behind them. Even a killing hit stops a piercing round. A cyan line marks protected targets. **Medics** restore nearby health every 1.5 seconds. Dodge a **leaper** by moving after its red landing marker appears. **Volatiles** leave damaging acid pools that persist until they scroll offscreen. A crowned **golden zombie** awards one extra coin on any difficulty.

### Boss fights

Bosses arrive on wave 10 and every five waves thereafter. The fight lasts until you defeat the boss or fall. Watch for the three-second arrival warning. Dodge the marked lanes and acid pools. Gates and Lane progress pause during the fight. Enemies and objects already on the road remain in play.

| First wave | Boss | How to fight |
| --- | --- | --- |
| 10 | Juggernaut | Break both gold shoulder plates to expose the red core. Sidestep the charge once the lane locks. |
| 15 | The Mother | Focus on the pink core while clearing the small zombies she releases. Dodge her marked strike. |
| 20 | The Convoy | Destroy all three moving sections. Each broken section releases a pack, including the last one. |
| 25 | The Spitter | Hit the open mouth for double damage. Breaking the side sacs reduces the number and frequency of acid pools. |
| 30 | The Twins | Dodge alternating charges. Weaken both, then finish the second within 1.5 seconds before it enrages. |
| 35 | The Behemoth | Break three armor plates. Dodge changing slam patterns and target the exposed heart for the last quarter of health. |

Later rotations shorten recovery by up to one second. The warning before each attack still lasts 1.2 seconds.

The rotation repeats from wave 40. Boss health depends on difficulty and your permanent weapon damage, fire rate and shot count at entry. Temporary boosts and evolutions add firepower without increasing boss health. Each victory banks **3, 9 or 15 coins** on Easy, Normal or Hard and adds **one armor charge** for this run. Each charge blocks one hit. The cyan outline shows when you have armor.

### Districts

The scenery changes every five waves. The route runs through the abandoned city, industrial district, broken highway, military checkpoint, underground tunnel and nuclear wasteland. It loops at wave 31 without resetting difficulty. Roadside scenery uses the pavement's scroll speed. The playable width stays the same throughout.

## Stats and achievements

Open **Stats** on the main menu for lifetime totals across all difficulties and both modes. The results screen shows the last run, new personal bests for that mode and difficulty, and the final permanent weapon build. **Stats → Achievements** shows progress. Tap an earned reward there to equip it for free. The Locker still holds the coin purchases.

| Goal | Cosmetic |
| --- | --- |
| Kill 10,000 zombies across runs | Crimson suit |
| Reach wave 20 on Hard | Obsidian weapon |
| Reach wave 10 without losing health, even if you heal later | Whiteout suit |
| Reach a 250-kill streak | Inferno weapon |
| Detonate 15 bombers in one chain | Reactor weapon |
| Score 2,000,000 in one run | Royal Navy suit |
| Defeat all six boss types across runs | Apocalypse suit |

Previously earned Apocalypse suits stay unlocked. Progress on the original three bosses carries over.

Existing score and Hard wave records count toward their rewards. Counters that older versions did not save start with v1.6. Progress stays local to the installed app.

- Time counts active simulation ticks. Pauses and evolution choices add no time.
- Accuracy measures the fraction of primary projectiles that hit an enemy or boss target. Each pellet counts separately. Piercing several enemies still earns one hit. Shooting a crate or Lane target spends a shot. Extra beams, blasts and arcs add no shots or accuracy hits.
- Damage includes secondary effects and boss targets, limited to health removed. Zombie kills include chain reactions and exclude boss sections. The streak follows the in-game combo. A bomber chain counts one initial detonation and the bombers it triggers.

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

The optimized dev variant and debuggable debug variant share the Dev package and local signing key. Updating an installed copy requires the same signing certificate. The project reuses `.gradle/android/debug.keystore` when present. Keep signing keys private. Gradle produces an unsigned release APK. The maintainer signs it separately before publishing on GitHub.

## License

Copyright © 2026 KrisoMoriso. Dead Mile is distributed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). See [NOTICE](NOTICE) for attribution and warranty information. Each GitHub release links to the source used to build its APK.

## Architecture

The Android layer collects touch input and schedules frames. One JNI call per frame passes input into C++ and returns packed state and sound cues. Java requests a snapshot of records, wallet, cosmetics and 64-bit lifetime counters at checkpoints and menu transitions. Simulation and rendering share one GL thread, so the renderer can read the updated game state directly.

| Source | Responsibility |
| --- | --- |
| [MainActivity.java](app/src/main/java/me/krisomoriso/zombies/MainActivity.java) · [Pacer.java](app/src/main/java/me/krisomoriso/zombies/Pacer.java) | Lifecycle, touch, preferences and display callbacks. The surface renders on demand at a target of 30, 60 or 120 FPS. Static menus redraw on input or surface changes. |
| [native-lib.cpp](app/src/main/cpp/native-lib.cpp) | JNI bridge and fixed 60 Hz simulation. Catch-up is capped at 100 ms so a stall cannot trigger an unbounded update loop. |
| [game.h](app/src/main/cpp/game.h) · [game.cpp](app/src/main/cpp/game.cpp) | Portable simulation, weapons, upgrades and collisions. Fixed pools hold up to 512 enemies, 768 projectiles, 220 sparks and 40 damage numbers. |
| [encounters.cpp](app/src/main/cpp/encounters.cpp) | Wave planning, horde placement, road objects, movement and contact damage. Shields, healing, stuns and blasts share the projectile collision grid in game.cpp. |
| [bosses.cpp](app/src/main/cpp/bosses.cpp) | Boss movement, attack timing, breakable sections and rewards. Boss targets use the existing enemy pool and collision grid. |
| [renderer.cpp](app/src/main/cpp/renderer.cpp) | Procedural sprites, lettering and effects share an instanced rectangle batch and one draw call. The playfield is 360 units wide and adapts vertically to the display. |
| [Sounds.java](app/src/main/java/me/krisomoriso/zombies/Sounds.java) | Plays five short local PCM effects through Android SoundPool. |

For a closer look at collision handling, start with `Game::collide`. A 40-unit grid narrows the neighbor search. Swept segments catch fast projectiles, and piercing rounds track previous hits. Bomber cascades reuse the grid. Dead enemies are removed after the cascade so indices remain valid.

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

## Device profiling

Sustained thermal behavior and battery consumption still need controlled device measurements. The frame caps are targets.

In debug builds tap the upper-left score area to toggle counters. Z counts
enemies, B counts bullets, FX counts sparks. Frame time is the average interval
between submitted frame timestamps. SIM and GL are CPU elapsed milliseconds
for updates and render preparation/submission. GL includes driver calls and
excludes buffer swapping. It does not measure GPU execution or presentation.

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
