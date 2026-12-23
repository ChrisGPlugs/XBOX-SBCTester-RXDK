# Builds SBC Tester against an RXDK-Libs dist that has Steel Battalion support
# (XDEVICE_TYPE_STEEL_BATTALION; branch input-devices of github.com/ChrisGPlugs/RXDK-Libs
# until it reaches an RXDK release).
#
#   pwsh -File tools/build.ps1                       # Release, RXDK-Libs at ..\..\RXDK-Libs
#   pwsh -File tools/build.ps1 -Configuration Debug
#   pwsh -File tools/build.ps1 -LibsRoot D:\src\RXDK-Libs
#
# If the dist is missing or has no Steel Battalion support, this runs
# RXDK-Libs' build.ps1 first (a full library build: 20-30 minutes).
param(
    [ValidateSet('Release', 'Debug')][string]$Configuration = 'Release',
    [string]$LibsRoot = (Join-Path $PSScriptRoot '..\..\..\RXDK-Libs'),
    [string]$Cli = 'C:\ProgramData\RXDK\tools\Rxdk.Cli.exe'
)
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent

if (-not (Test-Path -LiteralPath $LibsRoot)) {
    throw "RXDK-Libs not found at $LibsRoot. Clone github.com/ChrisGPlugs/RXDK-Libs (branch input-devices) there, or pass -LibsRoot."
}
$LibsRoot = (Resolve-Path -LiteralPath $LibsRoot).Path
if (-not (Test-Path -LiteralPath $Cli)) {
    throw "RXDK engine not found at $Cli. Install the RXDK VS Code extension, or pass -Cli."
}

$dist = Join-Path $LibsRoot 'dist'
$header = Join-Path $dist 'include\xbox.h'
$hasSbc = (Test-Path -LiteralPath $header) -and (Select-String -LiteralPath $header -Pattern 'XDEVICE_TYPE_STEEL_BATTALION' -Quiet)
if (-not $hasSbc) {
    Write-Host "==> RXDK-Libs dist has no Steel Battalion support: building it (20-30 minutes)" -ForegroundColor Cyan
    if (-not $env:RXDK_CLI) { $env:RXDK_CLI = $Cli }
    & pwsh -NoProfile -File (Join-Path $LibsRoot 'build.ps1')
    if ($LASTEXITCODE -ne 0) { throw "RXDK-Libs build failed (exit $LASTEXITCODE)" }
    if (-not (Select-String -LiteralPath $header -Pattern 'XDEVICE_TYPE_STEEL_BATTALION' -Quiet)) {
        throw "RXDK-Libs at $LibsRoot has no Steel Battalion support. Check out branch input-devices."
    }
}

Write-Host "==> building SBC Tester ($Configuration) against $dist" -ForegroundColor Cyan
$env:RXDK_STAGED_SDK = $dist
& $Cli build --project-root $project --configuration $Configuration
if ($LASTEXITCODE -ne 0) { throw "build failed (exit $LASTEXITCODE)" }
Write-Host "OK  out\$Configuration\XISO\SBCTester.iso" -ForegroundColor Green
