# Mock-ups of the calendar page's parts, Istanbul: 2026-06-21 19:19, the last two 2026-12-26 11:30. Values worked out by hand.
import math
from PIL import Image, ImageDraw, ImageFont
F='tools/fonts/JetBrainsMono-Regular.ttf'
f=lambda s: ImageFont.truetype(F,s)
G,W,A,E=(150,150,150),(255,255,255),(255,176,64),(72,210,110)
def screen(page):
    i=Image.new('RGB',(410,502)); d=ImageDraw.Draw(i)
    for box,a,c in(((5,5,240,240),180,(255,204,60)),((170,5,405,240),270,(72,210,110)),((5,262,240,497),90,(184,198,230)),((170,262,405,497),0,W)): d.arc(box,a,a+90,c,5)
    d.text((205,18),page,W,f(26),'mm'); d.line((135,37,275,37),(90,90,95),3); return i,d
def table(title,rows,step=38):
    i,d=screen('Takvim'); d.text((205,105),title,G,f(26),'mm'); y=143
    for l,v,c in rows: d.text((20,y),l,G if c!=A else A,f(26),'lm'); d.text((390,y),v,c,f(26),'rm'); y+=step
    return i
a=table('Bugün',[('Hicri','5 Muharrem 1448',E),('Rumi','8 Haziran 1442',W),('İran','31 Hordad 1405',W),('İbrani','6 Tammuz 5786',W),('Çin','5. ay 7. gün',W),('Hint','31 Jyaistha 1948',W),('Etiyopya','14 Sene 2018',W),('Jülyen gün','2461213',W)])
n=['Sıçan','Sığır','Pars','Tavşan','Ejder','Yılan','At','Koyun','Maymun','Tavuk','Köpek','Domuz']
def animals(hour,lines,boxes):
    i,d=screen('Takvim'); d.text((205,72),'Hayvanlı takvim',G,f(18),'mm')
    for k,s in enumerate(n):
        t=math.radians(k*30-90); x,y=205+158*math.cos(t),264+155*math.sin(t)
        w=len(s)*5.4+9
        if k in boxes: d.rounded_rectangle((x-w,y-17,x+w,y+17),9,outline=boxes[k],width=3)
        d.text((x,y),s,boxes.get(k,W if k==hour else G),f(18),'mm')
    for q,(l,v,c) in enumerate(lines): d.text((116,196+q*33),l,G,f(18),'lm'); d.text((296,196+q*33),v,c,f(18),'rm')
    return i
def rows(h): return [('Türk (eski)',h,(230,120,120) if h!='At' else A),('Türk (yeni)','At',A),('Çin','Ateş Atı',W)]
b=animals(10,rows('At')+[('Saat','Köpek',W)],{6:A})
b2=animals(6,rows('Koyun')+[('Saat','At',W)],{6:A,7:(230,120,120)})
h1=table('Halk takvimi',[('Hızır günleri','47. gün',W),('Eski ay','8 Kiraz',W),('Gün dönümü','bugün',A),('Eyyamıbahur','1 Ağu  41',W),('Bağ bozumu','19 Eki 120',W),('Kasım günleri','8 Kas 140',W),('Pastırma yazı','11 Kas 143',W),('Zemheri','22 Ara 184',W)])
h2=table('Halk takvimi',[('Kasım günleri','49. gün',W),('Eski ay','13 Karakış',W),('Zemheri','5. gün / 40',A),('Hamsin','31 Oca  36',W),('Cemre: hava','20 Şub  56',W),('Cemre: su','27 Şub  63',W),('Cemre: toprak','6 Mar  70',W),('Bağ budama','9 Mar  73',W)])
sr,ss=5*60+32,20*60+39; o=['Güneş','Venüs','Merkür','Ay','Satürn','Jüpiter','Mars']; h=(ss-sr)/12; nl=(1440-ss+sr)/12
rows=[]
for k in range(8,16):
    m=round(sr+k*h) if k<12 else round(ss+(k-12)*nl); rows.append((f'{k%12+1:2d}. '+('gündüz' if k<12 else 'gece'),f'{o[k%7]} {m//60%24:02d}:{m%60:02d}',A if k==10 else W))
c=table('Gezegen saatleri',rows)
e=table('Eski saatler',[('Ezani','10:39',W),('İtalyan','22:39',W),('Babil','13:47',W),('Mevsimlik','11. saat',W),('Japon','Maymun',W),('Çin, Türk','Köpek',W),('Etiyopya','1:19',W),('Onluk','8.05',W)])
s=Image.new('RGB',(4*420+10,2*512+10),(70,70,70))
for k,i in enumerate((a,b,c,e,h1,h2,b2)): s.paste(i,(10+k%4*420,10+k//4*512))
s.save('docs/superpowers/specs/2026-12-26-calendars/sheet.png')
