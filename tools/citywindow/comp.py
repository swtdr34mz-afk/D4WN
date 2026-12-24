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
def plus(a):
    r=a[4:th-4,px0:px1]; r[:]=cv2.addWeighted(r,.42,np.full_like(r,(12,9,6)),.58,0)
    cv2.rectangle(a,(px0,4),(px1,th-5),(70,60,48),1,cv2.LINE_AA)
    cx=(px0+px1)//2; cy=th//2-40; c=(240,214,60)
    glow=np.zeros_like(a[cy-60:cy+60,px0:px1]); 
    for g in (glow,): cv2.line(g,(88,36),(88,84),c,5,cv2.LINE_AA); cv2.line(g,(64,60),(112,60),c,5,cv2.LINE_AA)
    g2=cv2.GaussianBlur(glow,(0,0),9); r=a[cy-60:cy+60,px0:px1]; r[:]=cv2.add(cv2.add(r,g2),glow)
    cv2.line(a,(cx,cy-22),(cx,cy+22),(255,250,225),2,cv2.LINE_AA); cv2.line(a,(cx-22,cy),(cx+22,cy),(255,250,225),2,cv2.LINE_AA)
    t='ADD CHANNEL'; (tw_,_),_=cv2.getTextSize(t,cv2.FONT_HERSHEY_SIMPLEX,.48,1); cv2.putText(a,t,(cx-tw_//2,cy+62),cv2.FONT_HERSHEY_SIMPLEX,.48,(200,190,175),1,cv2.LINE_AA)
for i in range(N):
    f=np.frombuffer(p.stdout.read(W*H*3),np.uint8).reshape(H,W,3)
    f=cv2.cvtColor(cv2.resize(f,(tw,th),interpolation=cv2.INTER_CUBIC),cv2.COLOR_RGB2BGR)
    f=cv2.convertScaleAbs(f,alpha=.84)
    plus(f)
    o=s.copy(); a=o[22:h,x0:x1]; a[:]=cv2.add(f,logo[22:])
    if i==min(N-1,60): cv2.imwrite('still.png',o)
    if ff: ff.stdin.write(cv2.cvtColor(cv2.resize(o,(ow,oh),interpolation=cv2.INTER_AREA),cv2.COLOR_BGR2RGB).tobytes())
if ff: ff.stdin.close(); ff.wait()
