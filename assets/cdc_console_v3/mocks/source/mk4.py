"""Render the full-size individual views of the revised Kestrel console."""
import argparse
import sys
import subprocess
from PIL import Image,ImageDraw
from plates import label
from render import DEFAULT, HERE

DEST=HERE.parent/'kestrel_04'
CACHE=HERE/'cache'
VIEWS={
    'seated': ('01_front','FRONT    /    COMBAT','1.20 M EYE     60° VERTICAL'),
    'port': ('02_left','LEFT    /    TRANSMISSION AND DRIVE','1.20 M EYE     50° VERTICAL'),
    'starboard': ('03_right','RIGHT    /    POWER AND COOLING','1.20 M EYE     50° VERTICAL'),
    'bridge': ('04_bridge','RING    /    TWO STATIONS','1.80 M CREW     V2.3 AT REAR'),
    'detail': ('05_switches','DETAIL    /    GUARDED SWITCHES','CENTRE SECTION'),
    'grip': ('06_right_grip','RIGHT GRIP    /    REAR VIEW','SECONDARY INOPERATIVE'),
    'right': ('07_right_thumb','RIGHT GRIP    /    THUMB CONTROLS','CONTACT   LOCK   CADENCE'),
    'left': ('08_left_thumb','LEFT GRIP    /    THUMB CONTROLS','CAMERA   ACK   INJECT   PAGE'),
    'contact': ('09_radar_contact','LEFT    /    SCOPE AND CONTACT','1.20 M EYE     39° VERTICAL'),
    'quad': ('10_four_up','FRONT    /    FOUR PANES','1.20 M EYE     60° VERTICAL'),
    'screen': ('11_display','MAIN DISPLAY    /    FOUR PANES','DETAIL    /    SEATED')
}
def print_view(k,width=None,*,variant='T',revision='04',dest=DEST,views=VIEWS):
    filename,title,subtitle=views[k]
    im=Image.open(CACHE/f'{variant}_{k}.png').convert('RGB')
    if width is not None:
        im=im.resize((width,round(width*9/16)),Image.Resampling.LANCZOS)
    w,h=im.size
    border=round(w*.046)
    page=Image.new('RGB',(w,h+border),'#0D1C23')
    page.paste(im)
    ImageDraw.Draw(page).rectangle((0,h,.009*w,h+border),'#FFB834')
    y=h+.495*border
    label(page,(.026*w,y),f'KESTREL    /    {revision}',.017*w,'#FFBB50',True)
    label(page,(.222*w,y),title,.0132*w,'#EEF5F7')
    label(page,(.608*w,y),subtitle,.012*w,'#AFCCD1')
    label(page,(.974*w,y),'SCALE RENDER',.013*w,'#EEF5F7',anc='rm')
    if width:
        page.save(CACHE/f'check_{k}.png')
    else:
        dest.mkdir(exist_ok=True)
        page.save(dest/(filename+'.png'),compress_level=4)

def update_scales():
    import scales
    scales.mk4_faces()

def render_views(variant, revision, dest, default_views=VIEWS, *, catalog=VIEWS):
    parser=argparse.ArgumentParser()
    parser.add_argument('--blender',default=DEFAULT)
    parser.add_argument('--captions-only',action='store_true')
    parser.add_argument('--preview',type=int)
    parser.add_argument('views',nargs='*')
    args=parser.parse_args()
    views=args.views or list(default_views)
    for key in views:
        if key not in catalog:
            parser.error(f"Unknown view {key!r}. Choose one of {', '.join(catalog)}.")
    if not args.captions_only and not args.preview:
        subprocess.run([sys.executable,'-B',HERE/'art.py','A'],check=True)
        subprocess.run([sys.executable,'-B',HERE/'scales.py'],check=True)
        subprocess.run([sys.executable,'-B',HERE/'four_up.py'],check=True)
        update_scales()
        from feeds import draw_screen
        draw_screen('thermal',700,540,'A').save(CACHE/'R_thermal.png')
        subprocess.run([args.blender,'-b','--factory-startup','--python-exit-code','1','-t','10',
                        '-P',HERE/'study.py','--',variant,'2560',','.join(views),'16'],check=True)
    for k in views:
        print_view(k,args.preview,variant=variant,revision=revision,dest=dest,views=catalog)


if __name__=='__main__':
    render_views('T','04',DEST)
