# Reading Dead Mile

A guided tour of the v1.4 development code. This is a snapshot you can revisit. Later versions may move things around, so the guide uses symbol names instead of line numbers. For build requirements and current game rules, see the [README](README.md).

**Start with [game.cpp](app/src/main/cpp/game.cpp) and jump to `Game::update()` near the bottom.** Imagine stopping the game, advancing time by exactly 1/60 of a second, then stopping again. This function tells you what just happened. You can understand most of the game before opening Android Studio or reading a shader.

## A reading path

Read the named functions on each pass. Skip the bodies of unfamiliar calls until you know what question you want them to answer. In Android Studio, use **Shift twice** to find a symbol, **Ctrl+B** to follow a declaration and **Alt+Left** to return on the default Windows keymap.

| Pass | Open | Question to answer before moving on |
| --- | --- | --- |
| 1 · One tick | [game.cpp](app/src/main/cpp/game.cpp) → `update`, `start`, `drag`, `fire` | Which values change each tick, and which survive a restart? |
| 2 · State | [game.h](app/src/main/cpp/game.h) → `Game`, `Weapon`, `Zombie`, `Bullet`, `Pool` | Where does a bullet live between frames? |
| 3 · One hit | [checks.cpp](app/src/main/cpp/checks.cpp) → `hordeChecks`, then `Game::collide` and `Game::kill` | How can a single bullet kill three enemies? |
| 4 · The road | [encounters.cpp](app/src/main/cpp/encounters.cpp) → `advanceWave`, `planPack`, `spawnZombie`, `moveEnemies` | When does a planned zombie become a live one? |
| 5 · The phone | [MainActivity.java](app/src/main/java/me/krisomoriso/zombies/MainActivity.java) → `Stage`, then [native-lib.cpp](app/src/main/cpp/native-lib.cpp) → `JNI(frame)` | Who asks for a frame, and who advances time? |
| 6 · Pixels | [renderer.cpp](app/src/main/cpp/renderer.cpp) → `draw`, `battle`, `hero`, `box`, `rect`, `initGraphics` | How does a character made of many rectangles reach the GPU? |

If you have ten minutes, do passes 1 and 2. If you're curious about Java and C++ first, go straight to [the bridge](#how-java-reaches-c).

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
| `create(profile, options)` | Java supplies saved data when the GL surface is created. C++ initializes graphics and restores the profile. Surface recreation can happen during an existing run. |
| `frame(now, width, height, input, x, y, drag)` | Java supplies time, surface dimensions and input. C++ updates and draws, then returns one integer. |
| `snapshot(profile)` | C++ fills an existing Java integer array. `saveRecords()` writes changed values to local preferences. |

### Decode a frame result

Search for the final `return` in `JNI(frame)` and the line `int flags = frame(...)` in Java. Read them side by side.

| Mask | Meaning |
| --- | --- |
| 1, 2 | Sound and effects enabled, independently |
| 4, 64 | 30 FPS or 120 FPS respectively. Both clear means 60 FPS. |
| 8, 16 | Playing or on the home screen respectively |
| 128 | Save checkpoint, triggered by a wallet or wave change |
| Bits 8–15 | Audio cues extracted with `(flags >>> 8) & 255` |

For example, `267 = 256 + 8 + 2 + 1` means a shot sound, active play, effects and sound enabled, and 60 FPS. Find `cues |= Shot` in `fire()`. Several shots in one frame set the same bit. [Sounds.java](app/src/main/java/me/krisomoriso/zombies/Sounds.java) plays each requested sample once per frame through Android's `SoundPool`.

The input argument travels the other way. Its values are commands, not a bitmask. Zero means no command, 1 means touch down, 2 means Back and 3 suspends an active run. Drag distance travels separately.

## Why a frame and a tick are different

[Pacer.java](app/src/main/java/me/krisomoriso/zombies/Pacer.java) checks deadlines against display callbacks. `pending` prevents stacking render requests while one is outstanding. In C++, `accumulator` collects elapsed seconds. Each call to `update()` consumes exactly 1/60 second of simulated time. A long stall contributes at most 0.1 seconds to limit catch-up work.

| Target | Typical simulation work per rendered frame |
| --- | --- |
| 30 FPS | Two ticks |
| 60 FPS | One tick |
| 120 FPS | Alternating zero and one tick, with interpolation for smooth motion |

Try following the evolution screen through this system. At a milestone, `update()` changes `screen` to `Evolve`. Native code clears the timing state and returns with bit 8 clear. Java stops scheduling gameplay frames. A tap requests a new frame because the surface uses `RENDERMODE_WHEN_DIRTY`. Choosing a card returns to `Play` without simulating the seconds spent reading it.

For backgrounding, follow `onPause()` → `suspendRun()` → the next active frame. The pending suspend command turns a running game into a paused one. The profile stores records and purchases. It cannot reconstruct an entire battle after process death.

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

### Why removal happens late

Look at `Pool::erase(i)` in [game.h](app/src/main/cpp/game.h). If the active array is `[A, B, C, D]`, erasing B copies D into its slot and reduces the count. The live range becomes `[A, D, C]`. Removal takes constant time, but index 1 now means D.

This explains two patterns you will see repeatedly. Loops that erase their own elements often run backwards. The collision grid and blast queue store indices, so the enemy array must stay in the same order until those queries finish. An enemy's `id` remains useful across ticks even when its index changes.

## Trace a feature across files

Weapon evolution is a good second walkthrough because it touches progression, input, rendering and combat. Search these symbols in order.

| Step | Where to read |
| --- | --- |
| Earn an upgrade | `Game::gates()` and `Game::hitLane()` both call `grant()`. Medkits bypass `Weapon::apply()`. |
| Reach a milestone | `Weapon::tier()` looks up `milestones` in `game.h`. The end of `update()` draws two offers and changes screens. |
| Show the choice | `menu()` calls `evolutionMenu()` in `renderer.cpp`. Both rendering and tap detection use `cardY()`. |
| Equip it | `Game::tap()` calls `Evolutions::choose()`. The deck remembers picks and the `active` bitmask makes `has()` cheap. |
| Apply it | `fire()` decides which rounds are critical or explosive. `collide()` resolves hits and secondary effects. `moveEnemies()` applies the Cryo slowdown. |
| Verify it | `evolutionChecks()` constructs specific situations, advances them and checks the resulting state. `start()` clears the build for the next run. |

For a different feature, reuse the same questions. **Who creates the state? Who changes it? Who draws it? When is it cleared or saved? Which test demonstrates it?**

### A few places that are easy to miss

- **Hordes.** `planPack()` prepares arrivals with a distance called `behind`. As `waves.travel` advances, `advanceWave()` releases them through `spawnZombie()`. The pack is a plan. The enemy pool holds the live actors.
- **Ground movement.** `scrollRoad()` advances lane markings, crates, props and acid by the same distance. For a visual mismatch visible only at 120 FPS, check the corresponding interpolation in `battle()`.
- **Menus.** The Android layout hosts the GL surface. The actual buttons and labels are drawn in `renderer.cpp`. Check their hit areas in `Game::tap()` when moving them.
- **Saves.** `Game::record()` selects `2 * difficulty + laneMode`. For Normal Lane that gives record 3, occupying profile slots 9–11. The six records use slots 0–17. Slots 18–23 hold wallet, suit ownership, equipped suit, difficulty, weapon ownership and equipped weapon. Compare Java's `keys` with both `JNI(create)` and `JNI(snapshot)` before changing the layout. Cosmetic indices are saved as ownership bits, so reordering them changes what existing players own.

## How the drawing works

Read [renderer.cpp](app/src/main/cpp/renderer.cpp) from the bottom up. `draw()` clears a counter, chooses `battle()` or `menu()`, uploads the used portion of `batch` and submits one instanced draw. Now follow a single rectangle back to its source.

- `hero()` builds the survivor from calls to `box()`. A box uses its center. `rect()` uses its top-left corner and appends a `Quad` containing bounds and packed color.
- `text()` uses a five-column bitmap per glyph. It merges adjacent lit pixels into rectangles that enter the same batch.
- `initGraphics()` sets the attribute divisors to 1, so each instance gets one set of bounds and one color. The vertex shader uses `gl_VertexID` to generate four corners. It flips the vertical axis because game coordinates increase downward.
- With blending enabled, submission order matters. Find the second pass that draws shield plates above the horde. Drawing them earlier would let nearby enemies cover them.

One draw call can still contain thousands of rectangles. Check both the CPU cost of preparing them and the amount of screen area they cover when investigating performance.

## Try it on your computer

The desktop target in [CMakeLists.txt](app/src/main/cpp/CMakeLists.txt) links the simulation and tests. It skips Android, JNI and OpenGL. From the project root in PowerShell with MinGW-w64 `g++` on PATH, build a version with debug symbols and assertions enabled.

```powershell
New-Item -ItemType Directory -Force build/guide | Out-Null
g++ -std=c++20 -g -O0 -Iapp/src/main/cpp app/src/main/cpp/game.cpp app/src/main/cpp/encounters.cpp app/src/main/cpp/checks.cpp -o build/guide/checks.exe
.\build\guide\checks.exe
```

The checks print a few summaries and stop on a failed assertion. For a first debugging session, open that executable in a C++ debugger such as GDB. Break at `hordeChecks`, then step into its first `g.collide()`. Watch `tail`, `g.streak`, `g.score` and `g.enemies.data[3].hp`. Predict the values before stepping over the blast loop. You should finish with two queued bombers, three kills, 60 points and 10 HP on the last walker.

For Android-specific questions, use the [JVM tests](app/src/test/java/me/krisomoriso/zombies/ExampleUnitTest.java) for pacing and playfield sizing. Use the **debug** variant for native breakpoints and the overlay, and **dev** for optimized playtesting. Both share the Dev installation and saves. The published app is separate.

In debug, tap the score to see timings. `SIM` measures CPU time spent updating the simulation. `GL` measures CPU time preparing and submitting graphics, including driver calls. Neither tells you how long the GPU took or how much battery the phone used. For a trace, search for `Mile simulation` and `Mile GL submission`. See [Device profiling](README.md#device-profiling) for the measurement workflow.
