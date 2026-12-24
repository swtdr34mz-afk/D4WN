# signs as grey pictures: real type, so the banners read like banners
from PIL import Image,ImageDraw,ImageFont
import struct,random
random.seed(4)
F='/usr/share/fonts/opentype/noto/NotoSansCJK-Black.ttc'; F2='/usr/share/fonts/opentype/noto/NotoSerifCJK-Bold.ttc'
V=['夜明け','電脳都市','未来電機','合成音楽','新世界','拉麺','量子銀行','雨の街','机械之心','서울야간','龍','記憶売買','酒場','深夜放送','人造夢']
Hh=['夜明け放送','NEO DAWN 夜','電子音 4000','음악 도시']
out=[]
def one(txt,size,vert,font,style):
    f=ImageFont.truetype(font,size)
    pad=int(size*.32)
    if vert:
        w=size+2*pad; h=int(len(txt)*size*1.08)+2*pad
    else:
        w=int(f.getlength(txt))+2*pad; h=int(size*1.25)+2*pad
    im=Image.new('L',(w,h),0); d=ImageDraw.Draw(im)
    if style==1: d.rounded_rectangle([1,1,w-2,h-2],3,outline=190,width=2)
    if style==2: d.rectangle([0,0,w-1,h-1],fill=70)
    if style==3: d.rectangle([0,0,w-1,h-1],fill=235)
    ink=20 if style==3 else 255
    if vert:
        for i,c in enumerate(txt): d.text((w/2,pad+(i+.5)*size*1.08),c,font=f,fill=ink,anchor='mm')
    else: d.text((w/2,h/2),txt,font=f,fill=ink,anchor='mm')
    return im
for i,t in enumerate(V): out.append(one(t,34,True,F if i%3 else F2,i%4))
for i,t in enumerate(Hh): out.append(one(t,30,False,F,[2,1,0,3][i]))
with open('sprites.bin','wb') as o:
    o.write(struct.pack('i',len(out)))
    for im in out: o.write(struct.pack('ii',*im.size)); o.write(im.tobytes())
print(len(out),[i.size for i in out])
