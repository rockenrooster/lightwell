# LIGHTWELL — the release pipeline (GitHub) and the updater

The same pipeline and updater as GLOWTIDE's and RAVEFORM's (`..\Glowtide\docs\RELEASE_PIPELINE.md`), renamed. Written
in P6 before the repository exists: **the repository, the first push and the release key all wait for the owner's yes**
(PLAN 2, P3). Until then nothing below has run on GitHub.

## Where

- The repository: `rockenrooster/lightwell` on GitHub, **public**, to be the remote `origin` of this checkout. Nothing
  secret or personal goes in a commit.
- The workflow: `.github/workflows/release.yml` ("Release APK").

## What runs, and when

- Every push to `main`, unless everything it changes is documentation (`docs/**`, any `*.md`) or the browser build's own
  files (`web/**`, `scripts/*-web.ps1`, `tools/serve_web.py`, `tools/web_check.mjs`). A push whose last commit's message
  holds `[skip ci]` runs nothing.
- By hand: `gh workflow run release.yml -R rockenrooster/lightwell`. From another branch the APK stays with the run for
  7 days and no release is made.
- One build at a time: a newer push cancels a build still running.

The job (`ubuntu-24.04`) does what `scripts\build-android.ps1 -Config release` does on Windows:

1. JDK 17; the NDK `29.0.14206865`, CMake `3.22.1`, platform 36.
2. `scripts/fetch-deps.sh`: SDL at the commit `scripts/fetch-deps.ps1` pins.
3. `gradlew :app:assembleRelease`: native Release, stripped, not debuggable, no app arguments, `LW_BUILD_NUMBER` set.
4. The release `build-<N>` (N = commits on `main`), "LIGHTWELL <versionName> build <N>", marked latest, with
   `lightwell.apk`, `lightwell.apk.sha256` and `lightwell-symbols.zip` (unstripped libraries for `ndk-stack`). The job
   checks 16 KB page alignment (`zipalign -c -P 16`) and prints the signing certificate.

## Downloading

- Newest build: `https://github.com/rockenrooster/lightwell/releases/latest/download/lightwell.apk` (no account needed).
- On this PC: `gh release download -R rockenrooster/lightwell -p lightwell.apk`, then
  `adb -s <serial> install -r lightwell.apk` (the shared-phone rules of `CLAUDE.md` apply).

## Signing

The workflow signs with the key in four repository secrets when they are set (`android/app/build.gradle` reads
`LW_KEYSTORE`, `LW_KEYSTORE_PASSWORD`, `LW_KEY_ALIAS`, `LW_KEY_PASSWORD`):

| Secret | Holds |
|---|---|
| `LW_KEYSTORE_BASE64` | the keystore file, in base64 |
| `LW_KEYSTORE_PASSWORD` | the keystore's password |
| `LW_KEY_ALIAS` | the key's alias |
| `LW_KEY_PASSWORD` | the key's password |

**The owner makes the key** with `scripts\release-key.ps1` (keytool asks for a new password; the script checks it,
sets the four secrets through gh's standard input, prints the certificate's SHA-256 and starts a build; `-SecretsOnly`
uploads an existing keystore again, `-NoBuild` starts none). The keystore goes to `keys\lightwell-release.keystore`,
ignored by git: never commit, copy or print it. Back it and its password up off this PC: a build signed with another
key cannot update an installed copy.

**Without the secrets** the APK is signed with a debug key made by the run, different every run: it installs only where
LIGHTWELL is not installed. This PC's builds stay debug-signed with this PC's key; to test beside a GitHub build, build
the dev APK with `$env:LW_APP_ID_SUFFIX = '.dev'` (package `dev.lightwell.game.dev`).

## The updater

RAVEFORM's in-app updater (`ApkUpdater.java`, `ApkProvider.java`), with Kitten Snacks' fix of 2026-11-30.

- The workflow sets `LW_BUILD_NUMBER` (the commit count); `build.gradle` passes it to CMake; `build_stamp.h` carries it.
  A local build has 0 and never asks.
- A numbered build asks GitHub once a launch, when the title first shows (`Game::drawTitle`,
  `platform::checkForUpdate`, `LightwellActivity.checkForUpdate`): it reads
  `https://api.github.com/repos/rockenrooster/lightwell/releases/latest` on its own thread and hands the tag's number to
  native code. Nothing else is sent; no answer means no pill. This is the only use of the INTERNET permission.
- While that number is higher, the title shows a gold `UPDATE: BUILD <n>` pill. Tapping it: Android's "Install unknown
  apps" the first time; then the APK downloads into the cache (`DOWNLOADING 42%`), is checked (size, the SHA-256 file,
  same package, higher `versionCode`, same signing key) and opens in Android's own installer (an `ACTION_VIEW` of an
  `ApkProvider` content link): "update this app?", then "App installed" with **Open**, which brings the game back.
  Android closes the game to replace it and lets no app reopen itself (a session's success broadcast,
  `MY_PACKAGE_REPLACED` and an activity link are all blocked as background starts), so that Open is the way back. A
  failed check is a Toast and nothing installed; a cancel in the installer frees the pill again.
- `REQUEST_INSTALL_PACKAGES` and the provider live in `android/app/src/github/AndroidManifest.xml`, merged only into a
  release built with a build number. A Play build must be built without `LW_BUILD_NUMBER`.
- `--picture screen_title_update` shows the pill as if GitHub had build 999.

## Version

`versionName` is `android/app/build.gradle`'s (kept equal to `CMakeLists.txt`'s project VERSION). `versionCode` is the
build number on GitHub builds, 1 on local builds.

## Cost

GitHub's standard runners are free for a public repository; release files count toward no quota.
