# Reading Dead Mile

This guide follows the [v2.0 release](https://github.com/KrisoMoriso/DeadMile/tree/v2.0). It uses symbol names so you can keep following along as the files change. For build requirements and current game rules, see the [README](README.md).

**Start with [game.cpp](app/src/main/cpp/game.cpp) and jump to `Game::update()` near the bottom.** Imagine stopping the game, advancing time by exactly 1/60 of a second, then stopping again. This function tells you what just happened. You can understand most of the game before opening Android Studio or reading a shader.

## A reading path

Read the named functions on each pass. Skip the bodies of unfamiliar calls until you know what question you want them to answer. In Android Studio, use **Shift twice** to find a symbol, **Ctrl+B** to follow a declaration and **Alt+Left** to return on the default Windows keymap.

| Pass | Open | Question to answer before moving on |
| --- | --- | --- |
| 1 · One tick | [game.cpp](app/src/main/cpp/game.cpp) → `update`, `start`, `drag`, `fire` | Which values change each tick, and which survive a restart? |
| 2 · State | [game.h](app/src/main/cpp/game.h) → `Game`, `Weapon`, `Zombie`, `Bullet`, `Pool` | Where does a bullet live between frames? |
| 3 · One hit | [checks.cpp](app/src/main/cpp/checks.cpp) → `hordeChecks`, then `Game::collide` and `Game::kill` | How can a single bullet kill three enemies? |
| 4 · The road | [encounters.cpp](app/src/main/cpp/encounters.cpp) → `advanceWave`, `planPack`, `spawnZombie`, `moveEnemies` | When does a planned zombie become a live one? |
| 5 · A boss | [bosses.cpp](app/src/main/cpp/bosses.cpp) → `beginBoss`, `scheduleAttack`, `updateBoss`, `resolveBoss` | How can the wait be unpredictable while the warning always lasts 1.2 seconds? |
| 6 · The phone | [MainActivity.java](app/src/main/java/me/krisomoriso/zombies/MainActivity.java) → `Stage`, then [native-lib.cpp](app/src/main/cpp/native-lib.cpp) → `JNI(frame)` | Who asks for a frame, and who advances time? |
| 7 · Pixels | [renderer.cpp](app/src/main/cpp/renderer.cpp) → `draw`, `battle`, `hero`, `box`, `rect`, `initGraphics` | How does a character made of many rectangles reach the GPU? |

If you have ten minutes, do passes 1 and 2. Then choose a question.

- [How does my finger move the player?](#follow-a-drag-with-actual-numbers)
- [How does Java call C++?](#how-java-reaches-c)
- [Why can one bullet kill three enemies?](#follow-one-bullet-through-a-horde)
- [What makes wave 31 special?](#how-difficulty-grows)
- [How does the Juggernaut work?](#a-boss-from-spawn-to-reward)
- [Why can two kills count as one hit?](#from-a-hit-to-a-saved-statistic)
- [Can I step through a fight without my phone?](#try-it-on-your-computer)

## The mental model

There is one live `Game game` in the anonymous namespace at the top of `native-lib.cpp`. Think of it as the contents of a paused game. The desktop tests can construct their own independent `Game g` because the simulation has no Android dependencies.

```text
Android UI thread                    GL thread
touch → pending input ──────────────→ Stage.onDrawFrame()
display → doFrame() → requestRender()         │
                                             ▼
                                    JNI(frame) in C++
                                      ├─ apply input
                                      ├─ Game::update()  × 0 or more
                                      ├─ draw()          × 1
                                      └─ return flags
                                             │
                                    Java handles sound, saves
                                    and scheduling transitions
```

The UI thread handles the finger and the display clock. The GL thread runs both gameplay and graphics in sequence. That is why the renderer can read the enemy pool without locking each zombie. Java synchronizes the input handoff at the start of `onDrawFrame()`.

### Read one tick in order

Open `Game::update()` and keep [game.h](app/src/main/cpp/game.h) beside it. Trace the normal path with `screen == Screen::Play`. The order answers several gameplay questions.

| In order | What changes | Why the order matters |
| --- | --- | --- |
| `run.ticks`, `total.ticks`, timers and `nextX()` | Both clocks advance. The player moves closer to the target. | The volley later this tick starts from the new position. |
| `scrollRoad()`, `advanceWave()` | Pavement and ground objects move. A new pack or boss may enter. | A freshly spawned enemy can be hit on this tick. |
| `dropCoins()`, `flank()`, `supply()`, then the boss or upgrade logic | The active encounter determines which actions are available. | A Classic gate can upgrade the volley about to fire. A Lane hit happens later inside collision handling. |
| `fire()`, `collide()`, `moveEnemies()` | Shots enter the pool, hits resolve, then ordinary enemies move and make contact. | A walker killed at the player's feet gets removed before it can bite. Boss attacks have already run in `updateBoss()`. |
| Effects, records, `unlockAwards()`, `checkEvolution()` | Visual effects age and the game checks progress. | A milestone can interrupt play before the next tick. |

Use **Find Usages** on a field when you lose the thread. For example, `hp` leads to `hurt()` in [encounters.cpp](app/src/main/cpp/encounters.cpp). It checks immunity first. If armor is available, one charge absorbs the hit and starts 0.62 seconds of immunity. Actual health loss sets `wounded`. Healing later restores HP but leaves that flag set, which matters for the Whiteout achievement.

### Follow a drag with actual numbers

1. On a 1080-pixel-wide playfield, moving 90 pixels right adds `90 × 360 / 1080 = 30` to Java's `delta`. The game uses a logical width of 360. Height depends on the surface aspect ratio. [Playfield.java](app/src/main/java/me/krisomoriso/zombies/Playfield.java) limits the surface width on wide screens.
2. `onDrawFrame()` copies that delta and clears it. Several touch events can contribute to one frame.
3. `JNI(frame)` calls `g.drag(drag)`. Starting at the center, the target moves from 180 to `180 + 30 × 1.24 = 217.2`, within the bounds of 35 and 325.
4. On the next tick, `nextX()` closes 42% of the remaining gap. The player reaches about 195.6. Subsequent ticks keep approaching 217.2 even if the finger stops.
5. `fire()` spawns the volley relative to the player's current `x`. A single shot has zero horizontal velocity. Multiple shots get symmetric slopes. You can verify this in `checks.cpp` by searching for “off-center”.

This gives you three useful places to investigate a steering issue. Check `delta` for input, `target` for sensitivity and bounds, and `x` for smoothing. At 120 FPS the renderer also predicts a fraction of the next steering step.

## How Java reaches C++

Start with these three matching names.

| Location | What to look for |
| --- | --- |
| [app/build.gradle.kts](app/build.gradle.kts) | `externalNativeBuild` tells Gradle which CMake project to build with the Android NDK. |
| [CMakeLists.txt](app/src/main/cpp/CMakeLists.txt) | `add_library(deadmile SHARED ...)` compiles the C++ files into `libdeadmile.so` for each Android CPU architecture. |
| [MainActivity.java](app/src/main/java/me/krisomoriso/zombies/MainActivity.java) | `System.loadLibrary("deadmile")` loads that library. The three `native` declarations have their implementations in C++. |

JNI is the Java Native Interface. In [native-lib.cpp](app/src/main/cpp/native-lib.cpp), expand the `JNI(frame)` macro mentally to `Java_me_krisomoriso_zombies_MainActivity_frame`. Android can find that exported function by its name. `extern "C"` keeps C++ from encoding parameter types into the symbol. The first two arguments are the JNI environment and the Java class because these are static methods. The remaining arguments match the Java declaration.

A detail worth remembering when debugging Dev builds is that the **application ID** ends in `.dev`, while the **Java class** still lives in `me.krisomoriso.zombies`. The class determines the JNI symbol. The application ID gives Dev its own installation and saves.

| Call | Direction and purpose |
| --- | --- |
| `create(profile, totals, options)` | Java supplies saved data when the GL surface is created. C++ initializes graphics and restores the profile. Surface recreation can happen during an existing run. |
| `frame(now, width, height, input, x, y, drag)` | Java supplies time, surface dimensions and input. C++ updates and draws, then returns one integer. |
| `snapshot(profile, totals)` | C++ writes into Java’s existing `int[24]` and `long[10]` arrays. `saveRecords()` writes changed values to local preferences. |

### Decode a frame result

Search for the final `return` in `JNI(frame)` and the line `int flags = frame(...)` in Java. Read them side by side.

| Mask | Meaning |
| --- | --- |
| 1, 2 | Sound and effects enabled, independently |
| 4, 64 | 30 FPS or 120 FPS respectively. Both clear means 60 FPS. |
| 8, 16 | Playing or on the home screen respectively |
| 128 | Save checkpoint, triggered by a wallet change, a wave change or a newly earned award |
| Bits 8–15 | Audio cues extracted with `(flags >>> 8) & 255` |

For example, `267 = 256 + 8 + 2 + 1` means a shot sound, active play, effects and sound enabled, and 60 FPS. Find `cues |= Shot` in `fire()`. Several shots in one frame set the same bit. [Sounds.java](app/src/main/java/me/krisomoriso/zombies/Sounds.java) plays each requested sample once per frame through Android's `SoundPool`.

The input argument travels the other way. Each value selects one command. Zero means no command, 1 means touch down, 2 means Back and 3 suspends an active run. Drag distance travels separately.

## Why a frame and a tick are different

[Pacer.java](app/src/main/java/me/krisomoriso/zombies/Pacer.java) checks deadlines against display callbacks. `pending` prevents stacking render requests while one is outstanding. In C++, `accumulator` collects elapsed seconds. Each call to `update()` consumes exactly 1/60 second of simulated time. A long stall contributes at most 0.1 seconds to limit catch-up work.

| Target | Typical simulation work per rendered frame |
| --- | --- |
| 30 FPS | Two ticks |
| 60 FPS | One tick |
| 120 FPS | Alternating zero and one tick, with interpolation for smooth motion |

Try following the evolution screen through this system. At a milestone, `update()` changes `screen` to `Evolve`. Native code clears the timing state and returns with bit 8 clear. Java stops scheduling gameplay frames. A tap requests a new frame because the surface uses `RENDERMODE_WHEN_DIRTY`. Choosing a card returns to `Play` without simulating the seconds spent reading it.

For backgrounding, follow `onPause()` → `suspendRun()` → the next active frame. The pending suspend command turns a running game into a paused one. The profile stores records, purchases, settings and lifetime statistics. It cannot reconstruct an entire battle after process death.

## Follow one bullet through a horde

Open `hordeChecks()` in [checks.cpp](app/src/main/cpp/checks.cpp). Its first scene is small enough to draw on paper. Four enemies stand 60 units apart. The first two are bombers. A bullet hits the first one.

```text
x = 50          110          170          230
    Bomber A    Bomber B     Walker C     Walker D
       ↑
     bullet
```

The blast radius is 72. A can reach B, but C is 120 units from A. B's explosion reaches C. C has no explosion, so D survives. This explains the assertion for three kills and two rings. Now read `Game::collide()` with that outcome in mind.

1. **Build the grid.** `heads` stores the first enemy index in each 40-unit cell. `links` points to the next enemy in that cell. The grid is rebuilt from current positions each tick. `nearby` reuses it for blasts, electric arcs and other local effects.
2. **Check a moving bullet.** Find `dx`, `dy` and `t` inside the bullet loop. The code projects the vector to an enemy onto this tick's movement segment. Clamping `t` to [0, 1] finds the closest point on that segment. This catches hits between the old and new positions. The squared distance test avoids a square root.
3. **Resolve the victim.** A shield can redirect the hit through `guard`. `Bullet::ids` remembers enemies already hit while the bullet penetrates a crowd. A shield consumes the remaining penetration even on a killing blow.
4. **Resolve deaths.** `damageTarget` calls `kill` and queues dead bombers. The loop over `queue` can append more bombers as it goes. Each enemy dies once, so a queue as large as the enemy pool is sufficient.
5. **Remove dead enemies.** `moveEnemies()` in [encounters.cpp](app/src/main/cpp/encounters.cpp) compacts the pool after collision queries finish. This is also where dead splitters produce children.

### Work through the collision math

Take the first bullet in that test. It starts at `(50, 203)` and moves at `(0, -300)` units per second. During one tick its displacement is `d = (0, -5)`. The vector from the bullet to bomber A is `u = (0, -3)`.

```text
t = clamp(dot(u, d) / dot(d, d), 0, 1)
  = clamp(15 / 25, 0, 1)
  = 0.6

closest point = (50, 203) + 0.6 × (0, -5) = (50, 200)
```

The segment passes through the center of the bomber. In `collide()`, look for `inv`, the reciprocal of the squared displacement. The code computes it once per bullet and multiplies by it for each candidate. Clamping matters because an enemy behind the starting point or beyond the endpoint could lie on the same infinite line.

### Why removal happens late

Look at `Pool::erase(i)` in [game.h](app/src/main/cpp/game.h). If the active array is `[A, B, C, D]`, erasing B copies D into its slot and reduces the count. The live range becomes `[A, D, C]`. Removal takes constant time, but index 1 now means D.

This explains two patterns you will see repeatedly. Loops that erase their own elements often run backwards. The collision grid and blast queue store indices, so the enemy array must stay in the same order until those queries finish. An enemy's `id` remains useful across ticks even when its index changes.

## Trace a feature across files

Weapon evolution is a good second walkthrough because it touches progression, input, rendering and combat. Search these symbols in order.

| Step | Where to read |
| --- | --- |
| Earn an upgrade | `Game::gates()` and `Game::hitLane()` both call `grant()`. Medkits bypass `Weapon::apply()`. |
| Reach a milestone | `Weapon::tier()` looks up `milestones` in `game.h`. `checkEvolution()` selects two offers at upgrade 10 and again at 40. Mk 2 at upgrade 3 changes the gun without pausing. |
| Show the choice | `menu()` calls `evolutionMenu()` in `renderer.cpp`. Both rendering and tap detection use `cardY()`. |
| Equip it | `Game::tap()` calls `Evolutions::choose()`. The deck remembers picks and the `active` bitmask makes `has()` cheap. |
| Apply it | `fire()` decides which rounds are critical or explosive. `collide()` resolves hits and secondary effects. `moveEnemies()` applies the Cryo slowdown. |
| Verify it | `evolutionChecks()` constructs specific situations, advances them and checks the resulting state. `start()` clears the build for the next run. |

For a different feature, reuse the same questions. **Who creates the state? Who changes it? Who draws it? When is it cleared or saved? Which test demonstrates it?**

### A few places that are easy to miss

- **Hordes.** `planPack()` prepares arrivals with a distance called `behind`. As `waves.travel` advances, `advanceWave()` releases them through `spawnZombie()`. The pack is a plan. The enemy pool holds the live actors.
- **Ground movement.** `scrollRoad()` advances lane markings, crates, props and acid by the same distance. For a visual mismatch visible only at 120 FPS, check the corresponding interpolation in `battle()`.
- **Menus.** The Android layout hosts the GL surface. The actual buttons and labels are drawn in `renderer.cpp`. Check their hit areas in `Game::tap()` when moving them.

## How difficulty grows

Read three functions side by side. They answer different questions about the same wave.

1. **How many enemies arrive?** `planPack()` in [encounters.cpp](app/src/main/cpp/encounters.cpp) grows the formation over waves 1–15. It samples irregular positions, trying at most 32 candidates per arrival. An arrival's `behind` distance determines when it enters. The plan holds up to 82 arrivals, and several packs can coexist in the 512-enemy pool.
2. **How hard is each one to kill?** `spawnZombie()` looks up base HP by `Kind` and passes it to `scaledHealth()`. Classic and Lane use different pressure coefficients. Normal also gains a bonus over the first five waves, limited by Hard health.
3. **What does the player gain?** In [game.cpp](app/src/main/cpp/game.cpp), `Weapon::available()` filters offers and `Weapon::apply()` applies fixed gains. Follow ID 3, Rail. It adds 85 speed and 0.5 damage. Starting at 10, two Rail upgrades give stored damage of 10.5 and 11. Both display 11 because `baseDamage()` rounds to the nearest integer. The second upgrade still increases speed.

Try the health calculation for a **wave 5 Normal Classic walker**. Set `w = wave - 1 = 4`. The growth term is `0.15 × 4 + 0.011 × 4² = 0.776`. Normal Classic has coefficient 1, so the code truncates `17 × 1.776` to 30. The Normal bonus would add 8, but Hard yields 36 and the bonus must leave a one-point gap. The walker ends up with **35 HP**. At the starting 10 damage you need four direct hits. At 12 damage you need three.

Wave 31 is where `late = max(0, w - 30)` starts to matter. The formula subtracts `0.007 × late²`. That term and its slope are both zero at the boundary, so the underlying curve bends more gently without a sudden jump. Integer rounding still gives discrete HP steps. Meanwhile `Game::district()` wraps the scenery back to the city through modulo 6. The actual wave counter keeps climbing.

### Why stronger weapons also face tougher crates

`Weapon::crateHits()` estimates how many permanent pellets the gun can deliver in a time window. With 8 volleys per second and 3 pellets, a coin chest costs `ceil(8 × 3 × 1.5) = 36` hits and a supply crate costs `ceil(8 × 3 × 0.5) = 12`. The respective minimums are 6 and 3. Damage per pellet never enters this calculation. Spread and missed shots can make the actual time longer.

The price locks when the crate appears. A temporary spread boost increases `Game::shotCount()` to five while `gun.pellets` stays three. That distinction lets you open an existing chest faster. Compare `UpgradeLane::priceTarget()`, which locks the price as the next target moves to the front and uses a wave-dependent time window.

## A boss from spawn to reward

Open [bosses.cpp](app/src/main/cpp/bosses.cpp) beside the `Boss` struct. Follow the **wave 10 Juggernaut**. The key is that one encounter has two representations. `Game::boss` owns the attack clock and pose. Individual parts live in `enemies` so they can be hit by the same bullets and secondary effects as ordinary zombies.

1. `advanceWave()` reaches wave 10 and calls `beginBoss()`. `Boss::due()` checks the schedule and `Boss::at()` selects the kind. Every five waves the index advances. Wave 40 wraps to the Juggernaut.
2. `beginBoss()` snapshots permanent weapon output. With 20 damage, 8 volleys per second and 3 pellets, that is 480 damage per second. Normal multiplies by 4.5 to get `boss.unit = 2160`. Each shoulder and the later core gets one unit. Temporary boosts and evolutions do not raise this price.
3. `addBossPart()` sets a bit and adds a collision target. Read the low three bits of `parts` as right, core, left from most to least significant. Both shoulders alive gives `101` in binary. Losing the left one leaves `100`.
4. `moveEnemies()` collects destroyed bits while removing dead targets. `resolveBoss()` clears them. When both shoulders are gone it inserts the core, giving `010`. Only destroying that core finishes the encounter.
5. On victory, a surviving player gets three chest rewards, one armor charge up to three, and progress toward Apocalypse. The wave advances and `offerReward()` looks for a weapon upgrade.

### Read the attack clock

`scheduleAttack()` randomizes the starting value of `boss.tick`. The counter may begin partway through recovery. The named thresholds in `game.h` stay fixed.

```text
tick        150                222             246            282
            lockOn             strike          impact         cycle
Juggernaut  |---- 72 ticks ----|-- 24 ticks ---|-- 36 ticks --|
            aim is fixed       charge starts   check hit      reset
```

The warning lasts `72 / 60 = 1.2` seconds regardless of the starting tick or display FPS. The Juggernaut takes another 0.4 seconds to reach the player. Compare the Spitter, which creates acid at `strike`. Search for `drawBoss()` in [renderer.cpp](app/src/main/cpp/renderer.cpp) to see how those same thresholds become a warning on the road.

**Why can the choice screen appear twice in a row?** Both boss rewards and weapon evolutions use `Screen::Evolve`. Inspect `reward[0]`. A nonnegative value means a boss reward is pending. `claimReward()` applies it, clears the reward and calls `checkEvolution()`. If the reward was your tenth upgrade, the second screen offers an evolution. Follow the two branches in `Game::tap()` and `evolutionMenu()` together.

## From a hit to a saved statistic

Start with `statsChecks()` in [checks.cpp](app/src/main/cpp/checks.cpp). It fires three pellets, then deliberately keeps one and sends it through two 17 HP walkers with 50 damage. Predict the results before reading the assertions.

| Counter | Result | Where it comes from |
| --- | --- | --- |
| Shots | 3 | `fire()` counts each primary pellet when emitted. |
| Hits | 1 | `collide()` sets `Bullet::credited` on the first enemy hit. Penetration cannot credit it twice. |
| Accuracy | 33.33% | `Stats::accuracy()` divides credited hits by emitted pellets. |
| Damage | 34 | `damageTarget` counts only health removed, capped at 17 per walker. |
| Kills | 2 | `kill()` counts both ordinary enemies. Boss parts are excluded from this counter. |

Now follow the same data across a restart. `Game::start()` clears `run` and keeps `total`. It copies the selected record into `prior` so `results()` can identify new records even after the best values have been updated during play.

### The save layout

Open `Stage.saveRecords()` and both `JNI(snapshot)` and `JNI(create)`. Java owns the preference keys and reuses the arrays. C++ owns the live values. The order of the fields is their agreement.

| Data crossing JNI | Contents |
| --- | --- |
| `profile[0..17]` | Six triples of best score, wave and run coins. Normal Lane uses record `2 × 1 + 1 = 3`, hence slots 9–11. |
| `profile[18..23]` | Wallet, owned suits, equipped suit, difficulty, owned weapons, equipped weapon. |
| `totals[0..9]` | 64-bit ticks, kills, shots, hits, damage, coins earned, longest streak, longest bomber chain, highest clean wave and boss mask. |
| `options` | Sound, effects and frame-rate bits. Java writes this preference separately. |

For a practical example, follow the Apocalypse suit. `resolveBoss()` sets one bit per defeated kind in `total.bossMask`. Winning the same fight again sets the same bit. `progress()` counts set bits and `unlockAwards()` grants the suit when all six are set. `newAwards` tells the UI about a fresh unlock. The ownership bit survives a restart. Reordering `BossKind` or the cosmetic indices would change the meaning of existing saves.

## How the drawing works

Read [renderer.cpp](app/src/main/cpp/renderer.cpp) from the bottom up. `draw()` clears a counter, chooses `battle()` or `menu()`, uploads the used portion of `batch` and submits one instanced draw. Now follow a single rectangle back to its source.

- `hero()` builds the survivor from calls to `box()`. A box uses its center. `rect()` uses its top-left corner and appends a `Quad` containing bounds and packed color.
- `text()` uses a five-column bitmap per glyph. It merges adjacent lit pixels into rectangles that enter the same batch.
- `initGraphics()` sets the attribute divisors to 1, so each instance gets one set of bounds and one color. The vertex shader uses `gl_VertexID` to generate four corners. It flips the vertical axis because game coordinates increase downward.
- With blending enabled, submission order matters. Find the second pass that draws shield plates above the horde. Drawing them earlier would let nearby enemies cover them.

Try mapping one corner through the vertex shader. On a 360 × 780 logical surface, a corner at `(90, 195)` becomes `(0.25, 0.25)` after division by `size`. Multiplying by `(2, -2)` and adding `(-1, 1)` puts it at `(-0.5, 0.5)` in clip space. The viewport places it one quarter of the way across and down the screen. On a 1080 × 2340 phone that's `(270, 585)` pixels from the top left. Compare this with the inverse scale in the drag example.

One draw call can still contain thousands of rectangles. The [v2.0 performance audit](docs/performance-v2.0.md) shows how the number of instances, area covered, CPU submission time and actual presentation intervals can tell different stories.

## Try it on your computer

The desktop target in [CMakeLists.txt](app/src/main/cpp/CMakeLists.txt) links the simulation and tests. It skips Android, JNI and OpenGL. From the project root in PowerShell with MinGW-w64 `g++` on PATH, build a version with debug symbols and assertions enabled.

```powershell
New-Item -ItemType Directory -Force build/guide | Out-Null
g++ -std=c++20 -g -O0 -Iapp/src/main/cpp app/src/main/cpp/game.cpp app/src/main/cpp/encounters.cpp app/src/main/cpp/bosses.cpp app/src/main/cpp/checks.cpp -o build/guide/checks.exe
.\build\guide\checks.exe
```

The checks print a few summaries and stop on a failed assertion. Keep assertions enabled. The final stress test includes a copy of the game state in every pass, so its timing is useful only when comparing similar builds on the same machine.

### Your first debugger session

Run `gdb -q .\build\guide\checks.exe` in PowerShell, then enter these commands at the GDB prompt.

```gdb
break hordeChecks
run
break mile::Game::collide
continue
finish
print g.streak
print g.score
print g.enemies.count
print g.enemies.data[3].hp
```

The first breakpoint skips all the other checks that call `collide()`. The second stops inside the exact bomber example from this guide. `finish` runs to the end of the function and returns to the test, where `g` is in scope. Expect **3, 60, 4, 10**. The surprising number is 4. Three enemies have died, but the test has only called `collide()`. The pool still contains all four until `moveEnemies()` runs. Use `quit` to leave GDB.

For a second pass, replace `hordeChecks` with `statsChecks`. Inspect `g.run.shots`, `g.run.hits` and `g.run.damage` after the first collision. Then try `attackChecks` with a breakpoint in `mile::Game::scheduleAttack` to see which fields change between attacks.

### Debugging on Android

For Android-specific questions, use the [JVM tests](app/src/test/java/me/krisomoriso/zombies/ExampleUnitTest.java) for pacing and playfield sizing. Use the **debug** variant for native breakpoints and the overlay, and **dev** for optimized playtesting. Both share the Dev installation and saves. The published app is separate.

In debug, tap the score to see timings. `SIM` measures CPU time spent updating the simulation. `GL` measures CPU time preparing and submitting graphics, including driver calls. Neither tells you how long the GPU took or how much battery the phone used. For a trace, search for `Mile simulation` and `Mile GL submission`. See [Device profiling](README.md#device-profiling) for the measurement workflow.
