"""Three packed channels for a night-to-day alpine reflection on the lounge screen.

R = depth plane, G = diffuse rock or snow value, B = occupied windows and promenade lamps.
The game mirrors this height field in the lake with time-dependent ripples.
"""
from math import cos,sin,pi
from random import Random
from io import BytesIO
from PIL import Image, ImageDraw
from geometry import OUTPUT, publish

W,H=2560,776

def relief(rng,points,amplitude):
    samples=[]
    def split(a,b,level):
        x,y=a
        end,high=b
        if end-x<2:
            samples.append(y)
            return
        m=(x+end)//2
        p=(m,(y+high)*.5+rng.uniform(-level,level))
        split(a,p,level*.626)
        split(p,b,level*.626)
    pts=[(round(u*W),v) for u,v in points]
    for a,b in zip(pts,pts[1:]):
        split(a,b,amplitude)
    return samples

def fir(d,rng,x,y,h,plane):
    w=round(h*.123)
    tint=rng.randrange(7,62)
    d.line((x,y-h,x,y),fill=(plane,tint,0),width=max(1,w//4))
    for i in range(10):
        at=y-h+i*.071*h
        size=w*(.23+i*.085)
        for side in (-1,1):
            d.polygon([(x,at),(x+side*size*rng.uniform(.76,1.2),at+h*.18),(x,at+h*.15)],
                      fill=(plane,min(255,tint+5*side),0))

def cottage(d,rng,x,y,w):
    h=int(.67*w)
    d.rectangle((x-w,y-h,x+w,y),fill=(200,93,0))
    d.polygon([(x-w-3,y-h),(x,y-1.8*h),(x+w+3,y-h)],fill=(208,32,0))
    for u in range(x-w+4,x+w-2,6):
        if rng.random()>.35:
            d.rectangle((u,y-h+2,u+2,y-2),(213,167,rng.randrange(165,255)))

def rock_faces(data,contours):
    # Advect the large ridge slope along gullies instead of extending a sample
    # down an entire column. Two independent fields break up the snow line.
    rng=Random(2281)
    def noise(w,h):
        field=Image.frombytes("L",(w,h),rng.randbytes(w*h))
        return field.resize((W,H),Image.Resampling.BICUBIC).tobytes()
    warp=noise(34,11)
    ridged=noise(183,56)
    detail=noise(647,307)
    cracks=noise(1276,329)
    grit=rng.randbytes(W*H)
    pixels=bytearray(data.tobytes())
    for plane,profile in contours.items():
        slope=[profile[min(W-1,x+23)]-profile[max(0,x-23)] for x in range(W)]
        trend=[max(-.69,min(.69,(profile[min(W-1,x+72)]-profile[max(0,x-72)])*.0084)) for x in range(W)]
        for x,crest in enumerate(profile):
            lo=max(0,round(crest))
            for y in range(lo,min(H,lo+427)):
                at=y*W+x
                if pixels[at*3]!=plane:
                    continue
                dy=y-lo
                a,b,c=warp[at]-128,ridged[at]-128,detail[at]-128
                e,f=cracks[at]-128,grit[at]-128
                drift=(dy*trend[x]-(a*.31+b*.13+c*.049+e*.022))*min(1,dy*.057)
                k=int(min(W-1,max(0,x-drift)))
                delta=slope[k]+.21*b+.112*c+.065*e
                light=max(.08,min(.94,.533+delta*.0114))
                stone=33+104*light+.094*c+.055*e+.047*f
                snowline=464-.665*plane+.401*a+.212*b+.15*c+.08*e+f*.039
                snow=min(1,max(0,(snowline-y-1.11*abs(delta)+4)/19))
                ice=165+light*89+.047*f
                pixels[3*at+1]=int(max(3,min(255,stone+(ice-stone)*snow)))
    return Image.frombytes("RGB",(W,H),bytes(pixels))

def generate():
    rng=Random(1031)
    data=Image.new("RGB",(W,H),(0,0,0))
    d=ImageDraw.Draw(data)
    ridges=[
      [(0,317),(.16,346),(.26,453),(.44,212),(.55,432),(.61,331),(.81,519),(1,279)],
      [(0,521),(.22,338),(.33,452),(.39,381),(.52,544),(.64,357),(.69,304),(.82,424),(1,281)],
      [(0,418),(.07,364),(.19,483),(.31,512),(.48,636),(.76,488),(.909,389),(1,281)],
      [(0,425),(.19,571),(.44,672),(.61,639),(.72,603),(.86,397),(.936,501),(1,411)],
      [(0,572),(.21,645),(.36,703),(.61,706),(.76,657),(.9,588),(1,595)],
      [(0,618),(.124,638),(.222,723),(.443,739),(.752,721),(.911,676),(1,571)],
      [(0,698),(.069,697),(.297,754),(.452,772),(.542,759),(.779,758),(.885,709),(1,702)],
    ]
    contours={}
    for i,nodes in enumerate(ridges):
        heights=relief(rng,nodes,43 if i<3 else 16)
        plane=(34,58,80,106,134,165,191)[i]
        if i<4:
            contours[plane]=heights
        for x,y in enumerate(heights):
            albedo=int(72+26*sin(x*.029)+18*cos(.059*x))
            d.line((x,y,x,H),fill=(plane,albedo,0))
            if i>=3 and x%3==0:
                fir(d,rng,x,y+5,rng.randint(6,8+i*i),plane+3)
    data=rock_faces(data,contours)
    d=ImageDraw.Draw(data)
    for x in range(1774,2111,7):
        if rng.random()<.39:
            cottage(d,rng,x,752+rng.randrange(-19,6),rng.randrange(8,22))
    for x in range(1752,2147,13):
        d.ellipse((x,769-rng.randrange(3),x+3,771),(205,145,229))
    for x in range(0,178,4):
        h=round((1-x/240)*rng.uniform(87,334))
        fir(d,rng,x,H,h,232)
        fir(d,rng,W-x-1,H,round(h*.743),240)
    with BytesIO() as buffer:
        data.save(buffer,format="PNG",compress_level=6)
        publish(OUTPUT/"alpine.png",buffer.getvalue())

if __name__=="__main__":
    generate()
