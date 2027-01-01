"""Surface artwork for the three scale studies. Run with system Python and Pillow."""
import math
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
OUT = HERE / "cache"
OUT.mkdir(exist_ok=True)
DIALS = {
    'TRAVERSE':(-180,180), 'ELEV':(-90,90), 'RATE':(0,100), 'TEMP':(0,800),
    'LIFE':(0,100), 'LOAD':(0,150), 'BUS °C':(0,200), 'FLOW':(0,100),
    'STORE':(0,100), 'GEAR':(0,100), 'MOTOR':(0,200), 'OIL':(0,200),
    'LOOP °C':(0,200), 'SPEED':(0,100), 'DRIVE':(0,200),
}
def face(label,v):
    import random
    rng = random.Random(20)
    low,high=DIALS[label]
    bg, ink, faint = {
        'A':('#101B20','#FFECCA','#98C8C6'),
        'B':('#F6E3B6','#221D19','#584636'),
        'C':('#0D1C20','#BDF5EE','#EFD5A8')
    }[v]
    size=640
    im=Image.new("RGB",(size,size),bg)
    d=ImageDraw.Draw(im)
    def polar(deg,rad):
        t=math.radians(deg)
        return (320+rad*math.sin(t),320-rad*math.cos(t))
    def arc(rad,start,end,col,thick):
        d.arc((320-rad,)*2+(320+rad,)*2,start-90,end-90,col,thick)
    def word(s,xy,height,col):
        font=ImageFont.truetype("C:/Windows/Fonts/arialbd.ttf",height)
        d.text(xy,s,col,anchor="mm",font=font)
    arc(285,-139,139,ink,5)
    arc(219,-135,135,faint,3)
    for i in range(61):
        a=-135+i*4.5
        big=i%10==0
        mid=i%5==0
        d.line((polar(a,278),polar(a,220 if big else (236 if mid else 254))),ink,11 if big else (7 if mid else 4))
        if big:
            word(str(round(low+(high-low)*i/60)),polar(a,177),39,ink)
    word(label,(320,412),44 if len(label)<7 else 34,ink)
    word('°' if label in ('TRAVERSE','ELEV') else ('°C' if label in ('TEMP','MOTOR','OIL') else ('%' if '°' not in label else '')), (320,508),47,faint)
    d.ellipse((269,269,371,371),outline=faint,width=3)
    arc(122,-122,122,faint,2)
    for x in (229,411):
        d.ellipse((x-9,516,x+9,534),fill=faint)
    return im.resize((384,384),Image.Resampling.LANCZOS)

def bake(which):
    for v in which:
        for i,label in enumerate(DIALS):
            face(label,v).save(OUT/f"{v}_meter{i}.png")
        try:
            from feeds import draw_screen
        except ImportError:
            draw_screen=None
        for kind,w,h in [('camera_main',1440,760),('camera_aux',800,480),('radar',900,900),('contact',750,400),
                         ('thermal',600,540),('limit_line',1220,96),('gear_setup',820,400)]+[('log_'+k,600,334) for k in ('hull','power','weapons','cooling')]:
            if draw_screen:
                pic=draw_screen(kind,w,h,v)
            else:
                pic=Image.new('RGB',(w,h),'#194052')
                ImageDraw.Draw(pic).text((w/2,h/2),kind,fill='#F5FBFA',font=ImageFont.truetype('C:/Windows/Fonts/consolab.ttf',int(min(h*.48,w*.14))),anchor='mm')
            pic.save(OUT/f"{v}_{kind}.png")
if __name__=='__main__':
    bake(sys.argv[1] if len(sys.argv)>1 else 'ABC')

