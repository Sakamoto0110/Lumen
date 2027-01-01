"""Rebuild the Kestrel art from the Lumen checkout in two steps.

System Python (Pillow installed): python -B assets/cdc_console_v3/source/rebuild.py
Blender 5.3 via MCP: runpy.run_path(str(path_to_this_script),run_name="__main__")
The MCP step creates a new scene and preserves the user's opened scenes.
Use python -B assets/cdc_console_v3/source/rebuild.py --verify after export.
For edits made directly in the saved .blend, run export_asset.py in that file.
"""
from pathlib import Path
import subprocess
import sys
import runpy

SOURCE=Path(__file__).resolve().parent
ASSET=SOURCE.parent
MOCK=ASSET/'mocks'/'source'
ROOT=ASSET.parents[1]


def prepare():
    sys.path.insert(0,str(MOCK))
    import scales
    (MOCK/'cache').mkdir(exist_ok=True)
    scales.mk4_faces()
    subprocess.run([sys.executable,'-B',str(ASSET/'presentation.py')],check=True)
    subprocess.run([sys.executable,'-B',str(SOURCE/'collision.py')],check=True)


def build():
    import bpy
    ns={'__file__':str(MOCK/'study.py'),'__name__':'__main__','live':True,
        'live_args':['P','2560','stage','16']}
    bpy.app.driver_namespace['lumen_kestrel']=ns
    for module in [MOCK/'live.py', SOURCE/'states.py', SOURCE/'save_source.py']:
        exec(compile(module.read_text('utf-8'),str(module),'exec'),ns)
    if ns['scene']!=bpy.context.scene:
        raise RuntimeError("Blender could not build the new scene")
    ns['save_source']()
    runpy.run_path(str(SOURCE/'export_asset.py'))['export'](ns['root'],ASSET/'kestrel.glb')
    ns['render_states'](samples=16)
    ns['choose_state']('combat')


def verify():
    subprocess.run([sys.executable,'-B',str(ROOT/'tools/check_console_model.py'),str(ASSET/'kestrel.glb')],check=True)
    subprocess.run([sys.executable,'-B','audit.py','kestrel.glb','kestrel-collision.glb',
                    '-o','inventory.json'],cwd=ASSET,check=True)


if __name__=='__main__':
    if 'bpy' in sys.modules:build()
    elif '--verify' in sys.argv:verify()
    else:prepare()
