# LIGHTWELL — release checklist

What the release build is, what was checked, and the steps only the owner can take. Built with
`scripts\build-android.ps1 -Config release -Offline`; the APK is
`android\app\build\outputs\apk\release\app-release.apk`. Numbers from the local release build of 2026-11-26 (commit
after `867c240`); the version becomes 1.0.0 on the owner's yes (P7).

## The build

| Item | Value | Checked how |
|---|---|---|
| Package | `dev.lightwell.game`, version 1.0.0 (code 1; GitHub builds number themselves `build-<n>`) | `aapt2 dump badging` |
| Android | minSdk 29 (Android 10), targetSdk 36 | `aapt2 dump badging` |
| ABI | arm64-v8a only | `aapt2 dump badging` (`native-code`) |
| Native code | CMake `Release`, stripped; `libmain.so` 1.01 MB (the ten songs and the glass set are made in code at start), `libSDL3.so` 1.78 MB | `tar -tvf` on the APK |
| Size | 2.98 MB (limit 15 MB) | file size |
| 16 KB pages | Verification successful | `zipalign -c -P 16 -v 4` (build-tools 36) |
| Debuggable | No | `aapt2 dump badging` (no `application-debuggable`) |
| App arguments | Ignored unless the build is debuggable | `LightwellActivity.java`; to check on the Moto: `scripts\release-check-android.ps1 -Serial moto` (**not run: no phone attached**) |
| Permissions | `VIBRATE` (haptics), `INTERNET` (the update check); GitHub builds also `REQUEST_INSTALL_PACKAGES` (the updater; never in a Play build) | `aapt2 dump badging` |
| Network | One request a launch, GitHub builds only: the latest release's number (`docs/RELEASE_PIPELINE.md`). No analytics, ads or accounts | `LightwellActivity.checkForUpdate` |
| Data collected | None. The only file is the save (`save.txt`: best scores, furthest Track, settings) in the app's private storage | `src/game/save.cpp` |
| Orientation | Portrait | manifest, `SDL_HINT_ORIENTATIONS` |
| Name and icon | "LIGHTWELL"; adaptive icon (a lit glass elbow with its neon core in the shaft) from `tools/make_icon.py` | `aapt2 dump badging`, `captures/icon_512.png` |
| Flashing notice | Shown on a fresh install before the title | the flow test's first steps; `--picture screen_notice` |

## Content notes for a store listing

- **Content rating:** abstract glass and light, no violence, no text chat, no user content, no purchases, no ads, no
  data sharing. Expected Everyone / PEGI 3 (the questionnaire is the owner's).
- **Photosensitivity:** a notice on first launch. `tools/flash_audit.py` on the 4-row burst, the Drop and the Track
  change (150 frames at 60 Hz): at most three brightness swings of 10% in any second with effects on, none on the Drop
  with REDUCE FLASHING (which halves the beat, removes the Drop's bloom burst, the aberration and the burst's vault
  flash, halves the shaft's flood and caps shake at 2 px).
- **Accessibility:** shards differ by shape and by three hues far apart on the wheel; REDUCE FLASHING; on-screen
  buttons or gestures (SETTINGS, BUTTONS); a drag-distance setting; an audio sync setting.
- **Credits** (in SETTINGS): Roboto (Apache 2.0), SDL 3 (zlib). Sound, music and art are made in code
  (`docs/LICENSES.md`).

## GitHub releases

The repository `rockenrooster/lightwell` is public (2026-11-27, 1.0.0). The workflow is in
`.github/workflows/release.yml` and `docs/RELEASE_PIPELINE.md` describes it. No release yet: the first push carried
`[skip ci]` so no debug-signed build became "latest"; the first release starts when the owner runs
`scripts\release-key.ps1`. The browser build is live at https://lightwell-game.netlify.app (one production deploy,
2026-11-27).

## The owner's own steps

1. **The repository and the first push** (P3): say yes and a session creates `rockenrooster/lightwell` and pushes.
2. **The release key** (`scripts\release-key.ps1`, once): back up `keys\lightwell-release.keystore` and its password off
   this PC; without them no later build can update an installed copy.
3. **1.0.0** (P7): `project(... VERSION)` in `CMakeLists.txt` and `versionName` in `android/app/build.gradle`.
4. **The browser on Netlify** (P7): the project `lightwell` and the one production deploy (15 of the shared account's
   300 monthly credits).
5. **For Google Play, if ever:** an App Bundle built without `LW_BUILD_NUMBER` (no updater), the listing, screenshots
   (`scripts\capture-android.ps1`), the content rating and data-safety forms ("no data collected").
