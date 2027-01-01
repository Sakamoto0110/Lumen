param(
    [string]$BlenderPath = 'C:\Program Files\Blender Foundation\Blender 5.3\blender.exe',
    [switch]$NoPreviews,     # skip the room's preview images, which the game does not use
    [ValidateSet('V1', 'V2')]
    [string]$ConsoleVersion = 'V1', # V1: the bench of assets/cdc_console; V2: the greybox of assets/cdc_console_v2 (2026-12-25)
    [switch]$StageOnly       # build everything into the stage folder and publish nothing to models/ or src/
)

# Builds the CDC bench, the room and the room's collision mesh for the game. Their sources are not changed.
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$v2 = $ConsoleVersion -eq 'V2'
$stage = Join-Path $project ($v2 ? 'build/cdc-export-v2' : 'build/cdc-export')
$console = Join-Path $project 'assets/cdc_console'
$bench = $v2 ? 'cdc-console-v2.glb' : 'cdc-console-bench.glb'
New-Item -ItemType Directory -Force $stage | Out-Null
$env:CDC_CONSOLE = $ConsoleVersion.ToLower()      # read by build_room.py and cdc_bindings.py
try {
    if ($v2) {
        $source = Join-Path $project 'assets/cdc_console_v2/source'
        & $BlenderPath --background --factory-startup --python-exit-code 1 --python (Join-Path $source 'build_console.py') -- (Join-Path $stage $bench)
    } else {
        & $BlenderPath --background --disable-autoexec (Join-Path $console 'source/CDC_Console_Bench.blend') --python-exit-code 1 --python (Join-Path $console 'source/tools/build_runtime_bench.py') -- (Join-Path $stage $bench) $stage
    }
    if ($LASTEXITCODE -ne 0) { throw "CDC bench export failed with exit code $LASTEXITCODE" }
    $previews = $NoPreviews ? @() : @($stage, (Join-Path $stage $bench))
    & $BlenderPath --background --factory-startup --python-exit-code 1 --python (Join-Path $project 'assets/cdc_room/source/build_room.py') -- (Join-Path $stage 'cdc-room.glb') @previews
    if ($LASTEXITCODE -ne 0) { throw "CDC room export failed with exit code $LASTEXITCODE" }

    # Blender needs unique names, but the game expects the outlines to be called Outline.
    python (Join-Path $console 'source/tools/glb_names.py') (Join-Path $stage $bench)
    if ($LASTEXITCODE -ne 0) { throw 'Renaming the outlines failed' }
    if ($v2) {
        python (Join-Path $project 'assets/cdc_console_v2/source/glb_inventory.py') (Join-Path $stage $bench) (Join-Path $stage 'cdc-console-v2-inventory.json')
        python (Join-Path $console 'source/tools/glb_names.py') (Join-Path $stage 'cdc-console-v2-chair.glb')
        python (Join-Path $project 'assets/cdc_console_v2/source/glb_inventory.py') (Join-Path $stage 'cdc-console-v2-chair.glb') (Join-Path $stage 'cdc-console-v2-chair-inventory.json')
        if ($LASTEXITCODE -ne 0) { throw 'Reading the V2 console back failed' }
    }
    python (Join-Path $PSScriptRoot 'cdc_bindings.py') (Join-Path $stage 'cdc-room.glb') (Join-Path $stage $bench) (Join-Path $stage 'TitanCdcBindings.hpp')
    if ($LASTEXITCODE -ne 0) { throw 'Writing the CDC bindings failed' }
    if ($v2) {
        python (Join-Path $PSScriptRoot 'cdc_rail.py') (Join-Path $stage 'cdc-console-v2-inventory.json') (Join-Path $stage 'cdc-console-v2-chair-inventory.json') (Join-Path $stage 'cdc-room.glb') (Join-Path $stage 'cdc-console-v2-rail.json')
        if ($LASTEXITCODE -ne 0) { throw 'Writing the rail contract failed' }
    }
} finally {
    Remove-Item Env:CDC_CONSOLE -ErrorAction SilentlyContinue
}

$publish = @('cdc-room.glb', 'cdc-room-collision.glb') | ForEach-Object { @{ From = (Join-Path $stage $_); To = (Join-Path $project "models/$_") } }
$finish = $stage
if ($v2) {
    # Generate the finish after reading the original rig and rail contract.
    $finish = Join-Path $stage 'furniture'
    python -B (Join-Path $project 'assets/crew_district/bridge_console.py') --source $stage --output $finish
    if ($LASTEXITCODE -ne 0) { throw 'Finishing the straight bridge station failed' }
    $publish += @{ From = (Join-Path $finish 'cdc-console-v2-chair.glb'); To = (Join-Path $project 'models/cdc-console-v2-chair.glb') }
}
$publish += @{ From = (Join-Path $finish $bench); To = (Join-Path $project "models/$bench") }
$publish += @('round', 'square', 'rect') | ForEach-Object { @{ From = (Join-Path $console "button_$_.glb"); To = (Join-Path $project "models/cdc-button-$_.glb") } }
$publish += @{ From = (Join-Path $stage 'TitanCdcBindings.hpp'); To = (Join-Path $project 'src/TitanCdcBindings.hpp') }
if ($StageOnly) {
    "Staged in $stage. Without -StageOnly this would publish:"
    $publish | ForEach-Object { '  {0} -> {1}' -f $_.From, $_.To }
    return
}
$publish | ForEach-Object { Copy-Item -LiteralPath $_.From -Destination $_.To }
