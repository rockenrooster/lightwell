# Builds and runs every check that needs no device (TECH_SPEC 8.2). Exit 0 = all passed.
#   scripts\test.ps1 [-Config debug|dev] [-NoBuild] [-Quick]
# -Quick skips the long headless runs (the bot's soak).
param(
    [ValidateSet('debug', 'dev')][string]$Config = 'dev',
    [switch]$NoBuild,
    [switch]$Quick
)
. "$PSScriptRoot\env.ps1"
if (-not $NoBuild) { & "$PSScriptRoot\build-desktop.ps1" -Config $Config }
$bin = Join-Path $LW_ROOT "build\desktop-$Config"
$out = Join-Path $LW_ROOT 'captures\tests'
New-Item -ItemType Directory -Force $out | Out-Null
$failed = @()

function Step([string]$Name, [scriptblock]$Body) {
    Write-Host "[test] $Name"
    & $Body
    if ($LASTEXITCODE -ne 0) { $script:failed += $Name; Write-Host "[test] FAILED: $Name ($LASTEXITCODE)" }
}

Step 'design data is current (tools/design_data.py)' { python -I -B (Join-Path $LW_ROOT 'tools\design_data.py') --check }
Step 'song data is current (tools/songs.py)' { python -I -B (Join-Path $LW_ROOT 'tools\songs.py') --check }
Step 'unit tests' { & (Join-Path $bin 'lightwell_tests.exe') $out }
Step 'png opens in PIL' { python -I -B -c "import sys; from PIL import Image; im = Image.open(sys.argv[1]); im.load(); assert im.size == (3, 2) and im.getpixel((2, 1))[0] == 200, im.getpixel((2, 1))" (Join-Path $out 'test_png.png') }
$headless = Join-Path $bin 'lightwell_headless.exe'
if (Test-Path (Join-Path $LW_ROOT 'src\sim\world.cpp')) {
    Step 'determinism (two runs of one seed)' { & $headless --sim determinism }
    if (-not $Quick) {
        Step 'soak, 10 minutes of the play bot' { & $headless --sim soak --minutes 10 --policy play }
    }
}
if ($failed.Count) { Write-Host "[test] $($failed.Count) failed: $($failed -join ', ')"; exit 1 }
Write-Host "[test] all passed"
exit 0
