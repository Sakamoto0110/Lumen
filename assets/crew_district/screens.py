"""Original screen art for cabin desks, the galley and engineering panels."""
from functools import lru_cache
from math import sin, cos, pi, tau
from random import Random

from PIL import Image, ImageDraw, ImageFont
from geometry import FONT

@lru_cache(maxsize=48)
def font(size):
    return ImageFont.truetype(str(FONT),size)

def label(d,xy,words,size,color,anchor="lm",bold=False):
    d.text(xy,words,fill=color,font=font(size),anchor=anchor,
           stroke_width=max(1,size//30) if bold else 0,stroke_fill=color)

def sphere(d,x,y,r,c,edge=None,width=4):
    d.ellipse((x-r,y-r,x+r,y+r),c,edge,width)

def stroke(d,pts,c,w=4):
    d.line(pts,fill=c,width=w,joint="curve")

def grid(d,box,gap,c):
    x0,y0,x1,y1=box
    for x in range(x0,x1+1,gap):
        stroke(d,[(x,y0),(x,y1)],c,1)
    for y in range(y0,y1+1,gap):
        stroke(d,[(x0,y),(x1,y)],c,1)

menu={
    "TEA":("Botanical","Mint and lemongrass","Rosehip infusion","#325e54","#b0e1bb"),
    "BAKERY":("Fresh bread","Citrus brioche","Rosemary focaccia","#8a4c37","#ffd9a0"),
    "SALADS":("Harvest","Spinach and pear","Chickpea and kale","#3b635c","#cfeba0"),
    "SOUP":("Broth","Roasted tomato","Miso and ginger","#993c36","#ffb879"),
    "FRUIT":("Orchard","Sweet peach","Blood orange","#a35241","#ffcb70"),
    "COFFEE":("Coffee","Cold brew","Espresso","#583440","#ffe5be"),
}

def galley(title):
    h,s,t,bg,bright=menu[title]
    picture=Image.new("RGB",(648,428),bg)
    d=ImageDraw.Draw(picture)
    ink="#fff0d6"
    label(d,(34,39),"00   /   MESS HALL",20,bright,bold=True)
    label(d,(612,39),title,24,bright,"rm",True)
    stroke(d,[(34,72),(611,72)],bright,2)
    x,y=136,239
    sphere(d,x,y,103,None,bright,3)
    if title in ("TEA","COFFEE","SOUP","SALADS"):
        if title=="SALADS":
            for i,(u,v,r) in enumerate([(-33,-32,25),(29,-36,29),(0,-17,37)]):
                sphere(d,x+u,y+v,r,ink if i==1 else bright)
        else:
            for u in (-24,1,26):
                stroke(d,[(x+u+5*sin(i*.44),y-67+2*i) for i in range(21)],bright,5)
        if title in ("TEA","COFFEE"):
            sphere(d,x+44,y+9,23,None,ink,9)
        r=61 if title in ("SOUP","SALADS") else 48
        d.pieslice((x-r,y-64,x+r,y+44),0,180,ink)
        stroke(d,[(x-r,y-10),(x+r,y-10)],bg,6)
        stroke(d,[(x-53,y+55),(x+53,y+55)],bright,6)
    elif title=="BAKERY":
        d.rounded_rectangle((x-69,y-34,x+69,y+39),35,ink)
        for u in range(-24,34,27):
            stroke(d,[(x+u-8,y-35),(x+u+6,y-5)],bg,8)
    else:
        sphere(d,x,y+11,53,ink)
        d.ellipse((x,y-69,x+43,y-45),bright)
        stroke(d,[(x,y-44),(x-8,y-65)],bright,6)
    label(d,(269,164),h,54,ink,bold=True)
    label(d,(271,247),s,29,bright)
    label(d,(271,295),t,29,bright)
    stroke(d,[(34,387),(611,387)],bright,2)
    return picture

def journal(night):
    image=Image.new("RGB",(864,444),"#142639")
    d=ImageDraw.Draw(image)
    rng=Random(989 if night else 232)
    bright="#f5b078" if not night else "#85e5e2"
    dusk=(255,157,109) if not night else (109,209,217)
    for y in range(444):
        t=min(1,y/331)
        stroke(d,[(411,y),(864,y)],tuple(int(lo*(1-t)+hi*t) for lo,hi in zip((25,40,92),dusk)),1)
    for _ in range(146):
        sphere(d,rng.randrange(419,862),rng.randrange(0,204),rng.uniform(.3,1.6),"#ffffff")
    x=665 if night else 721
    sphere(d,x,174,52,"#fff1cf")
    for j,c in enumerate(("#7c6f83","#374267","#17263b")):
        pts=[(411,449)]
        for i in range(0,458,4):
            pts.append((411+i,257+52*j-59*sin(i*.012+j*1.41)+17*cos(i*.036+j)+rng.uniform(-6,7)))
        d.polygon(pts+[(866,449)],c)
    label(d,(35,42),"PRIVATE   /   JOURNAL",21,bright,bold=True)
    label(d,(34,117),"Home orbit" if night else "Last light",52,"#f7efe7",bold=True)
    label(d,(36,166),"Notes from the late shift" if night else "Along the far shore",23,"#9eb1c7")
    for index,width in enumerate([302,314,218,300,279,99]):
        stroke(d,[(37,229+index*18),(37+width,229+index*18)],"#7490aa",5)
    sphere(d,52,393,14,bright)
    stroke(d,[(79,393),(345,393)],"#41647c",7)
    stroke(d,[(79,393),(193,393)],bright,7)
    return image

def briefing():
    """Bench display showing an annotated drawing of the inspection drone below it."""
    pic=Image.new("RGB",(1584,622),"#0a2132")
    d=ImageDraw.Draw(pic)
    main,dim,amber,paper="#7ce1f7","#38738a","#ffbf71","#eefbff"
    grid(d,(30,111,970,581),31,"#15394c")
    label(d,(39,53),"BAY 05   /   INSPECTION DRONE",37,paper,bold=True)
    label(d,(1541,50),"EXPLODED VIEW       04 — 06",25,main,"rm")
    stroke(d,[(34,93),(1544,93)],dim,3)
    x,y=502,354
    for sx in (-1,1):
        for sy in (-1,1):
            u,v=x+240*sx,y+112*sy
            stroke(d,[(x+92*sx,y+21*sy),(u,v)],main,21)
            stroke(d,[(x+92*sx,y+21*sy),(u,v)],"#0a2132",12)
            for r,c,width in [(95,main,6),(85,dim,2),(24,amber,5),(14,main,3)]:
                sphere(d,u,v,r,"#0a2132",c,width)
            for i in range(3):
                a=i*tau/3+.2*sx
                stroke(d,[(u+26*cos(a),v+26*sin(a)),(u+70*cos(a),v+70*sin(a))],main,8)
    for r,c in [(105,main),(93,dim),(52,amber)]:
        d.rounded_rectangle((x-r,y-r*.66,x+r,y+r*.66),r*.32,"#0a2132",c,5)
    for i,(u,v,s) in enumerate([(x,y-9,"01"),(x+286,y+64,"02"),(x-237,y-108,"03")]):
        sphere(d,u,v,22,amber)
        label(d,(u,v),s,21,"#102539","mm",True)
    for i,(name,part) in enumerate([("CHASSIS","A-03    •    Carbon shell"),("DUCT RING","R-17    •    Airfoil"),("HUB","H-08    •    Rotor")]):
        y=173+i*153
        label(d,(1030,y),f"0{i+1}",30,amber,bold=True)
        label(d,(1114,y),name,36,paper,bold=True)
        label(d,(1114,y+55),part,26,main)
        stroke(d,[(1032,y+101),(1541,y+101)],dim,2)
    return pic

def dial(d,x,y,r,color,value,unit,fraction):
    for i in range(41):
        a=pi*(.752+1.496*i/40)
        a0=r*(.79 if i%5==0 else .875)
        stroke(d,[(x+cos(a)*a0,y+sin(a)*a0),(x+cos(a)*r,y+sin(a)*r)],
               color if i<=fraction*40 else "#295065",max(2,int(r*.049)))
    label(d,(x,y),value,round(.458*r),"#e5f8ff","mm",True)
    label(d,(x,y+.42*r),unit,round(.19*r),color,"mm")

def scope(d,x,y,w,h,color,seed):
    grid(d,(x,y,x+w,y+h),28,"#163d50")
    for i in range(3):
        pts=[]
        for u in range(w):
            a=u*.042+.65*i+seed
            t=(.155+.329*i)+.093*sin(a*.896)+.041*cos(a*1.676)+.014*sin(a*7)
            pts.append((int(x+u),int(y+h*t)))
        stroke(d,pts,[color,"#e38b63","#648fbc"][i],4)

def cabin_diagram(d,color):
    grid(d,(31,122,719,295),31,"#123749")
    for i,(x,y,w,h,k) in enumerate([(42,161,159,96,"05"),(208,185,162,53,"A"),(377,161,139,96,"00"),
                                    (523,133,120,66,"Q1"),(523,213,120,65,"Q2")]):
        c="#91bcff" if i in (0,1) else color
        d.rounded_rectangle((x,y,x+w,y+h),7,"#193449",c,4)
        label(d,(x+w/2,y+h/2),k,24,c,"mm",True)
    for i in range(5):
        stroke(d,[(671,144+i*28),(706,144+i*28)],color if i%2 else "#567c95",11)

def panel(title,theme):
    title=" ".join(title.split())
    if title in menu:
        return galley(title)
    if title.startswith("PERSONAL"):
        return journal(theme=="warm")
    if title.startswith("ENGINEERS"):
        return briefing()
    c={"ice":"#95deff","cyan":"#79daf1","warm":"#ffbc7a",
       "green":"#82f8c9","signal":"#ffae58"}[theme]
    if title in ("FLOW","POWER"):
        img=Image.new("RGB",(414,416),"#081c2c")
        d=ImageDraw.Draw(img)
        label(d,(207,49),title,39,c,"mm",True)
        stroke(d,[(32,92),(382,92)],"#284758",3)
        dial(d,207,261,136,c,"62" if title=="FLOW" else "81","L / s" if title=="FLOW" else "%",.62 if title=="FLOW" else .81)
        return img
    img=Image.new("RGB",(756,380),"#081c2c")
    d=ImageDraw.Draw(img)
    cabin=title.startswith(("L3","AIR"))
    idx=0 if cabin else int(next(ch for ch in reversed(title) if ch.isdigit()))
    if title.startswith("A") and title[1:2].isdigit():
        title=f"A{idx}   /   "+("COOLANT","CYCLING","RECOVERY","BATTERY","INVERTER","EXCHANGE")[idx-1]
    label(d,(32,49),title,40,"#e7f8ff",bold=True)
    label(d,(717,51),"L3",26,c,"rm",True)
    sphere(d,656,51,8,c)
    stroke(d,[(32,93),(726,93)],"#38596c",2)
    if cabin:
        cabin_diagram(d,c)
    elif idx%3==1:
        for i in range(3):
            k=35+(idx*47+i*17)%61
            dial(d,147+i*221,222,91,c,str(k),["kPa","%","C"][i],k*.01)
    elif idx%3==2:
        scope(d,35,125,397,167,c,idx)
        for i in range(5):
            stroke(d,[(469,147+33*i),(716,147+33*i)],"#203f58",15)
            stroke(d,[(469,147+33*i),(561+((i*29+idx*17)%141),147+33*i)],c,15)
    else:
        for i in range(22):
            y=int(257+53*sin(i*.45)+7*cos(i*.91))
            d.rectangle((36+14*i,y-74,44+14*i,293),c)
        scope(d,386,125,337,167,c,idx)
    for i,(x,s) in enumerate([(37,"HABITAT"),(298,"DECK 05"),(549,"DECK 00")]):
        d.rectangle((x,335,x+13,352),c)
        label(d,(x+27,341),s,18,"#99b5c7",bold=True)
    return img
