# Publishes build\web\site (scripts\build-web.ps1) to GitHub Pages: https://rockenrooster.github.io/lightwell/
# The gh-pages branch holds only the built site, replaced whole each time (one commit, force-pushed). Free, no credits.
#   scripts\pages-web.ps1
. "$PSScriptRoot\env.ps1"
$git = 'C:\Program Files\Git\cmd\git.exe'
# This PC's global gitconfig names a CA file that no longer exists; the one Git for Windows ships, for this push only.
$ca = 'http.sslcainfo=C:/Program Files/Git/ucrt64/etc/ssl/certs/ca-bundle.crt'
$site = Join-Path $LW_ROOT 'build\web\site'
if (-not (Test-Path (Join-Path $site 'index.wasm'))) { throw "no browser build in $site (scripts\build-web.ps1)" }
$commit = & $git -C $LW_ROOT rev-parse --short HEAD
$tmp = Join-Path ([IO.Path]::GetTempPath()) "lightwell-pages-$PID"
New-Item -ItemType Directory $tmp | Out-Null
try {
    Copy-Item (Join-Path $site '*') $tmp
    New-Item -ItemType File (Join-Path $tmp '.nojekyll') | Out-Null  # serve the files as they are
    & $git -C $tmp init -q -b gh-pages
    & $git -C $tmp add -A
    & $git -C $tmp commit -q -m "LIGHTWELL in the browser (published at $commit)"
    & $git -C $tmp -c $ca push -q -f https://github.com/rockenrooster/lightwell.git gh-pages
    if ($LASTEXITCODE -ne 0) { throw 'push failed' }
    Write-Host "[pages] pushed (at $commit); live in a minute at https://rockenrooster.github.io/lightwell/"
} finally {
    Remove-Item -Recurse -Force $tmp
}
