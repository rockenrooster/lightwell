# Builds (unless -NoBuild), installs and launches LIGHTWELL on one device, with the shared-device checks (PLAN 3.3).
#   scripts\deploy-android.ps1 -Serial <name|serial> [-Config dev] [-NoBuild] [-NoLaunch] [-AppArgs '...']
param(
    [Parameter(Mandatory)][string]$Serial,
    [ValidateSet('dev', 'debug', 'release')][string]$Config = 'dev',
    [switch]$NoBuild,
    [switch]$NoLaunch,
    [string]$AppArgs = ''
)
. "$PSScriptRoot\env.ps1"

if (-not $NoBuild) { & "$PSScriptRoot\build-android.ps1" -Config $Config -Offline }
$Serial = Resolve-LwSerial $Serial
Assert-LwDevice $Serial
$apk = if ($env:LW_APK) { $env:LW_APK } else { Join-Path $LW_ROOT "android\app\build\outputs\apk\$Config\app-$Config.apk" }  # LW_APK: a frozen APK
& $LW_ADB -s $Serial install -r -t $apk
if ($LASTEXITCODE -ne 0) { throw "install failed on $Serial" }
if (-not $NoLaunch) {
    if (-not (Wait-LwDeviceIdle $Serial -QuietSeconds 2 -TimeoutSeconds 120)) { throw "$Serial stayed busy" }
    $appPid = Start-LwApp $Serial $AppArgs
    Write-Host "[deploy] $LW_APP_ID running on $Serial (pid $appPid)"
}
