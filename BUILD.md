# Xenon 2 for Magic V5 • Android test port 0.1

Keep all personal game archives outside the repository. Keep this source ZIP intact at the root as Xenon2-V5-source.zip. Place the separate workflow at .github/workflows/android.yml. Committing the workflow starts a build. You can also use Actions → Build Magic V5 APK → Run workflow. Download Xenon2-Magic-V5 from the completed run's Artifacts and extract the APK. The runner generates a temporary signing key per run. A replacement APK from a later build may require uninstalling the previous one, which removes imported files and local progress. Keep the original ZIP.

On Android, put both RAR volumes together. Extract the first volume with a split-RAR capable tool to obtain Xenon2_Cd32.zip. Leave that inner ZIP intact. Open the installed app, choose the inner ZIP and allow the first import to finish in the foreground. Leave 800 MB free beyond the ZIP. The import is specific to the supplied CD32LOAD edition. It checks the ISO digest and converts the twelve WAV files in their original numbered order. No network or shared storage permission is requested. Game files are excluded from this source and build.

Open the inner display and rotate to landscape for the closest match. Use FIRE for menu selections and shooting. Move with the ring on the left. B activates the secondary action. The top controls switch between full stretch and proportional fit, pause/resume, and hide/show the pad. Back pauses, then exits when already paused. Controller inputs include D-pad, left stick, A, B and Start. Full stretch is the default and can alter proportions. Fit leaves space around the picture. The original 320 by 256 framebuffer is scaled to the current view.

Based on xenon2-recomp 0.3.0 (GPL-3.0-or-later). This port adds an Android Java host and JNI bridge, CD32 disc recognition, speech decompression, Android hooks in runtime/main.cpp and Linux runner scripts. It uses the Musashi interpreter and the upstream Amiga hardware model. The shared library compiles for arm64-v8a. See LICENSE and THIRD-PARTY-NOTICES.md. Game data is separate.

Local test scope
* On Linux the modified importer recognised the supplied executable and wrote 95 files. The upstream 6000-frame CDTV level1_play replay matched 12 frame hashes and 12 audio hashes with CD music off as in the reference test.
* A separate run with CD music enabled opened all 12 tracks and reported zero failed game file opens. The Java ZIP processing code was exercised on a desktop JVM with Android UI and native calls stubbed. The extracted PCM files and manifest matched the independently produced test set.
* A Linux harness exercised the mobile core callbacks for 2700 frames. Android compilation, device rendering, touch response, fold transitions, controller mapping and audible playback still need a real device test.

To repeat the reference replay on Linux with GCC and the user-supplied ISO from the inner ZIP, run bash build.sh, then bash verify.sh /path/to/xenon2_data.iso. The Android workflow uses build.sh android and package.sh instead. No Gradle or SDL installation is required.
