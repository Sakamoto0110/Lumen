param(
    [string]$BlenderPath = 'C:\Program Files\Blender Foundation\Blender 5.3\blender.exe',
    [ValidateSet('Gen25', 'Gen27', 'Gen28')]
    [string]$Generation = 'Gen28',
    # Only 2.8 has both: the ship as the game starts, or with every weapon that is drawn.
    [ValidateSet('Start', 'Full')]
    [string]$Loadout = 'Start',
    [switch]$StageOnly
)

$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$version = @{ Gen25 = '2.5'; Gen27 = '2.7'; Gen28 = '2.8' }[$Generation]
$hasRig = $Generation -ne 'Gen25'
$stage = Join-Path $project ($hasRig ? "build/titan-export-$($Generation.ToLowerInvariant())" : 'build/titan-export')
$source = Join-Path $project ($hasRig ? "gdd/Autoria/Intermediates/models/atual/titan-gen$version.blend" : 'assets/titan/source/titan.blend')
$exporter = Join-Path $PSScriptRoot ($hasRig ? 'export_titan_gen27.py' : 'export_titan.py')
$layout = Join-Path $project 'assets/titan/source/fuso_layout.py'
$study = Join-Path $project 'assets/titan/studies/turret_spec.json'

if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Missing Titan $version source: $source" }
$scene = Join-Path $project 'scenes/main.scene'
$sceneHash = (Get-FileHash -LiteralPath $scene).Hash
$previousGeneration = $env:TITAN_GEN
$previousLoadout = $env:TITAN_LOADOUT
try {
    # The legacy exporter uses the pre-2.8 layout. Never inherit the caller's layout selection.
    $env:TITAN_GEN = $hasRig ? $version : '2.7'
    $env:TITAN_LOADOUT = $Generation -eq 'Gen28' ? $Loadout.ToLowerInvariant() : 'full'
    & $BlenderPath --background --factory-startup --disable-autoexec $source --python-exit-code 1 --python $exporter -- $stage $layout $study
    if ($LASTEXITCODE -ne 0) {
        throw "Titan export failed with exit code $LASTEXITCODE"
    }
} finally {
    $env:TITAN_GEN = $previousGeneration
    $env:TITAN_LOADOUT = $previousLoadout
}
if ($hasRig) {
    python (Join-Path $PSScriptRoot 'titan_muzzles.py') $stage
    if ($LASTEXITCODE -ne 0) { throw "Titan muzzle export failed with exit code $LASTEXITCODE" }
}

# Everything is ready in the stage folder before the first file of the game is replaced.
$files = [ordered]@{ 'titan-gen2-current.glb' = 'models' }
foreach ($weapon in 'starboard-turret', 'port-turret', 'front-starboard-gun', 'front-port-gun') {
    $files["$weapon-traverse.glb"] = 'models'
    $files["$weapon-elevation.glb"] = 'models'
}
if ($hasRig) {
    $files['big-guns.json'] = 'models/titan-big-guns.json'
    $files['cameras.json'] = 'models/titan-weapon-cameras.json'
    $files['muzzles.json'] = 'models/titan-muzzles.json'
    foreach ($weapon in 'top-gun', 'rear-gun') {
        foreach ($part in 'mount', 'cradle', 'start-plate') {
            $file = "$weapon-$part.glb"
            $files[$file] = "models/$file"
        }
    }
}
if ($Generation -eq 'Gen28' -and $Loadout -eq 'Start') {
    # What the game can install while it runs.
    foreach ($side in 'starboard', 'port') {
        $files["$side-turret-outer-guns.glb"] = 'models'
        foreach ($kind in 'empty', 'one', 'two', 'three') { $files["side-guns-$side-$kind.glb"] = 'models' }
    }
}
$files['main.scene'] = 'scenes'
$files['TitanAssetData.hpp'] = 'src'
$files['TitanWeaponBindings.hpp'] = 'src'
foreach ($file in $files.Keys) {
    $sourceFile = Join-Path $stage $file
    if (-not (Test-Path -LiteralPath $sourceFile -PathType Leaf)) { throw "Titan export omitted $sourceFile" }
}
if ($StageOnly) {
    "Staged $Generation Titan in $stage"
    return
}
if ((Get-FileHash -LiteralPath $scene).Hash -ne $sceneHash) {
    throw 'The scene changed during export. Re-run the export to include the latest edits.'
}
$updates = [ordered]@{}
foreach ($file in $files.Keys) {
    $target = $files[$file]
    if (-not $target.Contains('/')) { $target = "$target/$file" }
    $path = Join-Path $project $target
    $staged = Join-Path $stage $file
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        if ((Get-FileHash -LiteralPath $path).Hash -eq (Get-FileHash -LiteralPath $staged).Hash) { continue }
        # Detect files in use before changing any of the installed assets.
        [IO.File]::Open($path, 'Open', 'ReadWrite', 'None').Dispose()
    }
    $updates[$path] = $staged
}
foreach ($path in $updates.Keys) {
    Copy-Item -LiteralPath $updates[$path] -Destination $path
}
"Published Titan $version ($($updates.Count) changed files)"
