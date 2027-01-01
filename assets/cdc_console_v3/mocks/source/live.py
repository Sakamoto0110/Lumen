"""Open a fresh generated scene in the connected Blender session. Keep the original."""
import bpy
from pathlib import Path
from importlib import reload
import sys
path=Path(__file__).resolve()
for module in ('chair','bridge','palm'):
    if module in sys.modules and Path(sys.modules[module].__file__).parent==path.parent:
        reload(sys.modules[module])
old=bpy.context.window.scene
old.use_fake_user=True
work=bpy.data.scenes.new('Lumen  |  Kestrel 06' if live_args[0]=='P' else 'Kestrel 06  |  Design review')
bpy.context.window.scene=work
try:
    exec(compile(path.read_text('utf-8'),str(path),'exec'),globals())
except Exception:
    import traceback
    print(traceback.format_exc()[-1350:])
    bpy.context.window.scene=old
else:
    print('Active',scene.name,len(scene.objects),scene.camera.name)
