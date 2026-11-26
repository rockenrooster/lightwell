# P3 — Game loop and updater

Size M. Needs P2 passed (the owner has played the core).

**Goal.** A whole game around the core: the notice, the title, the HUD, pause, results, settings, save, hints, haptics,
lifecycle. And, on the owner's yes, the public repository, the release pipeline and RAVEFORM's updater working end to
end: a phone with build N shows the gold pill when build N+1 exists and installs it from inside the game.

## Read first

`GAME_DESIGN.md` 8.5, 10, 6. `TECH_SPEC.md` 9, 8.2. `..\Raveform\docs\RELEASE_PIPELINE.md` (all: the pipeline, signing,
the updater, version codes), `..\Glowtide\docs\RELEASE_PIPELINE.md` (the same pipeline as GLOWTIDE's scripts run it),
`..\Raveform\design\screens.md` "Title" (the pill).

## Ask the owner first

1. Create the **public** GitHub repository `rockenrooster/lightwell` and push? (The source and its history become
   public. Tasks 1 to 7 need no answer.)
2. After the yes: please run `scripts\release-key.ps1` (it asks you for a new password; I never see it). It must run
   **before** the first release build, or that build can never be updated.

## Tasks

1. **Screens** on GLOWTIDE's `Game` skeleton, drawn over the vault: NOTICE, TITLE (PLAY, the Track strip, SETTINGS,
   best score, version and build), PAUSE (RESUME with a one-bar count-in, RESTART, SETTINGS, QUIT RUN), RESULTS,
   SETTINGS (SOUND, CONTROLS, LOOK, CREDITS from `docs/LICENSES.md`). Pressed states and 48 dp minimums.
2. **The HUD** proper (GAME_DESIGN 8.5): KEEP, score with count-up, level and rows, Track name, the phrase bar, coming
   shards, pause, callouts; the wide layout for the browser on a computer (`hud_wide`).
3. **Save** (TECH_SPEC 9): settings, furthest Track, bests, records, hints shown. The browser's storage.
4. **Hints** for a new player's first shards (GAME_DESIGN 10).
5. **Haptics** per GAME_DESIGN 9, through GLOWTIDE's three strengths; the setting.
6. **Lifecycle**: background pauses the run and the song; back and Esc as GAME_DESIGN 10; the run survives 20 cycles.
7. **The flow test** walks every screen and control, in both control schemes; the layout lint on every screen at the
   eight frames; pictures `screen_*`.
8. **The repository** (after the yes): `gh repo create rockenrooster/lightwell --public`, the remote, the first push
   with the full command of PLAN 3. Check before pushing: nothing secret or personal in any commit (file names and
   content over the whole history; `keys/`, `*.keystore`, `*.jks`, `*.p12` ignored).
9. **The pipeline**: `.github/workflows/release.yml` (copied in P0) builds the release variant on each push to `main`
   and publishes release `build-<commit count>` with `lightwell.apk`, its `.sha256` and the symbols; documentation-only
   and browser-only pushes do not build; `[skip ci]` skips. `docs/RELEASE_PIPELINE.md` written for this project.
10. **The updater, end to end** (TECH_SPEC 9): `LW_BUILD_NUMBER` into the build stamp and the `versionCode`; the
    check on the first TITLE; the pill; download, verify, install; `ApkUpdater.cleanup` at start. Picture
    `screen_title_update`.
11. **Prove it on a phone**: install GitHub's build N from its release page on the Moto (lock, foreground check); push
    one more commit; wait for build N+1; open the game: the pill shows; tap; Android's dialog (the owner or you accept
    on the device); the title's build line says N+1. The dev APK (`.dev` suffix) stays installed beside it.
12. **Benchmarks** as every phase: Moto, tablet, browser.

## Exit checks

- [ ] The flow test and the layout lint pass on the PC, on the Moto (`scripts\flow-android.ps1`) and in the browser.
- [ ] Save survives a force-stop, the back key and a cold start (GLOWTIDE's three scripts); in the browser, a reload.
- [ ] A release exists on GitHub, signed with the owner's key (the release notes print its certificate's SHA-256), and
      task 11's update from N to N+1 worked on the Moto. If the owner said no to the repository: tasks 8 to 11 are
      recorded as waiting, and everything else is done.
- [ ] The release APK starts, ignores app arguments and is not debuggable (`scripts\release-check-android.ps1`).
- [ ] The contract still holds on the Moto.

## Owner checkpoint (soft)

The title, a run, a pause, a top-out, the results: is anything in the way of playing? Is the HUD readable at arm's
length? The update pill: seen it work?

## Not in this phase

Music (P4), Tracks 2 to 10 (P5), the attract run behind the title (P5), the icon (P6), Netlify (P7).

## Notes

- The updater's Java is RAVEFORM's and was proven there; change names, not logic. The checks it makes (size, SHA-256,
  package, a higher version code, the same signing key) are a trust boundary: none of them is removed.
- From the first push on, every push to `main` that changes the game makes a public release. Commit often, push when a
  build is worth someone's download.
- Keystore, passwords and secrets are the owner's. Never read, copy or print `keys\`.
