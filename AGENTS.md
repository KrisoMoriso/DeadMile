# Dead Mile project instructions

These instructions apply throughout this Android project. Keep the public README focused on the game, build, and engineering decisions.

## Working agreement

- Inspect the relevant source and current workspace before changing it. Preserve unrelated edits and user files. Keep generated probes, captures and test binaries under an ignored build directory.
- Implement requested gameplay changes. Present additional gameplay ideas for approval before building them. Explain important architecture and balance decisions briefly.
- Build and check major milestones. Prefer short tests on the connected phone over speculation. Use hidden windows for background helpers on Windows.
- Keep `main` and only one feature branch, `feature`. Check existing branches before starting. Create `feature` from `main` if absent, otherwise reuse it. Preserve pending work and keep new features off `main`.
- Build, install and present each feature for review. Wait for the owner's approval before merging or pushing. After approval, commit the reviewed changes, merge into `main`, and push `main` upstream. Reuse the same feature branch for the next change, fast-forwarding it to the latest `main` when needed.
- Never include signing keys, device identifiers, private paths, local SDK configuration or personal captures in public material.

## Build and deploy

1. Use the Gradle wrapper and the versions in [README.md](README.md). Run `./gradlew :app:assembleDebug :app:testDebugUnitTest` or the Windows equivalent. For simulation changes, also run the host checks with assertions enabled. Add regression coverage in `app/src/main/cpp/checks.cpp` or the JVM pacing test as appropriate.
2. During development always install and launch **Dead Mile Dev** only. The published `me.krisomoriso.zombies` app and its saves must stay intact. Never update, stop, uninstall or automate the published game during development. Documentation-only changes do not require a build.
3. Check `adb devices -l`. Target the owner's authorized device. If multiple devices are present, use `adb -s SERIAL` with the verified target. Use the SDK's platform-tools directory if adb is absent from PATH.
4. Build `:app:assembleDev` for the optimized dev version signed with the local debug key. Check that the package ID is exactly `me.krisomoriso.zombies.dev` before using `adb install -r app/build/outputs/apk/dev/app-dev.apk`. Launch with `adb shell am start -W -n me.krisomoriso.zombies.dev/me.krisomoriso.zombies.MainActivity` and verify Dev is foregrounded. Leave the menu ready. Reserve release signing and distribution for explicitly requested releases.
5. Preserve scores, waves and settings. Never uninstall, clear app data or reset records to resolve an install error. If a device prompt, connection or signature issue blocks deployment, report the exact blocker and the simplest necessary user action.
6. Report test, build and device results separately. Mention any unverified behavior. Avoid creating personal records through automated play on the owner's phone.

## Engineering constraints

- Keep the game offline, portrait, API 26+, C++20 and OpenGL ES 3.0. Keep Android lifecycle, input, audio and preferences in Java. Keep gameplay portable and independent of Android headers.
- Maintain straight-ahead fire, three permanent shots plus up to two temporary crate shots, irregular hordes, and separate Classic and Lane records for each difficulty unless the user requests changes. Keep upgrade effects, displayed values, tests, README and docs/playing.md in sync.
- Keep the simulation on the GL thread at 60 fixed steps per second. Use display callbacks and on-demand rendering with 60 FPS by default and optional 30 and 120 FPS targets. Stop work in the background. Avoid busy loops, wake locks, services and unnecessary JNI calls.
- Keep entity storage bounded and contiguous, collisions spatially partitioned and rendering batched. Profile before adding workers or trading clarity for optimization. Distinguish CPU submission time from GPU execution and sustained power measurements.
- When changing the packed JNI result, check both `native-lib.cpp` and `MainActivity.java`. Verify mode switching, pause, restart and record persistence after changes to session state.

## Design direction and backlog

Sections 1, 5 and 9 document approved v1.3 gameplay, section 2 covers v1.4, section 3 covers v1.5 and sections 4, 7 and 8 cover v1.6. Preserve those rules and their regression checks in `checks.cpp` unless the owner requests changes. The other sections are proposals. Follow the owner's next request to choose what to implement. Prioritize Classic, especially Normal. Keep the focus on balance until the owner is happy with it. Keep horizontal aiming manual, rewards permanent and play fully offline. Avoid daily chores, expiring rewards, ads, accounts and artificial waiting.

### Suggested sequence

| Milestone | Scope |
| --- | --- |
| 1.2 | Published with difficulties, coin chests, Locker, separate Dev app and tablet layout. |
| 1.3 | Implemented and approved. Special waves, road objects and new zombies (1, 5, 9). |
| 1.4 | Approved. Weapon evolutions and build variety (2). |
| 1.5 | Approved. Boss encounters (3). |
| 1.6 | Approved. Changing environments, achievements and statistics (4, 7, 8). |
| 1.6.1 | Published. Six-boss rotation, revised event schedule and yellow Electric arcs. |
| 2.0 | Published and feature complete. Includes the 1.6.2 balance work, tougher Normal zombies, scaled crates and revised bosses. |
| Deferred | Overdrive and starting weapons (6, 10). |

Check current code and tags before relying on this snapshot. No release or publication is scheduled automatically. GUIDE.md is a v2.0 reading guide and does not need routine updates.

### v2.0 balance and simulation

The owner gave the green light on 2026-12-30. Prioritize Classic. Keep Overdrive and starting weapons on hold. The previous Normal health wall appeared around 5:40, and Easy could hit the permanent damage ceiling around wave 30. Preserve 10 starting damage and 17 walker HP. After reaching wave 51 with only one damaging hit the owner approved a focus on sustained pressure. Easy should be relaxing but engaging, Normal should demand attention while allowing recovery, and Hard should punish lapses. All three need active movement. Treat run duration as a secondary metric. Never force a timed death.

- The second wave 51 review led to the v2.0 candidate. Keep the existing horde sizes, speeds, linear gains, evolutions, boss health and unconditional armor. Normal zombie HP ramps toward +25% by wave five, bounded by Hard HP. Never deliberately force a gap-only escape on Normal. Coin chests now require 1.5 seconds of nominal primary fire and supply crates still cost 0.5 seconds. The v2.0 desktop comparison with movement prediction and boss baiting is in build/pressure/V2.md.
- After the next playtest the owner approved smoother early progression. Scale pack sizes gradually from wave 1 to 15, with the original maximum size and minimum spacing. Medkits still enter the Classic pool at 75 HP or less, with unchanged odds. Restore 25/20/15 HP on Easy/Normal/Hard. The owner treats Dev sessions as disposable during updates. Keep the published app separate.
- Keep the 20% Normal Classic density bonus after the introductory pack, with two or three specialists. Increase side pressure with occasional two-door ambushes and preserve the 0.85 second warning on both doors. Keep enemy speeds unchanged. Lane has less room and no medkits, so use smaller increases there.
- Lock each crate's cost when it spawns. See README.md for the formula. Keep progress lights proportional and the crates fixed to the road. Keep bosses 50% tougher than the initial balance build at equal weapon DPS and difficulty. Shorten idle time without cutting attack warnings.
- Use the fixed gains in README.md. Small percentage upgrades still reached the ceiling in under 40 minutes in simulations. Carry half points between upgrades. Filter capped choices, show MAX and handle zero or one offer safely. Preserve the Lane target price and progress across a boss. Lane retains its five weapon options.
- Boss victories still grant armor and coins. Offer two distinct useful upgrades without penalties when possible. Count the chosen reward toward Mk milestones and refresh invalid paused offers. Keep the reward and evolution choices distinct across pause, resume and restart.
- Compare changes with the portable simulator on the desktop before asking the owner for long playtests. Keep probes under ignored build/ and out of the APK. The initial local v1.6.2 reference is build/b162/REPORT.md and sim.cpp. See build/pressure/REPORT.md for the later pressure trials and their assumptions. Track damage and healing per five minutes, low health, armor spent, boss encounters, dodges, longest clean stretch and crates opened or missed. Compare deliberate targeting with incidental fire. Use the same seeds across versions, both modes and all difficulties. Compare stationary, Heavy/Frenzy, balanced, multishot and penetration strategies. Measure real deaths without immunity, including boss time. Separate projections from observed outcomes. The immunity-based endurance checks only verify game logic.

### 1. Special waves

Announce a random event three seconds before waves 5, 12, 17, 22 and every five waves thereafter in both modes. Avoid consecutive repeats and keep existing enemies on the road. Reserve wave 10 and every fifth wave thereafter for bosses.

- **Stampede** fills the road with tightly packed, weaker walkers.
- **Blitz** sends only runners.
- **Demolition** clusters bombers for large chain reactions.
- **Ambush** sends hordes through side doors with warning lights.
- **Armored Division** sends slow, heavily armored enemies.
- **The Swarm** uses large numbers of smaller zombies.
- **Gold Rush** speeds up packs and spawns three coin chests. Allow multiple unopened chests on the road so missing one never delays the next.

### 2. Weapon evolutions

Mk 2, 3 and 4 require 3, 10 and 40 weapon upgrades respectively. Medkits do not count. In both modes pause for a choice at Mk 3 and Mk 4, with four distinct offers across the run. The two chosen abilities stack until restart. Keep primary fire straight and prevent secondary effects from farming Lane or crate hits. See docs/playing.md for the seven abilities.

### 3. Boss fights

Rotate the six bosses below from wave 10 every five waves in both modes. Randomize the first attack and subsequent recoveries. Preserve the full 1.2 second warning and locked target for each attack, including follow-ups. Preserve existing Apocalypse unlocks and boss mask bits. Pause gates and Lane progress until victory. Keep attack warnings visible with effects disabled. Victory grants three chests worth of coins and one armor charge up to a maximum of three. Each blocks one hit. Armor resets on restart.

- **The Juggernaut** has two breakable shoulder plates, an exposed weak point and a lane charge with a one-in-three chance of a second, separately aimed charge.
- **The Mother** advances slowly while spawning smaller zombies. Warn on both doors before the second brood arrives from the sides.
- **The Convoy** is an armored vehicle overrun by zombies. Each intact section releases two runners at lock-on. Breaking individual sections still releases hordes.

- **The Spitter** drops ground-fixed acid. Side sacs control attack frequency and the open mouth takes double damage.
- **The Twins** alternate charges and occasionally charge both lanes together. The survivor enrages after 1.5 seconds.
- **The Behemoth** retargets a second slam, changes patterns as armor breaks and exposes its heart for the last quarter of health.

### 4. Changing environments

Show distance traveled through procedural scenery and palette changes. The route is abandoned city (waves 1–5), industrial district (6–10), broken highway (11–15), military checkpoint (16–20), underground tunnel (21–25) and nuclear wasteland (26–30). Keep road boundaries, projectiles, doors and enemy silhouettes legible. Repeat this sequence every 30 waves indefinitely without resetting gameplay progression.

### 5. Road objects and ground movement

- Keep road objects, acid pools, coin chests and both weapon crates fixed to the pavement. Use `Game::scrollRoad()` and the same `roadSpeed` as the lane markings, including interpolation at 120 FPS. Avoid independent travel timers. Unopened crates remain visible past the player until offscreen.
- The striped barricade is indestructible. It holds zombies back as the pavement moves. Bullets pass over it without losing damage or penetration. When aligned, the player automatically vaults over it while steering and firing normally. Zombies held against it cannot deal contact damage during the crossing.
- Barrels explode in one hit and cars in five. Transformers stun nearby enemies for two seconds. Ammo boxes fire 24 radial rounds. Keep blast processing bounded and reuse the collision grid.

### 6. Overdrive

Consecutive kills fill a meter. A full meter automatically triggers about five seconds of faster fire, a glowing weapon, distinctive projectiles, stronger impacts and an activation sound. Respect sound and effects settings. Test whether powerful builds can sustain the bonus indefinitely.

### 7. Achievements and exclusive cosmetics

Track achievements locally and grant permanent, cosmetic-only unlocks. Equip rewards from Stats → Achievements. Credit existing score and Hard wave records.

| Goal | Reward |
| --- | --- |
| Kill 10,000 zombies across runs | Crimson suit |
| Reach wave 20 on Hard | Obsidian weapon skin |
| Reach wave 10 without taking damage | Whiteout suit |
| Reach a 250-kill streak | Inferno weapon skin |
| Detonate 15 bombers in one chain | Reactor skin |
| Score 2 million points | Royal Navy suit |
| Defeat every boss | Apocalypse suit |

Keep Royal Navy visually distinct from the existing Navy suit. Preserve saved ownership bits, equipped items, wallet and previous records.

### 8. Post-game and lifetime statistics

Show new records, wave reached, survival time, kills, shots fired, accuracy, longest streak, damage dealt, coins earned and final weapon build on the results screen. Keep Retry easy to reach. Add lifetime statistics accessible from the main menu. Count each primary pellet once and credit at most one hit per pellet. Include chain kills and secondary damage, exclude overkill and keep independent bomber chains separate. Preserve the existing profile fields and separate 64-bit lifetime counters.

### 9. New zombie types

- **Splitter** divides into two smaller zombies when killed away from the player, subject to pool capacity.
- **Shield bearer** has 54 base HP before scaling. Direct hits and shots intercepted for nearby zombies behind it consume all remaining penetration, even on a killing blow. Match the collision area to the broad blue shield. Draw its white chevron above the crowd, show a cyan health bar when damaged and mark protected enemies with a cyan line.
- **Leaper** signals a jump toward the player's position.
- **Medic** regenerates nearby zombies.
- **Volatile** leaves acid fixed to the pavement. Allow 0.35 seconds of grace on creation, then keep it hazardous until it scrolls offscreen. Never expire it on a timer.
- **Golden zombie** is a rare, fast coin carrier worth one extra coin on any difficulty.

Use distinct silhouettes and warnings so players can prioritize targets by steering. Bound secondary spawns and use spatial queries for nearby effects.

### 10. Starting weapon selection

Let players spend earned coins to unlock alternative starting weapons. Keep the assault rifle competitive. Consider a slow, wide-spread shotgun, low-damage rapid minigun, high-damage penetrating sniper rifle, slow area-damage grenade launcher and short-range continuous flamethrower. Keep weapon mechanics separate from purchased skins and check how each interacts with Split, fire-rate upgrades and hit-based crate and Lane costs.
