"""Mock-ups of the second round (2026-12-26): flames, the Sun's day, graded boxes, the seconds outside."""
import math
import os
# Its helpers without its jobs.
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'mock.py')).read().split('\ndef sheet(')[0])
from PIL import Image
YEL=(255,220,130)
def drop(d,x,y,r,tall,c):
    """A flame: a disc and a tip above it."""
    disc(d,x,y,r,fill=c); t=(x,y-tall); a=math.acos(r/tall)
    poly(d,[t,(x+r*math.sin(a),y-r*math.cos(a)),(x-r*math.sin(a),y-r*math.cos(a))],fill=c)
def glass(d,m,k=1):
    h,w,n=92*k,60*k,4*k; lv=h*math.sqrt(1-m/60); hw=n+(w-n)*lv/h; S=(150,104,38)
    poly(d,[(CX-hw,CY-lv),(CX+hw,CY-lv),(CX,CY)],fill=S); poly(d,[(CX-hw,CY+lv),(CX+hw,CY+lv),(CX+w,CY+h),(CX-w,CY+h)],fill=S)
    for s in(-1,1):
        line(d,(CX+s*w,CY-h),(CX+s*n,CY),WHITE,3); line(d,(CX+s*n,CY),(CX+s*w,CY+h),WHITE,3); line(d,(CX-w-10,CY+s*h),(CX+w+10,CY+s*h),WHITE,6)
def flames(kind):
    im,d=new(); glass(d,19); text(d,CX,25,'19:19')
    for i in range(1,13):
        x,y=at(i/12,166); y+=5
        if i>7:
            if kind==1: disc(d,x,y+4,3.5,fill=DIM)
            else: drop(d,x,y,11,27,DIM); drop(d,x,y,9,23,(0,0,0))
        elif i==7: drop(d,x,y,13,33,AMBER if kind==2 else AMBER); drop(d,x,y+3,7,17,WHITE)
        else:
            drop(d,x,y,10,25,AMBER if kind==1 else GREY)
            if kind==1: drop(d,x,y+3,5,12,YEL)
    return save(im,f'f{kind}')
RISE,SET=5+32/60,20+39/60; NOON=(RISE+SET)/2
def sun(now,kind):
    im,d=new(); top=NOON if kind!=2 else 12; R=150
    f=lambda h:(h-top)/24
    day=RISE<=now<=SET
    for i in range(144):
        h=i/6; up=RISE<=h<=SET; x,y=at(f(h),R)
        c=mix(AMBER,.95) if up else mix(AMBER,.35); q=1.8 if up else 1.3
        disc(d,x,y,q,fill=c)
    for h in(RISE,SET): line(d,at(f(h),R-9),at(f(h),R+9),AMBER,3)
    for h in range(24):
        big=h%3==0
        if big: x,y=at(f(h),R+27); text(d,x,y,str(h),WHITE if RISE<=h<=SET else GREY,20)
        else: x,y=at(f(h),R+22); disc(d,x,y,1.5,fill=GREY)
    x,y=at(f(now),R)
    if day:
        disc(d,x,y,15,fill=(255,190,60))
        for a in range(12): line(d,(x+18*math.cos(a*math.pi/6),y+18*math.sin(a*math.pi/6)),(x+23*math.cos(a*math.pi/6),y+23*math.sin(a*math.pi/6)),(255,190,60),2)
    else: disc(d,x,y,13,fill=(0,0,0)); disc(d,x,y,13,edge=mix(AMBER,.75),w=3)
    if kind==3:
        text(d,CX,CY,'%02d:%02d'%(int(now),round(now%1*60)),WHITE,64)
    else: line(d,at(f(RISE),R-12),at(f(SET),R-12),mix(AMBER,.35),1.2)
    return save(im,f's{kind}{int(now)}')
def grade(im_h=19,m=19,s=52):
    im,d=new()
    def box(x,w,y,h,c,fill): d.rectangle(P([(x+1,y),(x+w-2,y+h)]),fill=c if fill else None,outline=c,width=K)
    for k in range(-7,8):
        a=1-abs(k)/8; box(CX-12+k*24,24,112,42,AMBER if k==0 else mix((200,200,200) if k<0 else (110,110,110),a),k<=0)
    text(d,CX,90,'19',px=36)
    prev=CX
    for y,v in((236,m),(360,s)):
        for i in range(60):
            a=.18+.82*(1-(v-i)/max(v,15)) if i<v else 1
            box(25+i*6,6,y,42+(5 if i%5==0 else 0),AMBER if i==v else mix((200,200,200),a) if i<v else DIM,i<=v)
        x=25+v*6+3; line(d,(prev,y-78),(25,y-4),mix(AMBER,.7),1); line(d,(prev,y-78),(385,y-4),mix(AMBER,.7),1)
        d.rectangle(P([(x-24,y-40),(x+24,y-10)]),fill=(0,0,0)); text(d,x,y-24,str(v),px=36); prev=x
    text(d,CX,25,'19:19'); return save(im,'g')
def comet(d,R,s,tail=.2):
    for k in range(60,-1,-1):
        l=1-k/60; x,y=at(s/60-tail*(1-l),R); disc(d,x,y,4.5*(.25+.75*l),fill=mix(WHITE,l*l))
def ring(d,a,b,ro,ri,c,fill=True):
    p=[at(a+(b-a)*i/20,ro) for i in range(21)]+[at(b-(b-a)*i/20,ri) for i in range(21)]
    poly(d,p,fill=c if fill else None,edge=None if fill else c,w=1)
def tile(im,mask):
    px,mk=im.load(),mask.load()
    for y in range(H):
        for x in range(W):
            if mk[x,y]>127 and (x%2 or y%2): px[x,y]=(0,0,0)
    return im
def tower():
    im,d=new(); mk,md=new()
    for i in range(12):
        ro=100+2.4*i; a,b=(i+.04)/12,(i+.96)/12
        ring(d,a,b,ro,40,AMBER if i==7 else mix(WHITE,.62+.38*i/6) if i<7 else DIM,i<=7)
        if i<7: ring(md,a,b,ro,40,WHITE)
    line(d,at(0,40),at(0,132),WHITE,3)
    for i in range(60):
        big=i%5==0
        if i>19: disc(d,*at(i/60,150),2 if big else 1,fill=DIM); continue
        t=9 if big else 6; line(d,at(i/60,150-.4*t),at(i/60,150+.3*t),AMBER,6 if big else 4); line(d,at(i/60,150),at(i/60,150+t),AMBER,3 if big else 2)
    comet(d,180,52); text(d,CX,25,'19:19')
    im=save(im,'t'); mk=mk.resize((W,H),Image.LANCZOS).convert('L'); return tile(im,mk)
def spiral():
    im,d=new(); now=19+19/60; T,S,hf=116,38,9.5
    for i in range(7,33):
        aw=i+.5-now; sh=max(0,(abs(aw)-7)/6)
        if sh>.95: continue
        r=T+S*aw/12; a=(i+.05)/12
        if i==19: ring(d,a,a+.075*19/60,r+hf,r-hf,AMBER); ring(d,a,a+.075,r+hf,r-hf,AMBER,False)
        else: ring(d,a,a+.075,r+hf,r-hf,mix((200,200,200) if i<19 else (110,110,110),1-sh),i<19)
    mid=T+S*(24-now)/12; line(d,(CX,CY-mid+16),(CX,CY-207),WHITE,3)
    text(d,CX-30,CY-198,'21'); text(d,CX+30,CY-198,'22',GREY); text(d,CX,CY,'19:19',px=40); comet(d,181,52); return save(im,'sp')
def sheet(name,ims):
    s=Image.new('RGB',(len(ims)*(W+10)-10,H),(60,60,60))
    for i,im in enumerate(ims): s.paste(im,(i*(W+10),0))
    s.save(f'{OUT}/{name}.png')
sheet('round2-sun',[sun(14+20/60,1),sun(14+20/60,2),sun(14+20/60,3),sun(22+40/60,3)])
sheet('round2-rest',[flames(1),flames(2),grade(),tower(),spiral()])
import os
for n in('f1','f2','s114','s214','s314','s322','g','t','sp'):
    os.remove(f'{OUT}/{n}.png')
