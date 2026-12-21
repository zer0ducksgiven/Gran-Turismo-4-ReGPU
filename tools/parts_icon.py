"""The used car lots' Parts button picture (a chrome spanner on a cog): drawn here, written to assets/parts_icon.png
and src/hal/parts_icon.h (its PNG bytes).

Run after changing it:  py -3 -I tools/parts_icon.py   (needs Pillow and numpy)
"""
import pathlib
ROOT = pathlib.Path(__file__).resolve().parent.parent
import math
from PIL import Image, ImageDraw, ImageFilter, ImageChops
S=1024
def lin_grad(w,h,stops,angle):
    # metallic gradient across direction 'angle' (radians), stops: list of (t, (r,g,b))
    img=Image.new('RGB',(w,h)); px=img.load()
    ca,sa=math.cos(angle),math.sin(angle)
    ts=[ (x*ca+y*sa) for x,y in ((0,0),(w,0),(0,h),(w,h))]; lo,hi=min(ts),max(ts)
    import numpy as np
    X,Y=np.meshgrid(np.arange(w),np.arange(h))
    T=((X*ca+Y*sa)-lo)/(hi-lo)
    out=np.zeros((h,w,3))
    for c in range(3):
        out[...,c]=np.interp(T,[s[0] for s in stops],[s[1][c] for s in stops])
    return Image.fromarray(out.astype('uint8'))
def rot(pts,cx,cy,a):
    c,s=math.cos(a),math.sin(a); return [(cx+(x-cx)*c-(y-cy)*s, cy+(x-cx)*s+(y-cy)*c) for x,y in pts]
chrome=[(0,(110,115,125)),(0.15,(250,251,253)),(0.3,(185,190,198)),(0.48,(135,140,150)),(0.6,(255,255,255)),(0.76,(175,180,190)),(1,(85,90,98))]
steel=[(0,(125,130,138)),(0.3,(222,225,230)),(0.55,(160,164,172)),(0.8,(232,234,238)),(1,(110,114,122))]

# --- cog (behind, upper left) ---
cog=Image.new('L',(S,S),0); d=ImageDraw.Draw(cog)
cx,cy,R,r=380,380,230,175; teeth=10
pts=[]
for i in range(teeth*4):
    a=2*math.pi*i/(teeth*4)
    rad=R if (i%4) in (1,2) else r+10
    pts.append((cx+rad*math.cos(a+0.08),cy+rad*math.sin(a+0.08)))
d.polygon(pts,fill=255); d.ellipse((cx-r-8,cy-r-8,cx+r+8,cy+r+8),fill=255)
d.ellipse((cx-80,cy-80,cx+80,cy+80),fill=0)
cogcol=lin_grad(S,S,steel,math.radians(60))
# inner ring groove
groove=Image.new('L',(S,S),0); ImageDraw.Draw(groove).ellipse((cx-135,cy-135,cx+135,cy+135),outline=255,width=14)

# --- spanner (front, diagonal like the key) ---
sp=Image.new('L',(S,S),0); d=ImageDraw.Draw(sp)
a=math.radians(-40)          # shaft direction up-right
x0,y0,x1,y1=230,820,770,300   # ring end bottom-left, open end top-right
L=math.hypot(x1-x0,y1-y0); ang=math.atan2(y1-y0,x1-x0)
hw=62
shaft=[(x0,y0-hw),(x0+L,y0-hw),(x0+L,y0+hw),(x0,y0+hw)]
d.polygon(rot(shaft,x0,y0,ang),fill=255)
d.ellipse((x0-140,y0-140,x0+140,y0+140),fill=255)                 # ring end
d.ellipse((x1-165,y1-165,x1+165,y1+165),fill=255)                 # open end head
# ring hole: 12-point
hole=[(x0+ (70 if i%2 else 84)*math.cos(i*math.pi/12+ang), y0+(70 if i%2 else 84)*math.sin(i*math.pi/12+ang)) for i in range(24)]
d.polygon(hole,fill=0)
# open jaw: slot along the shaft direction, outward
jw=78
jaw=[(x1-10,y1-jw),(x1+200,y1-jw-40),(x1+200,y1+jw+40),(x1-10,y1+jw)]
d.polygon(rot(jaw,x1,y1,ang+math.radians(15)),fill=0)
d.ellipse((x1-jw-6,y1-jw-6,x1+jw+6,y1+jw+6),fill=0)
spcol=lin_grad(S,S,chrome,ang+math.pi/2)
# bevel: darker edge
edge=sp.filter(ImageFilter.MinFilter(25)); rim=ImageChops.subtract(sp,edge)

out=Image.new('RGBA',(S,S),(0,0,0,0))
# shadows
def shadow(mask,dx,dy,blur,alpha):
    sh=Image.new('RGBA',(S,S),(0,0,0,0)); m=mask.filter(ImageFilter.GaussianBlur(blur)).point(lambda v:v*alpha//255)
    sh.putalpha(m); return ImageChops.offset(sh,dx,dy)
out.alpha_composite(shadow(cog,14,22,18,150))
c=cogcol.convert('RGBA'); c.putalpha(cog); out.alpha_composite(c)
g=Image.new('RGBA',(S,S),(60,62,70,0)); g.putalpha(ImageChops.multiply(groove,cog).point(lambda v:v*120//255)); out.alpha_composite(g)
out.alpha_composite(shadow(sp,18,28,20,190))
s=spcol.convert('RGBA'); s.putalpha(sp); out.alpha_composite(s)
r=Image.new('RGBA',(S,S),(40,42,48,0)); r.putalpha(rim.point(lambda v:v*150//255)); out.alpha_composite(r)
# outline
ol=ImageChops.subtract(sp.filter(ImageFilter.MaxFilter(9)),sp); o=Image.new('RGBA',(S,S),(30,30,34,0)); o.putalpha(ol.point(lambda v:v*200//255)); out.alpha_composite(o)
ol=ImageChops.subtract(cog.filter(ImageFilter.MaxFilter(9)),cog); o=Image.new('RGBA',(S,S),(30,30,34,0)); o.putalpha(ol.point(lambda v:v*170//255)); out.alpha_composite(o)
small=out.resize((128,128),Image.LANCZOS)
small.save(ROOT / "assets/parts_icon.png", optimize=True)
data = (ROOT / "assets/parts_icon.png").read_bytes()
rows = [", ".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
(ROOT / "src/hal/parts_icon.h").write_text(
    "#pragma once\n// The used car lots' Parts button picture (assets/parts_icon.png, by tools/parts_icon.py): PNG bytes\n"
    "inline constexpr unsigned char kPartsIconPng[] = {\n" + ",\n".join(rows) + "\n};\n", encoding="utf-8", newline="\n")
print(len(data), "bytes")
