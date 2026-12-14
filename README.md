<h1 align="center">LIGHTWELL</h1>

<p align="center">
  <b>A falling-block puzzle in a shaft of light.</b><br>
  Glass shards that shatter on the beat, ten Tracks of music made in code. For Android and the browser.
</p>

<p align="center">
  <a href="https://rockenrooster.github.io/lightwell/"><img src="https://img.shields.io/badge/Play-in%20your%20browser-b46cf0?style=for-the-badge&logo=googlechrome&logoColor=white" alt="Play in your browser" height="40"></a>
  &nbsp;
  <a href="https://github.com/rockenrooster/lightwell/releases/latest/download/lightwell.apk"><img src="https://img.shields.io/badge/Download-Android%20APK-5fd0e8?style=for-the-badge&logo=android&logoColor=white" alt="Download the Android APK" height="40"></a>
</p>

<p align="center">
  <a href="https://github.com/rockenrooster/lightwell/releases/latest"><img src="https://img.shields.io/github/v/release/rockenrooster/lightwell?label=latest%20build&color=b46cf0" alt="Latest build"></a>
  <img src="https://img.shields.io/badge/Android-10%2B-3ddc84" alt="Android 10 or later">
</p>

<p align="center">
  <img src="docs/images/title.jpg" width="32%" alt="The title: LIGHTWELL above the well, with PLAY, Track 1 Oculus, and SETTINGS">
  <img src="docs/images/play.jpg" width="32%" alt="Playing Track 1: glowing glass pieces stacking at the bottom of the well, FLICK DOWN TO SLAM">
</p>

A falling-block puzzle for Android and the browser, played inside a shaft of light. In a dark vault stands the well, nine
cells wide and eighteen tall. Shards of thick glass with burning cores fall into it. Fill a row and it lights white-hot; on
the song's next beat it bursts, and what stood above does not slide down as one slab: every piece breaks where it was cut
and its fragments fall on their own, so one burst can set off the next. Bursts fill GAIN; at full GAIN fire the Drop, and
the bottom of the well is blown out on the downbeat while the song lets go for eight bars at double score. Ten Tracks of
forty rows, each with its own palette, glass, vault and song; then the encore.

Everything you hear and see is made in code: the glass, the vault, the light, every sound and all the music.

**Play in a browser:** https://rockenrooster.github.io/lightwell/ or https://lightwell-game.netlify.app (a phone or a
computer; WebGL 2).

**Download:** the latest build at
`https://github.com/rockenrooster/lightwell/releases/latest/download/lightwell.apk` (Android 10 or later, 64-bit ARM,
OpenGL ES 3.0). The game shows an UPDATE pill on its title when a newer build is out and installs it in the app.

**Controls.** Touch: drag sideways to move, tap the right half to turn clockwise and the left half counter-clockwise, flick
down to SLAM, flick up to KEEP, hold a finger low to drop softly, tap DROP when it glows gold. Keys: arrows, Up or X and Z
to turn, Space to SLAM, C to KEEP, Enter to fire the Drop, Esc to pause.

## Building

Windows, PowerShell 7, from the repository root (`CLAUDE.md` has every command):

```powershell
scripts\fetch-deps.ps1          # SDL 3, cloned from the local GLOWTIDE/RAVEFORM checkout
scripts\build-desktop.ps1 -Config dev
scripts\test.ps1
scripts\build-android.ps1 -Config dev
scripts\build-web.ps1
```

## Credits and licences

LIGHTWELL's engine shell is forked from GLOWTIDE, its look (palettes, the "RF Cut" stroke font, the light primitives, the
bloom and the composite) and its in-app updater from RAVEFORM; all three are the same owner's games. Third-party: SDL 3
(zlib licence), Roboto Black (Apache 2.0, from the Android SDK). See `docs/LICENSES.md`.
