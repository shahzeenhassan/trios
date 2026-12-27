"""Rasterise the UI fonts (DejaVu, free licence) into kernel/font.h as 8-bit coverage bitmaps."""
import sys
from PIL import Image, ImageDraw, ImageFont
D='/usr/share/fonts/truetype/dejavu/'
FONTS=[('DejaVuSans.ttf',13),('DejaVuSansMono.ttf',13),('DejaVuSans.ttf',18),('DejaVuSans.ttf',25),('DejaVuSans.ttf',38),('DejaVuSans-Bold.ttf',13),('DejaVuSans.ttf',15),('DejaVuSans-Bold.ttf',15),('DejaVuSans-Bold.ttf',18),('DejaVuSans-Bold.ttf',25),('DejaVuSans-Bold.ttf',38),('DejaVuSans.ttf',11)]
CPS=sorted(set(list(range(32,127))+list(range(161,383))+list(range(0x384,0x3CF))+list(range(0x400,0x460))+[0x201A,0x201E,0x2020,0x2021,0x2030,0x2032,0x2033,0x2039,0x203A,0x20BD,0x2116,0x2122,0x2194,0x21D2,0x2200,0x2208,0x221E,0x2248,0x2260,0x25BC,0x25BE,0x25B2,0x25C0,0x2606,0x2714,0x2717,0x2665,0x2010,0x2011]+[0x2013,0x2014,0x2018,0x2019,0x201C,0x201D,0x2022,0x2026,0x20AC,0x2190,0x2191,0x2192,0x2193,0x2212,0x00D7,0x00F7,0x221A,0x232B,0x2713,0x2715,0x25A0,0x25B6,0x25CF,0x2605,0x2500,0x2502,0x250C,0x2510,0x2514,0x2518,0x2588,0x2591,0x2592,0x2593,0x03C0,0x2264,0x2265]))
o=['#pragma once\ntypedef struct{int cp;u32 off;short x,y,w,h,adv;}Glyph;\ntypedef struct{int h,n;const Glyph*g;const u8*px;}Font;\n']; rows=[]
for i,(fn,sz) in enumerate(FONTS):
    f=ImageFont.truetype(D+fn,sz); a,d=f.getmetrics(); h=a+d; px=bytearray(); gl=[]
    for c in CPS:
        im=Image.new('L',(sz*3,h+8)); ImageDraw.Draw(im).text((sz,0),chr(c),255,font=f); b=im.getbbox() or (sz,0,sz,0)
        gl.append('{%d,%d,%d,%d,%d,%d,%d}'%(c,len(px),b[0]-sz,b[1],b[2]-b[0],b[3]-b[1],round(f.getlength(chr(c))))); px+=im.crop(b).tobytes() if b[2]>b[0] else b''
    o.append('static const Glyph g%d[]={%s};\nstatic const u8 p%d[]={%s};\n'%(i,','.join(gl),i,','.join(map(str,px)))); rows.append('{%d,%d,g%d,p%d}'%(h,len(gl),i,i))
o.append('static const Font fonts[]={%s};\n'%','.join(rows)); open(sys.argv[1],'w').write(''.join(o))
