# bake -> res/city.bin (run ./sprites.py, ./bake 1 24, then this)
import numpy as np,cv2,struct,sys
H,W=1546,1770
def jpg(a,q): return cv2.imencode('.jpg',a,[cv2.IMWRITE_JPEG_QUALITY,q])[1].tobytes()
def raw(f,n,at=0): return np.fromfile(f,np.uint8)[at:at+n]
rgb=lambda f:raw(f,W*H*3).reshape(H,W,3)[:,:,::-1]
on,wi,dr=rgb('on.raw'),rgb('wiped.raw'),rgb('drops.raw'); al=raw('drops.raw',W*H,W*H*3).reshape(H,W)
st=np.fromfile('storm.raw',np.uint8).reshape(2,H,W)
d=open('patches.bin','rb').read(); n=struct.unpack_from('i',d)[0]; at=4; P=[]
for i in range(n):
    x,y,w,h,t,idx,sid,_=struct.unpack_from('8i',d,at); at+=32
    a=np.frombuffer(d,np.uint8,w*h*4,at).reshape(h,w,4); at+=w*h*4
    P.append((x,y,w,h,t,jpg(a[:,:,2::-1].copy(),92)))
# all pictures are kept as 255*(v/255)^0.55, so the dark survives the JPEG; CityWindow.cpp undoes that
# the picture, the wiped glass, the drops and where they are, light in the clouds (two)
pics=[jpg(on,94),jpg(wi,90),jpg(dr,88),jpg(al,90)]+[jpg(cv2.resize(s,(W//4,H//4),interpolation=cv2.INTER_AREA),92) for s in st]
pics+=[jpg(m,90) for m in np.fromfile('hide.raw',np.uint8).reshape(1,H//4,W//4)]   # where the towers hide what flies
print([len(p) for p in pics],sum(len(p[5]) for p in P),n)
with open(sys.argv[1],'wb') as o:
    o.write(b'CIT2'+struct.pack('<4i',W,H,len(pics),n))
    for p in pics: o.write(struct.pack('<i',len(p))); o.write(p)
    for p in P: o.write(struct.pack('<6i',*p[:5],len(p[5]))); o.write(p[5])
