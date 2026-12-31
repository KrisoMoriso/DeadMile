# Dead Mile 2.0 performance audit

Base commit b6ed85e. All instrumentation and alternative rendering code stayed under the ignored build directory. No gameplay or source changes. The test used the optimized arm64 Dev build with temporary instrumentation, separate preferences, profile writes disabled, sound off and effects on.

## Host results

- The C++20 assertion suite passed with g++ -O2. The 512 enemy / 768 shot collision test including a game state copy averaged 0.129 ms over 1,000 passes on this PC. This is a stress test, not a phone frame budget.
- Debug and Dev assembled and the two JVM tests passed including the deterministic 60, 90, 120 and 144 Hz pacing checks.
- A separate instrumented host run used the actual simulation and the CPU portion of battle() at 360 x 780. It followed the endurance test through wave 42 on all six combinations with damage immunity. The probe counted ordinary C++ operator new calls in gameplay. It excludes libc internals, Android, GPU driver allocations and the Java heap.
- The six runs covered 312,125 ticks, with zero observed operator new calls. Game occupies 91,192 bytes on this host. The 32,768 instance batch reserves 640 KiB, and the renderer uploads only the populated prefix once per frame. The highest instance count observed was 5,364 (16.4%). The largest observed horde was 195. The renderer silently stops appending at capacity, which these runs never approached.
- Simulation averaged 1.27 to 2.11 microseconds per tick. Pack creation ticks averaged 8.68 to 13.82 microseconds including ordinary simulation. CPU generation of quads averaged 8.42 to 9.72 microseconds. The current bounded placement loop is a poor candidate for extra complexity. Keep the 40-unit collision grid, contiguous pools and single simulation thread.
- At Normal Classic, the average frame contained 2,423 quads including 898 starting at the HUD. With the phone benchmark scene on desktop, effects off reduced average instances from 2,227 to 1,688. Geometry coverage changed little (3.20 to 3.18 screens).
- Coverage estimate sums the viewport-clipped area of all submitted rectangles every tenth tick. It excludes the clear. It cannot measure GPU time, tile optimizations, memory bandwidth or power. Normal Classic averaged 3.32 screens of geometry, only 0.05 of which used partial alpha. The first three rectangles of road() overlap the asphalt. Substituting two narrow pairs for the two underlying layers in an isolated copy reduced coverage to 1.66 with two extra instances and the same draw count. Across all six runs the ranges were 3.31-3.44 vs 1.65-1.79.

## Device protocol

All phone measurements in this audit used a Samsung Galaxy S25 FE.

The unplugged run uses three consecutive 100-second segments with caps of 60, 30 and 120. It resets the simulation to the same Normal Classic wave 31 seed, patterned horizontal steering, late-game weapon, Critical and Electric, restoring HP each tick. This synthetic route allows reproducible comparison without modifying any personal runs. It is not a battery life forecast. Charge, current, voltage, system thermal status, battery temperature, app CPU time, ART counters and display refresh are sampled about every five seconds. The logger adds work and allocations. The first few seconds around each switch are excluded for power samples. The frame log records fixed steps, GL thread timestamps and instance counts. Native durations are elapsed wall time on the submitting thread and include stalls. They exclude Java, swap and GPU completion.

The separate connected graphics test alternates the current road (A) and narrow strips (B) in five-second ABBA blocks per target. It replays the same five seconds of the wave at each block. EGL frame IDs link submission with rendering completion and display presentation timestamps when supported. A fence interval includes driver queuing and swap overhead and does not isolate GPU execution. The phone can vary clocks. No direct battery saving can be inferred from this short connected test.

## Device measurements

20,990 logged frames over 300 seconds on battery. CPU durations below are per rendered frame, so 30 FPS normally includes two simulation ticks and 120 FPS often includes zero. App CPU is process CPU time divided by wall time, as a fraction of one logical core. It includes the instrumentation. The phone reported 120 Hz in all three segments.

| Cap | GL thread FPS | Mean sim ms | Mean build + submit ms | Combined p99 ms | Process CPU | Whole phone current mean ± sample SD |
|---|---|---|---|---|---|---|
| 60 | 59.995 | 0.080 | 0.634 | 1.312 | 33.8% | 227 ± 38 mA |
| 30 | 30.005 | 0.180 | 0.841 | 1.870 | 25.4% | 206 ± 60 mA |
| 120 | 119.915 | 0.013 | 0.302 | 0.510 | 42.0% | 286 ± 70 mA |

The figures include the transition between caps. One 120 FPS submission took 8.54 ms. The route reached wave 35, at most 79 zombies, 94 bullets, 220 particles and 3,773 instances. Particle capacity was reached, as intended. A single instanced draw uploads roughly 44.5 KB per average frame. The GL column includes CPU generation of the scene and driver calls. Differences between caps may include dynamic clock speeds.

All 61 battery observations through the end of the run showed thermal status 0. Battery temperature ranged from 24.0 to 24.5 C. The charge counter fell by 18.84 mAh to the sample just after gameplay and another 4.71 mAh in the next five seconds on the menu. The counter reports coarse 4.71 mAh steps. The sampled discharge current averaged 240 mA over the full run. Each row uses 19 interior readings. Use the results as directional evidence only, especially for the small difference between 30 and 60. A longer randomized test with fixed brightness and repeated cycles would be needed for reliable battery and thermal comparisons.

ART recorded one GC in the first five seconds, then none through the end. Managed allocations were about 22 KB/s across caps including the sampling harness. The regular Java frame path reuses its arrays, and preference snapshots occur on checkpoints and static screens. This benchmark omits sound and preferences, so it cannot exclude rare stalls in those systems.

## Presentation and graphics comparison

The connected EGL test yielded 4,186 valid presentation and completion timestamps. The final six frames were still in the sampling queue. Excluding the first second and last third of a second of each cap, the combined A/B presentation results were as follows.

| Target | Presented FPS | Median frame interval | p99 interval | Longest |
|---|---|---|---|---|
| 60 | 59.93 | 16.67 ms | 17.22 ms | 33.39 ms |
| 30 | 30.00 | 33.33 ms | 41.65 ms | 49.98 ms |
| 120 | 119.85 | 8.33 ms | 8.63 ms | 16.74 ms |

Mean time in ms from end of native draw to the rendering completion fence, excluding the first second and final third second of each five-second block.

| Target | A | B | B | A |
|---|---|---|---|---|
| 60 | 1.958 | 3.114 | 2.244 | 2.876 |
| 30 | 3.675 | 3.276 | 3.221 | 3.706 |
| 120 | 2.529 | 2.097 | 1.933 | 2.268 |

The narrow-strip version completed sooner at 30 and 120, but the 60 results were inconsistent and on average slower. Keep the current implementation until a longer randomized comparison demonstrates a repeatable advantage at the default setting. In this connected probe GL mtrack stayed at 9,932 KiB in four samples, with total process PSS around 69 to 75 MiB. A short sample cannot rule out slow leaks.

## Screen-on comparison at 120 FPS

How much more battery does playing use than leaving the Android launcher visible? A second unplugged test held the system brightness setting at 74/255 for both phases. It ran the same instrumented Normal Classic scenario at 120 FPS for three minutes, restarting the scripted route after 100 seconds. It then opened the Android home screen for three minutes. The GL thread delivered 119.97 frames/s on average. Perfetto sampled Android's battery current once per second throughout. Each row uses the middle 150 seconds, dropping 15 seconds at either end to avoid the USB and launcher transitions.

| Screen | Mean current | Median current | Five consecutive 30-second means (mA) |
| --- | ---: | ---: | --- |
| Dead Mile Dev, 120 FPS | 287.8 mA | 262.9 mA | 308, 269, 322, 261, 279 |
| Android home screen, idle | 178.7 mA | 157.0 mA | 186, 181, 176, 176, 174 |

The mean difference was **109 mA**, about **61% above the idle home screen**. At that rate, ten minutes of play would draw about 18 mAh more than leaving the home screen lit for ten minutes. The medians differ by 106 mA, so brief current spikes alone do not explain the gap.

This measures the entire phone, including changes in displayed content, display refresh behavior and unrelated background work. The sound was off and effects were on. The coarse charge counter moved by two 4.71 mAh steps in each analysis window, too little resolution to independently verify the difference. This is a short, single-order comparison. The earlier 30 and 60 FPS measurements had no matched idle baseline.

## Recommendation

Keep the 60 FPS default. 30 reduced CPU work and had the lowest mean current, with a noisy difference from 60. 120 delivered close to the requested presentation rate at the highest current. The phone reported 120 Hz even at lower caps. A separate experiment requesting 60 Hz at the lower caps might be useful, but the reported logical refresh rate alone does not establish physical display power. No evidence supports adding workers, lowering resolution, cutting particles or altering balance.

Regular Dev was restored with an APK hash match. A ten-second menu check showed about 0.01 seconds of process CPU time. The background lifecycle was reviewed in source only. The Activity removes the frame callback, marks the stage inactive, pauses the GL surface, snapshots progress and pauses sound. No live background or long thermal soak test was performed.
