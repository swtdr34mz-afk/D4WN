# Made the first clips of Dawn (JPEG pack, up to 12.4). The pack is AV1 since then: new clips go in with tools/addclips.py
import numpy as np, io, struct, subprocess, sys
from PIL import Image, ImageFilter
W,H=396,578; FPS=15; Q=52
CX0,CX1,CY1=0.0,1.0,0.8203125   # the frame down to just below her knees (1050 of 1280 lines): what the panel shows
# pools: 1 = idle scene (stopped), 2 = calm, 4 = groove, 8 = dance, 16 = wild
POOL={1:1|2, 2:8|16, 3:8|16, 4:1|2, 5:2|4, 6:8, 7:4, 8:1|2, 9:4, 10:8, 11:1|2, 12:2, 13:4, 14:1|4, 15:16|8, 16:4, 17:1,
      18:8|16, 19:4, 20:4, 21:8, 22:1|4|8, 23:2|4, 24:1|2, 25:4|8, 26:8|16}
clips=[]
import numpy as _np
st=_np.asarray(Image.open('/home/claude/daw/res/hologram.png')).astype(_np.float32)
stl=(st[:,:,:3]*(st[:,:,3:]/255)).max(axis=2)
sh,sw=stl.shape
reg=stl[0:int(sh*CY1), int(sw*CX0):int(sw*CX1)]
reg=_np.asarray(Image.fromarray(reg.astype(_np.uint8)).resize((W,H),Image.LANCZOS)).astype(_np.float32)
raw0=subprocess.run(['ffmpeg','-v','error','-i','c7.mp4','-frames:v','1','-vf',f'scale={W}:{H}:flags=lanczos','-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
f0=_np.frombuffer(raw0,_np.uint8).reshape(H,W,3).max(axis=2).astype(_np.float32)
src=_np.sort(f0.ravel()); dst=_np.sort(reg.ravel())
LUT=_np.interp(_np.arange(256), src, dst)   # brightness of the clip -> brightness of the still at the same rank
LONG=[2,3,4,5,6,7,8,9,10,18,19,20,21,22,23,24,25,26]   # only the long clips for now
for i in LONG:
    raw=subprocess.run(['ffmpeg','-v','error','-i',f'c{i}.mp4','-vf',f'fps={FPS},crop=720:1050:0:0,scale={W}:{H}:flags=lanczos,unsharp=5:5:0.6','-f','rawvideo','-pix_fmt','rgb24','-'],capture_output=True).stdout
    fr=np.frombuffer(raw,np.uint8).reshape(-1,H,W,3)
    jp=[]
    for f in fr:
        # her own colours, untouched: only the faint grain of the black background goes
        lum=f.max(axis=2)
        keep=np.asarray(Image.fromarray(lum).filter(ImageFilter.MedianFilter(3)))>16
        img=(f*keep[:,:,None]).astype(np.uint8)
        b=io.BytesIO(); Image.fromarray(img).save(b,'JPEG',quality=Q,subsampling=2); jp.append(b.getvalue())
    clips.append((i,POOL[i],jp)); print(i,len(jp),sum(map(len,jp))//1024,'KB',file=sys.stderr)
out=bytearray(b'HOLO'+struct.pack('<HHHHfff',len(clips),FPS,W,H,CX0,CX1,CY1))
for i,pool,jp in clips:
    out+=struct.pack('<HHI',i,pool,len(jp))+b''.join(struct.pack('<I',len(x)) for x in jp)
for i,pool,jp in clips:
    for x in jp: out+=x
q=(len(out)+3)//4   # four pieces: one would be too big for a compiler
for k in range(4): open(f'/home/claude/daw/res/hologram_clips_{k+1}.bin','wb').write(out[k*q:(k+1)*q])
print(len(out)//1024,'KB total')
