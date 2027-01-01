"""Typeset captions and comparison boards around the original, uncropped renders."""
from PIL import Image, ImageFont, ImageDraw
from pathlib import Path
import sys
root=Path(__file__).resolve().parent.parent
cache=root/'source'/'cache'
out=root
names={'A':'KESTREL','B':'FOUNDRY','C':'MERIDIAN','D':'MERIDIAN ENAMEL'}
palette={'A':'#E8B453','B':'#F19B76','C':'#86E2CF','D':'#FFBA87'}
legend={'seated':'SEATED    /    COMBAT       1.20 M EYE     60° VERTICAL',
        'bridge':'RING    /    CREW 1.80 M      V2.3 ON FAR BALCONY',
        'detail':'DETAIL    /    OPERATOR CONTROLS'}
def label(im,loc,s,sz,color,bold=False,anc='lm'):
    path='arialbd.ttf' if bold else 'consolab.ttf'
    font=ImageFont.truetype('C:/Windows/Fonts/'+path,round(sz))
    ImageDraw.Draw(im).text(tuple(round(v) for v in loc),s,fill=color,font=font,anchor=anc)
def shot(v,kind,w):
    im=Image.open(cache/f'{v}_{kind}.png').convert('RGB')
    if im.width!=w: im=im.resize((w,round(9*w/16)),Image.Resampling.LANCZOS)
    return im
def plate(v,k,w=1920,draft=False):
    im=shot(v,k,w)
    h=round(.04375*w)
    pic=Image.new('RGB',(w,im.height+h),'#10161B')
    pic.paste(im)
    r=im.height+h*.496
    ImageDraw.Draw(pic).rectangle((0,im.height,.007*w,pic.height),palette[v])
    label(pic,(.022*w,r),v+'   /   '+names[v],(.0155 if v=='D' else .0175)*w,palette[v],True)
    label(pic,(.25*w,r),legend[k],.013*w,'#ECF0F1')
    label(pic,(.977*w,r),('DRAFT   /   ' if draft else '')+'SCALE RENDER',.013*w,'#B3C5CE',anc='rm')
    return pic
if __name__=='__main__':
    if sys.argv[1]=='test':
        v=sys.argv[2]
        w=1280
        pic=Image.new('RGB',(w,1164),'#10161B')
        pic.paste(plate(v,'seated',w,True))
        for i,k in enumerate(['bridge','detail']):pic.paste(plate(v,k,w//2,True),(w*i//2,776))
        pic.save(cache/f'{v}_review.png')
    if sys.argv[1]=='final':
        for v in 'ABCD':
            for kind in legend:
                plate(v,kind).save(out/f"{v}_{names[v].lower().replace(' ','_')}_{kind}.png",compress_level=4)


def board():
    sentences={
     'A': ('Two swept wings frame the main camera.',
           'The hand moves between the central stick and the row just below the picture.',
           'Checking the drive or cutting a load takes a turn to the side.'),
     'B': ('A full-size radar and a camera share one long instrument cabinet.',
           'The right hand stays by the stick and the left crosses the switch bank.',
           'The operator looks off-centre to follow the camera.'),
     'C': ('A tilted radar sits between two hand rests below a suspended monitor.',
           'The hand moves from the scope to the contact keys on its left.',
           'The smaller scope gives closely spaced tracks less room.'),
     'D': ('Meridian keeps the split layout and adds ivory enamel and oxide-red rails.',
           'The hand follows the same path between the scope and the left keys.',
           'The pale dials compete with the screens for attention.')}
    board=Image.new('RGB',(1680,3195),'#10161B')
    label(board,(27,42),'LUMEN    /    CDC    03',33,'#F1EEE6',True)
    label(board,(1648,42),'SEATED    1.20 M   /   60° VERTICAL        RING    1.80 M CREW        SCALE RENDERS',23,'#B7C7CD',anc='rm')
    for i,v in enumerate('ABCD'):
        y=i*778+83
        board.paste(shot(v,'seated',1120),(0,y))
        board.paste(shot(v,'bridge',560),(1120,y))
        board.paste(shot(v,'detail',560),(1120,y+315))
        draw=ImageDraw.Draw(board)
        draw.rectangle((0,y+630,12,y+777),palette[v])
        draw.line((1120,y,1120,y+630),fill='#11161B',width=4)
        draw.line((1120,y+315,1680,y+315),fill='#11161B',width=4)
        label(board,(34,y+703),v+'    '+names[v],(25 if v=='D' else 34),palette[v],True)
        for j,s in enumerate(sentences[v]):
            label(board,(374,y+669+j*33),s,24,('#E8EFF1' if j==0 else '#B4C6CE'))
    board.save(out/'00_comparison.png',compress_level=4)
def terminals():
    img=Image.new('RGB',(2176,2796),'#10161B')
    for i,v in enumerate('ABCD'):
        y=i*699
        label(img,(31,y+42),v+'   /   '+names[v],33,palette[v],True)
        label(img,(2148,y+42),'SCALE RENDER   /   SEATED    •    FOUR IDLE TERMINALS    /    PORT     +     STARBOARD',26,'#C7D5DC',anc='rm')
        for j,side in enumerate(['port','starboard']):
            img.paste(shot(v,side,1088),(j*1088,y+86))
    img.save(out/'01_log_terminals.png',compress_level=4)
if __name__=='__main__' and sys.argv[1]=='final':
    board()
    terminals()
    pair=Image.new('RGB',(1600,1940),'#10161B')
    for i,v in enumerate("CD"):
        pair.paste(plate(v,'seated',1600),(0,i*970))
    pair.save(out/'02_meridian_finishes.png',compress_level=4)

