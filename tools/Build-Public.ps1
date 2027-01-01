#Requires -Version 7.0
<#
.SYNOPSIS
Build and check the Windows player with the public Pixie authoring SDK.
.PARAMETER Archive
Optional path to the unmodified GitHub SDK ZIP for an offline first build.
.PARAMETER Export
Build and verify a standalone shipping folder instead of the in-tree player.
#>
[CmdletBinding()]
param([string]$Archive, [switch]$Export)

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

function Export-LumenPlayer {
    # Export requires a portable public project at the source root. Stage a
    # separate copy with that requirement, leaving the managed checkout intact.
    $area = Join-Path $root 'build/ship'
    $project = Join-Path $area 'project'
    $work = Join-Path $area 'work'
    $player = Join-Path $area 'player'
    if (Test-Path -LiteralPath $area) {
        throw "Keep the previous export intact. Move $area aside before exporting again."
    }
    $paths = git -c core.quotePath=false ls-files -- Lumen.pixie CMakeLists.txt LICENSE src cmake tests `
        third_party models fonts scenes assets/crew_district/bake.cpp assets/npcs
    if ($LASTEXITCODE -or -not $paths) { throw 'Run the export in a Git checkout of Lumen.' }
    foreach ($path in $paths) {
        $destination = Join-Path $project $path
        [IO.Directory]::CreateDirectory((Split-Path -Parent $destination)) | Out-Null
        Copy-Item -LiteralPath $path -Destination $destination
    }
    [IO.Directory]::CreateDirectory("$project/.pixie-code") | Out-Null
    Copy-Item -LiteralPath cmake/public/.pixie-code/sdk.json -Destination "$project/.pixie-code/sdk.json"

    $tool = Join-Path $sdk 'tools/export/Release/pixie-export.exe'
    # Select MSVC and its matching redistributable in an isolated process.
    # A VS update can install a compiler newer than its bundled CRT.
    $selector = Join-Path $area 'select-msvc.ps1'
    $uri = 'https://raw.githubusercontent.com/Sakamoto0110/PixieEngine/b268a32d7ccea13e418ea68460fcfddb004ca679/scripts/release/select-msvc.ps1'
    Invoke-WebRequest -Uri $uri -OutFile $selector
    Confirm-LumenDigest $selector '3b1d191fdd9a585b908ca0b4f84095e84b4624182b41b5044475985af3fe7a90'
    $vs = & $locator -latest -products '*' -version '[18.0,19.0)' -property installationPath
    if (-not $vs) { throw 'The shipping toolchain requires Visual Studio 2026 with C++ and Ninja.' }
    & "$PSHOME/pwsh.exe" -NoProfile -NonInteractive -Command {
        param($vs, $cmake, $selector, $area, $tool, $sdk, $work, $project, $player)
        $ErrorActionPreference = 'Stop'
        & "$vs/Common7/Tools/Launch-VsDevShell.ps1" -NoLogo -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
        & $selector -Destination "$area/msvc"
        $env:PIXIE_EXPORT_CMAKE = $cmake
        $env:CMAKE_GENERATOR = 'Ninja'
        $env:CMAKE_GENERATOR_PLATFORM = $null
        $env:CMAKE_BUILD_PARALLEL_LEVEL = '2'
        & $tool --sdk $sdk --work $work $project $player
        exit $LASTEXITCODE
    } -args $vs,$cmake,$selector,$area,$tool,$sdk,$work,$project,$player
    if ($LASTEXITCODE) { throw 'Shipping export failed.' }
    & $tool --sdk $sdk --verify "$work/export-manifest.json" $player
    if ($LASTEXITCODE) { throw 'Shipping verification failed.' }
    $assets = (Get-Content -Raw tests/runtime-assets.json | ConvertFrom-Json).assets
    $product = Get-Content -Raw "$work/build/pixie-export/Release/Lumen.json" | ConvertFrom-Json
    if ($product.development -or $product.dev_channel -or (Compare-Object $assets $product.assets -CaseSensitive)) {
        throw 'Expected a shipping player and the complete default cast from tests/runtime-assets.json.'
    }
    Write-Host "Standalone player ready at $player/Lumen.exe"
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
    if ($Export) {
        Export-LumenPlayer
        return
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
    if ($LASTEXITCODE) { throw 'Public player checks failed. Run a full git lfs pull for test inputs including assets/cdc_console_v2/.' }
    Write-Host "Player ready at $root/build/public-release/bin/Release/Lumen.exe"
} finally {
    Pop-Location
}
