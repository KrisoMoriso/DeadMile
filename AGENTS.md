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
- Maintain straight-ahead fire, three permanent shots plus up to two temporary crate shots, irregular hordes, and separate Classic and Lane records for each difficulty unless the user requests changes. Keep upgrade effects, displayed values, tests and README in sync.
- Keep the simulation on the GL thread at 60 fixed steps per second. Use display callbacks and on-demand rendering with 60 FPS by default and optional 30 and 120 FPS targets. Stop work in the background. Avoid busy loops, wake locks, services and unnecessary JNI calls.
- Keep entity storage bounded and contiguous, collisions spatially partitioned and rendering batched. Profile before adding workers or trading clarity for optimization. Distinguish CPU submission time from GPU execution and sustained power measurements.
- When changing the packed JNI result, check both `native-lib.cpp` and `MainActivity.java`. Verify mode switching, pause, restart and record persistence after changes to session state.