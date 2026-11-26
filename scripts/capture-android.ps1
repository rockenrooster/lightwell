# A screenshot of the panel (adb screencap), only while LIGHTWELL is in front (PLAN 3.3).
#   scripts\capture-android.ps1 -Serial <name|serial> [-Out captures\device\x.png] [-Small]
param(
    [Parameter(Mandatory)][string]$Serial,
    [string]$Out = '',
    [switch]$Small
)
. "$PSScriptRoot\env.ps1"
$Serial = Resolve-LwSerial $Serial
Assert-LwDevice $Serial
$fg = Get-LwForegroundPackage $Serial
if ($fg -ne $LW_APP_ID) { throw "LIGHTWELL is not in front on $Serial ($fg): no capture" }
if (-not $Out) { $Out = Join-Path $LW_ROOT "captures\device\$(Get-LwDeviceId $Serial)_$(Get-Date -Format 'yyyyMMdd_HHmmss').png" }
New-Item -ItemType Directory -Force (Split-Path -Parent $Out) | Out-Null
cmd /c "`"$LW_ADB`" -s $Serial exec-out screencap -p > `"$Out`""
Write-Host "[capture] $Out"
if ($Small) { python -I -B (Join-Path $LW_ROOT 'tools\shrink_png.py') $Out }
