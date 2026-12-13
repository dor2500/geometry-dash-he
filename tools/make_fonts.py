"""Builds the Hebrew bitmap fonts (BMFont .fnt + .png, three texture qualities)
from OFL fonts. Every pixel comes from Fredoka / Rubik - no game art is read."""
import os
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from PIL import Image, ImageDraw, ImageFont, ImageFilter
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
F = os.path.join(R, 'fonts'); OUT = os.path.join(R, 'mod', 'Resources', 'gdhe'); TTF = os.path.join(R, 'mod', 'gdhe')
os.makedirs(OUT, exist_ok=True); os.makedirs(TTF, exist_ok=True)

def static(src, axes, dst, family):
    f = instantiateVariableFont(TTFont(os.path.join(F, src)), axes)
    for r in f['name'].names:
        if r.nameID in (1, 4, 16): r.string = family
        if r.nameID in (2, 17): r.string = 'Regular'
        if r.nameID == 6: r.string = family.replace(' ', '')
    f['OS/2'].usWeightClass = 400; f['OS/2'].fsSelection = 0x40; f['head'].macStyle = 0
    f.save(os.path.join(TTF, dst)); return os.path.join(TTF, dst)
big = static('Fredoka.ttf', {'wght': 700, 'wdth': 100}, 'gdhe-bold.ttf', 'GDHE Bold')
chat = static('Rubik.ttf', {'wght': 430}, 'gdhe-text.ttf', 'GDHE Text')
hand = TTFont(os.path.join(F, 'GveretLevin-Regular.ttf'))
for r in hand['name'].names:
    if r.nameID in (1, 4, 16): r.string = 'GDHE Hand'
hand.save(os.path.join(TTF, 'gdhe-hand.ttf'))

CHARS = [chr(c) for c in range(33, 127)] + [chr(c) for c in range(0x5D0, 0x5EB)] + list('־״׳–—“”‘’•…₪×')
SS = 4
# name, ttf, per quality: (suffix, px size, baseline, lineHeight, base)
#        fill, embolden, outline, shadow (all in uhd px)
FONTS = {
 'bigFont':  dict(ttf=big, size=116, baseline=115, line=(35, 67, 130), base=(20, 39, 78), fill=((255,255,255),)*2, bold=3.0, out=5.5, sh=(4, 5), track=2, space=52),
 'goldFont': dict(ttf=big, size=93, baseline=92, line=(29, 55, 104), base=(15, 29, 59), fill=((255,152,8),(255,236,82)), bold=2.2, out=4.5, sh=(3, 4), track=0, space=42),
 'chatFont': dict(ttf=chat, size=58, baseline=54, line=(18, 37, 66), base=(15, 30, 54), fill=((255,255,255),)*2, bold=0, out=0, sh=None, track=1, space=15),
}
def build(name, o):
    for q, (suf, k) in enumerate((('', .25), ('-hd', .5), ('-uhd', 1.0))):
        s = k * SS
        font = ImageFont.truetype(o['ttf'], round(o['size'] * s))
        pad = int((o['out'] + o['bold'] + 8) * s) + SS * 2
        gl = []
        for ch in CHARS:
            x0, y0, x1, y1 = font.getbbox(ch, anchor='ls')
            if x1 <= x0: continue
            W = x1 - x0 + pad * 2; H = y1 - y0 + pad * 2
            W += -W % SS; H += -H % SS
            def mask(stroke):
                m = Image.new('L', (W, H), 0)
                ImageDraw.Draw(m).text((pad - x0, pad - y0), ch, font=font, fill=255, anchor='ls', stroke_width=round(stroke * s))
                return m
            body = mask(o['bold'])
            im = Image.new('RGBA', (W, H), (0, 0, 0, 0))
            if o['out']:
                om = mask(o['bold'] + o['out'])
                sh = Image.new('L', (W, H), 0); sh.paste(om, (round(o['sh'][0] * s), round(o['sh'][1] * s)))
                im = Image.composite(Image.new('RGBA', (W, H), (0, 0, 0, 105)), im, sh)
                im = Image.composite(Image.new('RGBA', (W, H), (0, 0, 0, 255)), im, om)
            a, b = o['fill']; g = Image.new('RGBA', (1, H)); top = -o['size'] * s * .68
            for y in range(H):
                t = min(1, max(0, ((y - pad + y0) - top) / -top)); g.putpixel((0, y), tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3)) + (255,))
            if not o['out']: im = Image.new('RGBA', (W, H), a + (0,))
            im = Image.composite(g.resize((W, H)), im, body)
            # box filter in premultiplied space
            r, gg, bb, al = im.split()
            im = im.convert('RGBa').resize((W // SS, H // SS), Image.BOX).convert('RGBA')
            bx = im.getchannel('A').getbbox(); im = im.crop(bx)
            adv = font.getlength(ch) / SS + (2 * o['bold'] + o['track']) * k
            gl.append((ch, im, round((x0 - pad) / SS + bx[0] + o['bold'] * k), round(o['baseline'] * k + (y0 - pad) / SS + bx[1]), round(adv)))
        gl.sort(key=lambda t: -t[1].height)
        S = 128
        while True:
            x = y = 1; h = 0; pos = []; ok = True
            for g in gl:
                w, hh = g[1].size
                if x + w + 2 > S: x = 1; y += h + 2; h = 0
                if y + hh + 2 > S: ok = False; break
                pos.append((x, y)); x += w + 2; h = max(h, hh)
            if ok: break
            S *= 2
        at = Image.new('RGBA', (S, S), (0, 0, 0, 0))
        L = [f'info face="GDHE" size={round(o["size"]*k)} bold=0 italic=0 charset="" unicode=1 stretchH=100 smooth=1 aa=1 padding=0,0,0,0 spacing=2,2',
             f'common lineHeight={o["line"][q]} base={o["base"][q]} scaleW={S} scaleH={S} pages=1 packed=0',
             f'page id=0 file="{name}{suf}.png"', f'chars count={len(gl) + 1}',
             f'char id=32 x=0 y=0 width=0 height=0 xoffset=0 yoffset=0 xadvance={round(o["space"]*k)} page=0 chnl=0 letter="space"']
        for (ch, im, xo, yo, adv), (x, y) in zip(gl, pos):
            at.paste(im, (x, y))
            L.append(f'char id={ord(ch)} x={x} y={y} width={im.width} height={im.height} xoffset={xo} yoffset={yo} xadvance={adv} page=0 chnl=0 letter="x"')
        at.save(os.path.join(OUT, name + suf + '.png'), optimize=True)
        open(os.path.join(OUT, name + suf + '.fnt'), 'w', newline='\n').write('\n'.join(L) + '\nkernings count=0\n')
        print(name + suf, S, len(gl))
for n, o in FONTS.items(): build(n, o)
