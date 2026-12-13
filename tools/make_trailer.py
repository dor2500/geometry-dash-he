import subprocess,os,sys
from PIL import Image,ImageDraw,ImageFont,ImageFilter,features
P='./'; T='./takes/'
B=P+'mod/gdhe/gdhe-bold.ttf'; R=P+'mod/gdhe/gdhe-text.ttf'
RAQM=features.check('raqm')
try:
    from bidi.algorithm import get_display
except ImportError: get_display=None
def vis(s): return s if RAQM else get_display(s,base_dir='R')
def text(im,s,y,size,fill=((255,236,82),(255,152,8)),stroke=8,font=B,x=None):
    f=ImageFont.truetype(font,size); kw=dict(direction='rtl') if RAQM else {}
    s=vis(s); l,t,r,b=f.getbbox(s,**kw,stroke_width=stroke); w=r-l
    X=(im.width-w)//2-l if x is None else x
    m=Image.new('L',im.size); ImageDraw.Draw(m).text((X,y),s,font=f,fill=255,stroke_width=stroke,**kw)
    sh=Image.new('L',im.size); sh.paste(m,(5,7)); im.alpha_composite(Image.merge('RGBA',(Image.new('L',im.size),)*3+(sh.point(lambda v:v*150//255),)))
    im.paste((0,0,0,255),mask=m)
    m=Image.new('L',im.size); ImageDraw.Draw(m).text((X,y),s,font=f,fill=255,**kw)
    g=Image.new('RGBA',im.size)
    for yy in range(max(0,y),min(im.height,y+int(size*1.4))):
        k=min(1,max(0,(yy-y-size*.25)/(size*.8))); g.paste(tuple(int(a+(c-a)*k) for a,c in zip(*fill))+(255,),(0,yy,im.width,yy+1))
    im.paste(g,mask=m)
W=((255,255,255),(255,255,255))
def title(name,s,sub=None):
    im=Image.new('RGBA',(1920,1080)); text(im,s,70,92)
    if sub: text(im,sub,190,44,W,5)
    im.save(name)
def low(name,s,sub=None):
    im=Image.new('RGBA',(1920,1080)); d=ImageDraw.Draw(im)
    for y in range(760,1080): d.line((0,y,1920,y),fill=(0,0,0,int(min(1,(y-760)/130)*215)))
    text(im,s,850 if sub else 900,88)
    if sub: text(im,sub,975,42,W,5)
    im.save(name)
def speech(name,s):
    im=Image.new('RGBA',(1920,1080)); f=ImageFont.truetype(R,46); w=int(f.getlength(vis(s)))+90
    ImageDraw.Draw(im).rounded_rectangle(((1920-w)//2,930,(1920+w)//2,1010),28,fill=(0,0,0,190),outline=(255,220,40,255),width=4); text(im,s,938,46,W,0,R); im.save(name)
def card(name,bg,lines):
    im=Image.new('RGB',(1920,1080),bg[0]); d=ImageDraw.Draw(im)
    for y in range(1080): d.line((0,y,1920,y),fill=tuple(int(a+(b-a)*y/1080) for a,b in zip(*bg)))
    import random; random.seed(4)
    for _ in range(26):
        x,y,s=random.randrange(0,1920,120),random.randrange(0,900,120),random.choice((120,240)); d.rectangle((x,y,x+s-12,y+s-12),outline=tuple(min(255,c+22) for c in bg[0]),width=6)
    d.rectangle((0,900,1920,1080),fill=tuple(c//3 for c in bg[1])); d.line((0,900,1920,900),fill='white',width=4)
    for i in range(3): x=1350+i*92; d.polygon([(x,898),(x+46,806),(x+92,898)],fill='black',outline='white',width=5)
    d.rectangle((420,778,540,898),fill=(124,255,0),outline='black',width=8); d.rectangle((452,810,508,866),fill=(0,0,0)); d.rectangle((466,824,494,852),fill=(0,255,255))
    im=im.convert('RGBA')
    for s,y,z,w in lines: text(im,s,y,z,W if w else ((255,236,82),(255,152,8)),9 if z>70 else 5)
    im.convert('RGB').save(name)
card('c0.png',((40,90,235),(14,30,120)),[('גאומטרי דאש בעברית',250,150,0),('מוד מעריצים · 8bit · 4K · קריין · שלבים מהשירים שלך',480,54,1)])
card('c1.png',((170,30,200),(60,8,90)),[('קופצים?',190,170,0),('github.com/dor2500/geometry-dash-he',430,60,1),('חינם וקוד פתוח · צריך את המשחק המקורי · Windows',540,44,1),('מוד לא רשמי. Geometry Dash שייך ל-RobTop Games',620,34,1)])
low('t1.png','התפריטים והטקסטים בעברית'); title('t2.png','5 שלבים חדשים','עם מוזיקה מקורית'); title('t3.png','מצב 8bit','לחיצה אחת, גם באמצע שלב'); title('t4.png','שלב השבוע','בוחרים שיר ורמה, והשלב נבנה לבד')
title('t5.png','קריין בעברית','צץ באמצע המשחק'); title('t6.png','1 עד 120 FPS','ורינדור ב-4K')
low('t4b.png','שלב השבוע','בוחרים שיר ורמה, והשלב נבנה לבד'); speech('s4.png','בניתי שלב מהשיר שלכם. בהצלחה עם זה.'); speech('s5a.png','תשעים אחוז! רק לא להילחץ!'); speech('s5b.png','ניצחון! השלב הושלם!')
# clip, in, dur, overlays[(png,from,to)], own audio?
S=[('c0.png',0,2.6,[],0),('menus',2.4,1.6,[('t1.png',0,9)],0),('menus',4.4,1.5,[('t1.png',0,9)],0),('menus',7.7,1.9,[('t1.png',0,9)],0),
 ('demon',6.4,5.6,[('t2.png',0,9)],1),('demon',24.4,9.4,[('t3.png',.6,4.6)],1),('weekly',3.3,2.6,[('t4b.png',0,9)],0),('weekly',5.9,7.6,[('t4.png',2.2,5.4),('s4.png',.1,3.6)],1),
 ('demon',55.4,4.2,[('t5.png',0,9),('s5a.png',.6,3.1)],1),('demon',61.9,3.6,[('s5b.png',1.5,3.2)],1),('fps',7.4,5.2,[('t6.png',0,9)],0),('c1.png',0,4.2,[],0)]
S=[s for s in S if s[0]!='fps' or os.path.exists(T+'fps.mp4')]
tot=0;parts=[]
for i,(c,a,d,ov,own) in enumerate(S):
    o=f'p{i}.mp4'; cmd=['ffmpeg','-y','-v','error']
    cmd+=(['-loop','1','-framerate','60','-t',str(d),'-i',c] if c.endswith('png') else ['-ss',str(a),'-t',str(d),'-i',T+c+'.mp4'])
    for p,_,_ in ov: cmd+=['-loop','1','-framerate','60','-t',str(d),'-i',p]
    n=len(ov)+1; cmd+=['-ss',str(round(16+tot,2)),'-t',str(d),'-i',P+'mod/gdhe/songs/4.mp3']
    f='[0:v]fps=60,scale=1920:1080,setsar=1[v0];'; 
    for k,(p,x,y) in enumerate(ov): y=min(y,d); f+=f"[{k+1}:v]format=rgba,fade=in:st={x}:d=0.2:alpha=1,fade=out:st={y-.2:.2f}:d=0.2:alpha=1[o{k}];[v{k}][o{k}]overlay=0:0:enable='between(t,{x},{y})'[v{k+1}];"
    f+=f"[v{len(ov)}]format=yuv420p[v];"+(f"[0:a]" if own else f"[{n}:a]")+f"aresample=48000,aformat=channel_layouts=stereo,volume={1 if own else .75},afade=in:d=0.12,afade=out:st={d-.15:.2f}:d=0.15,apad,atrim=0:{d}[a]"
    cmd+=['-filter_complex',f,'-map','[v]','-map','[a]','-t',str(d),'-c:v','libx264','-crf','16','-preset','medium','-c:a','pcm_s16le' if 0 else 'aac','-b:a','256k',o]; subprocess.run(cmd,check=True)
    if not own: tot+=d
    parts.append(o)
n=len(parts); tt=sum(s[2] for s in S)
f=''.join(f'[{i}:v][{i}:a]' for i in range(n))+f'concat=n={n}:v=1:a=1[v][a];[v]fade=in:d=0.4,fade=out:st={tt-.6:.2f}:d=0.6[v2];[a]afade=out:st={tt-1:.2f}:d=1,loudnorm=I=-15:TP=-1.5[a2]'
subprocess.run(['ffmpeg','-y','-v','error']+sum((['-i',p] for p in parts),[])+['-filter_complex',f,'-map','[v2]','-map','[a2]','-c:v','libx264','-crf','20','-preset','slow','-pix_fmt','yuv420p','-c:a','aac','-ar','48000','-b:a','192k','-movflags','+faststart','trailer.mp4'],check=True)
print('total',tt,os.path.getsize('trailer.mp4')>>20,'MB')
