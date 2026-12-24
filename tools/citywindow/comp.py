import numpy as np,cv2,subprocess,sys
s=cv2.imread('/mnt/user-data/uploads/a6f35709-image.png'); h,w=s.shape[:2]
x0,x1,y0,y1=533,2672,0,h
bg=np.array([12,8,5],np.uint8)
area=s[y0:y1,x0:x1].copy()
# what stands in the empty space (line of text on top, the maker's logo) stays
d=cv2.absdiff(area,np.full_like(area,bg)).max(2); keep=(d>10).astype(np.uint8)
top=np.zeros_like(keep); top[:22]=1
text=((keep>0)&(top>0))
logo=cv2.subtract(area,np.full_like(area,bg)); logo[:22]=0; logo[:,:4]=0; logo[:,-14:]=0
W,H=1770,1546; tw,th=x1-x0,h-22
N=int(sys.argv[1])
p=subprocess.Popen(['./city',str(N),'24'],stdout=subprocess.PIPE)
ow,oh=1920,2*(int(1920*h/w)//2)
ff=None
if N>1: ff=subprocess.Popen(f'ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgr24 -s {ow}x{oh} -r 24 -i - -c:v libx264 -crf 19 -preset medium -pix_fmt yuv420p -movflags +faststart D4WN_MIX_city_window.mp4'.replace('bgr24','rgb24').split(),stdin=subprocess.PIPE)
# the plus: a slot shaped like a channel, right of the last one
px0,px1=8,8+177
def plus(a): pass
for i in range(N):
    f=np.frombuffer(p.stdout.read(W*H*3),np.uint8).reshape(H,W,3)
    f=cv2.cvtColor(cv2.resize(f,(tw,th),interpolation=cv2.INTER_CUBIC),cv2.COLOR_RGB2BGR)
    f=cv2.convertScaleAbs(f,alpha=.90)
    plus(f)
    o=s.copy(); a=o[22:h,x0:x1]; a[:]=cv2.add(f,logo[22:])
    if i==min(N-1,60): cv2.imwrite('still.png',o)
    if ff: ff.stdin.write(cv2.cvtColor(cv2.resize(o,(ow,oh),interpolation=cv2.INTER_AREA),cv2.COLOR_BGR2RGB).tobytes())
if ff: ff.stdin.close(); ff.wait()
