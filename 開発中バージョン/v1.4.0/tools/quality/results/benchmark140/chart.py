from PIL import Image, ImageDraw, ImageFont
from pathlib import Path as P
import json
data=json.loads(P('stats.json').read_text('utf8'))
S=2
W,H=1600,1150
im=Image.new('RGB',(W*S,H*S),'white')
d=ImageDraw.Draw(im)
ink='#142338'; sub='#51647A'; faint='#DDE5EE'; blue='#1059CC'; green='#007A69'
def line(x,y,X,Y,c=faint,w=1):
 d.line(tuple(round(i*S) for i in (x,y,X,Y)),c,w*S)
def T(x,y,s,z,c=ink,b=False,a='l',en=False):
 name=('segoeuib.ttf' if b else 'segoeui.ttf') if en else ('meiryob.ttc' if b else 'meiryo.ttc')
 f=ImageFont.truetype('C:/Windows/Fonts/'+name,z*S)
 box=d.textbbox((0,0),s,font=f)
 w=box[2]-box[0]
 l=x*S-{'l':0,'c':w/2,'r':w}[a]
 assert l>=0 and l+w<=W*S,(s,l,w)
 d.text((l-box[0],y*S-(box[3]+box[1])/2),s,font=f,fill=c)
def dot(x,y,c,r):
 for rr,col in [(r+7,('#DDEBFF' if c==blue else '#D5F4EA')),(r+3,'white'),(r,c)]:
  d.ellipse(tuple(round(k*S) for k in [x-rr,y-rr,x+rr,y+rr]),fill=col)
T(78,78,'IMEの変換精度',60,ink,True)
T(80,148,'IME Benchmark system  ／  日本語 1,099問',28,sub)
T(1515,80,'Addy IME  v1.4.0',30,blue,True,'r',True)
T(1515,135,'2027.01.01    /    C3',23,sub,False,'r',True)
line(80,193,1520,193,ink,2)
T(82,243,'名前・専門用語・数字の多い文',27,ink,True)
T(523,244,'298問',23,sub)
L,R,top,bot=190,1482,303,666
X=lambda v:L+(R-L)*(v-90)/10
Y=lambda v:bot-(bot-top)*(v-85)/15
for i in range(90,101,2):
 x=X(i);line(x,top,x,bot,'#EEF2F7');T(x,701,f'{i}%',24,sub,False,'c',True)
for i in range(85,101,5):
 y=Y(i);line(L,y,R,y,faint if i>85 else '#A2B1C4',1 if i>85 else 2)
 T(L-26,y,f'{i}%',24,sub,False,'r',True)
for k,c,title,side in [('addy',blue,'Addy IME',-1),('msime',green,'Microsoft IME',1)]:
 a=data[k]['ordinary']['percent'];b=data[k]['jaC']['percent']
 x,y=X(a),Y(b)
 for j in range(int(y)+23,bot,12):line(x,j,x,min(j+5,bot),c,1)
 for j in range(L,int(x)-25,12):line(j,y,j+5,y,c,1)
 dot(x,y,c,15)
 T(x+side*38,y-31,title,34,c,True,'l' if side==1 else 'r',True)
T(1516,753,'ふつうの文  801問',26,ink,True,'r')
d.rounded_rectangle((80*S,802*S,1520*S,866*S),radius=10*S,fill='#EFF4FA')
T(111,834,'入力方式',23,sub,True)
for x,s in [(684,'ふつうの文'),(1100,'名前・専門用語・数字の多い文'),(1480,'全体の正解率')]:
 T(x,834,s,22,sub,True,'r')
for k,c,title,y in [('addy',blue,'Addy IME',906),('msime',green,'Microsoft IME',985)]:
 dot(122,y,c,9);T(154,y,title,29,c,True,'l',True)
 for x,g in [(684,'ordinary'),(1100,'jaC'),(1480,'total')]:
  q=data[k][g]
  T(x-145,y+1,f"{q['good']:,} / {q['n']:,}",23,sub,False,'r',True)
  T(x,y,f"{q['percent']:.2f}%",31,c if g=='total' else ink,True,'r',True)
line(80,946,1520,946);line(80,1027,1520,1027)
T(82,1064,'Addy は個人データを空にしてキー入力を再現。Microsoft は学習オフの公開実測値を使用（開始時の履歴は未確認）。',21,sub)
T(82,1110,'採点は完全一致と表記ゆれ（A）を正解に集計。出典  Capitata「IME Benchmark system」CC BY 4.0 ／ 独自集計',20,sub)
im.save('IME-1099.png')
