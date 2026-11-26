# P7 — Release and web

Size S. Needs P6 signed off.

**Goal.** Version 1.0.0: the release APK from the pipeline, installable and updatable from GitHub, and the browser
build on Netlify, once, on the owner's yes.

## Read first

`PLAN.md` 2 (repository, web hosting), 3 (Netlify). `docs/RELEASE_PIPELINE.md` (ours, from P3).
`..\Glowtide\docs\RELEASE_CHECKLIST.md` (the model for the checklist), `..\Raveform\docs\WEB.md` "On Netlify" (what a
deploy costs and how the account is shared).

## Ask the owner first

1. Version 1.0.0 and a release now?
2. **The one production deploy to Netlify** (15 credits of the account's 300 a month, shared with the other sites; if
   the account runs out, every site on it pauses until the month turns). Project name `lightwell`
   (`lightwell-game` if taken).

## Tasks

1. **`docs/RELEASE_CHECKLIST.md`** from GLOWTIDE's, for this game, and walk it: version 1.0.0 in CMake and Gradle; the
   credits match `docs/LICENSES.md`; no debug overlay, no app arguments, not debuggable in the release variant; the
   notice shows on a fresh install; strings; the icon; the APK's size by part.
2. **The release build**: push; the pipeline publishes `build-<n>`; `scripts\release-check-android.ps1 -Serial moto`
   on the downloaded APK; the update from the previous build through the in-app pill, once more, on the Moto.
3. **The README**: what the game is in five lines, a picture, the download link
   (`https://github.com/rockenrooster/lightwell/releases/latest/download/lightwell.apk`), the browser link (after
   task 6), how to build.
4. **The browser build, final**: `scripts\build-web.ps1`; `web_check.mjs flow`, `play`, `reload` on localhost; the
   site's size (the first visit's download) recorded.
5. **A draft deploy** (free): `npx -y netlify-cli@27.20.1 deploy --no-build --dir build\web\site --site lightwell`
   (create the project first with the owner's yes: `sites:create --name lightwell`). Run `web_check.mjs` against the
   draft's address: loads, plays, saves across a reload, sound starts on a tap.
6. **The production deploy**, only after the yes of this phase and only once: the same command with `--prod`. Check
   the live address the same way. Record the deploy in `PROGRESS.md` (date, build, credits left if the CLI shows it).
7. **Hand-over**: `PROGRESS.md` closed (every phase's status, the final numbers a device, what was cut and why, what
   the owner might want next); `CLAUDE.md` true to the last command; the memory of where things are, for the next
   session.

## Exit checks

- [ ] GitHub's latest release is 1.0.0, signed with the owner's key, and installs and updates on the Moto.
- [ ] The live browser address plays on the headless check; the owner has opened it on a phone.
- [ ] `git status` clean; nothing secret in the repository; `keys\` untouched and ignored.
- [ ] No file changed in `..\Glowtide` or `..\Raveform`.

## Owner checkpoint

The two links. Done.

## Not in this phase

Anything new. A fix found here goes through P6's matrix on the Moto before the release build.

## Notes

- A browser-only change after this needs another production deploy and another yes: collect such changes rather than
  spending 15 credits each.
- Pushes that change only the browser's own files or documentation must not build a release (`[skip ci]`).
