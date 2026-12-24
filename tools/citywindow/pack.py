# bake -> res/city.bin (run ./sprites.py, ./bake 1 24, then this)
import numpy as np,cv2,struct,sys
H,W=1546,1770
def jpg(a,q): return cv2.imencode('.jpg',a,[cv2.IMWRITE_JPEG_QUALITY,q])[1].tobytes()
on=np.fromfile('on.raw',np.uint8).reshape(H,W,3)[:,:,::-1]; wi=np.fromfile('wiped.raw',np.uint8).reshape(H,W,3)[:,:,::-1]
d=open('patches.bin','rb').read(); n=struct.unpack_from('i',d)[0]; at=4; P=[]
for i in range(n):
    x,y,w,h,t,idx,sid,_=struct.unpack_from('8i',d,at); at+=32
    a=np.frombuffer(d,np.uint8,w*h*4,at).reshape(h,w,4); at+=w*h*4
    P.append((x,y,w,h,t,jpg(a[:,:,2::-1].copy(),90)))
a,b=jpg(on,91),jpg(wi,88)
lanes=[list(map(int,l.split(','))) for l in open('lanes.txt')]
with open(sys.argv[1],'wb') as o:
    o.write(b'CITY'+struct.pack('<5i',W,H,len(a),len(b),n)); o.write(a); o.write(b)
    for p in P: o.write(struct.pack('<6i',*p[:5],len(p[5]))); o.write(p[5])
    for l in lanes: o.write(bytes(l))
cv2.imwrite('p0.png',on)
