#Requires -Version 7.0
<#
.SYNOPSIS
Build and check the Windows player with the public Pixie authoring SDK.
.PARAMETER Archive
Optional path to the unmodified GitHub SDK ZIP for an offline first build.
#>
[CmdletBinding()]
param([string]$Archive)

$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'The public player requires Windows x64.' }

$root = Split-Path -Parent $PSScriptRoot
$inputs = Join-Path $root 'build/inputs'
$sdk = Join-Path $inputs 'e776cafb-9e637e1e'
$name = 'PixieEngine-SDK-0.8.0.0-e776cafb.zip'
$url = "https://github.com/Sakamoto0110/Lumen/releases/download/build-inputs-2027-01-01/$name"
$archiveHash = '28d35aea18528601b1586172fed766ea71c349a6bbec20637a988180242d5fd6'
$catalogHash = '9e637e1e6da3b1ad0a3b786abadf72c4a054d50c1e043b2c46bf0be3d6cdc622'

function Confirm-LumenDigest([string]$Path, [string]$Expected) {
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Expected) {
        throw "Unexpected SHA-256 for $Path. Keep local edits separate and retry with the original SDK."
    }
}

# Verify the catalog before trusting its paths, and the payload before running SDK CMake code.
function Confirm-LumenSdk([string]$Directory) {
    $catalog = Join-Path $Directory 'sdk.json'
    Confirm-LumenDigest $catalog $catalogHash
    foreach ($file in (Get-Content -LiteralPath $catalog -Raw | ConvertFrom-Json).files) {
        Confirm-LumenDigest (Join-Path $Directory $file.path) $file.sha256
    }
}

if ($Archive) {
    $Archive = (Resolve-Path -LiteralPath $Archive).Path
    Confirm-LumenDigest $Archive $archiveHash
}
$locator = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
if (Test-Path -LiteralPath $locator) {
    $cmake = & $locator -latest -products '*' -version '[18.0,19.0)' -find 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe' |
        Select-Object -First 1
}
if (-not $cmake) { $cmake = (Get-Command cmake.exe -ErrorAction Stop).Source }
$ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'

Push-Location -LiteralPath $root
try {
    & $cmake -P tests/RuntimeAssets.cmake
    if ($LASTEXITCODE) { throw 'Check Git LFS and run git lfs pull before building.' }
    if (-not (Test-Path -LiteralPath $sdk)) {
        [IO.Directory]::CreateDirectory($inputs) | Out-Null
        if (-not $Archive) {
            $Archive = Join-Path $inputs $name
            if (-not (Test-Path -LiteralPath $Archive)) {
                $download = "$Archive.$([guid]::NewGuid()).part"
                Invoke-WebRequest -Uri $url -OutFile $download
                Confirm-LumenDigest $download $archiveHash
                [IO.File]::Move($download, $Archive)
            } else {
                Confirm-LumenDigest $Archive $archiveHash
            }
        }
        $stage = "$sdk.$([guid]::NewGuid())"
        [IO.Compression.ZipFile]::ExtractToDirectory($Archive, $stage)
        Confirm-LumenSdk $stage
        [IO.Directory]::Move($stage, $sdk)
    } else {
        Confirm-LumenSdk $sdk
    }

    & $cmake -S cmake/public -B build/public-release -G 'Visual Studio 18 2026' -A 'x64,version=10.0.26100.0' `
        "-DPIXIE_SDK_ROOT:PATH=$sdk" '-DCMAKE_CONFIGURATION_TYPES=Release' `
        '-DCMAKE_VS_GLOBALS=UseMultiToolTask=true;EnforceProcessCountAcrossBuilds=true;MultiProcMaxCount=2'
    if ($LASTEXITCODE) { throw 'Public player configuration failed.' }
    $assets = (Get-Content -Raw tests/runtime-assets.json | ConvertFrom-Json).assets
    $release = Get-Content -Raw build/public-release/pixie-export/Release/Lumen.json | ConvertFrom-Json
    if ($release.dev_channel -or (Compare-Object $assets $release.assets -CaseSensitive)) {
        throw 'Expected the public player and the complete default cast from tests/runtime-assets.json.'
    }
    & $cmake --build build/public-release --config Release --parallel 1 --target Lumen `
        LumenBridgeWatchTests LumenBridgeServicesTests LumenEngineeringTests LumenPowerQualityTests
    if ($LASTEXITCODE) { throw 'Public player build failed.' }
    & $ctest --test-dir build/public-release -C Release --output-on-failure --no-tests=error `
        -R '^Lumen(BridgeWatch|BridgeServices|Engineering|PowerQuality)$'
    if ($LASTEXITCODE) { throw 'Public player checks failed.' }
    Write-Host "Player ready at $root/build/public-release/bin/Release/Lumen.exe"
} finally {
    Pop-Location
}
