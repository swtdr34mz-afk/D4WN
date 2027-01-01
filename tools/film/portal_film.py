import subprocess, time, sys, os, json
from Xlib import X, display, Xatom
from Xlib.ext import xtest
W,H=1280,720
xv=subprocess.Popen(['Xvfb',':78','-screen','0','1280x720x24','-dpi','192'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(1)
os.environ.update(DISPLAY=':78',no_proxy='127.0.0.1,localhost',NO_PROXY='127.0.0.1,localhost')
d=display.Display(); root=d.screen().root
root.change_property(Xatom.RESOURCE_MANAGER,Xatom.STRING,8,b'Xft.dpi:\t192\n'); d.sync()
app=subprocess.Popen(['./P0RT4L-Linux/P0RT4L','--catalog','http://127.0.0.1:8792/hubl.json','--home','/tmp/pt/home','--data','/tmp/pt/data'],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
time.sleep(7)
def win():
    best=None
    for w in root.query_tree().children:
        g=w.get_geometry()
        if w.get_attributes().map_state==X.IsViewable and g.width>600 and (best is None or g.width*g.height>best[1]): best=(w,g.width*g.height)
    return best[0]
w=win(); print(w.get_geometry()); w.configure(x=0,y=0,width=W,height=H); d.sync(); time.sleep(3); print(w.get_geometry())
log=[]; pos=[960,600]; t0=None
def mv(x,y): pos[:]=[x,y]; xtest.fake_input(d,X.MotionNotify,x=int(x),y=int(y)); d.flush()
def but(b,dn): xtest.fake_input(d,X.ButtonPress if dn else X.ButtonRelease,b); d.flush()
def mark(dn=0): log.append([time.time()-t0,pos[0],pos[1],dn])
def go(x,y,s):
    x0,y0=pos; n=max(1,int(s*60))
    for i in range(1,n+1): q=i/n; e=q*q*(3-2*q); mv(x0+(x-x0)*e,y0+(y-y0)*e); mark(); time.sleep(1/60)
def click(): mark(); but(1,1); mark(1); time.sleep(.06); but(1,0); mark()
def wait(s):
    for i in range(int(s*30)): mark(); time.sleep(1/30)
def scroll(n,each): 
    for i in range(n): but(5,1); but(5,0); mark(); time.sleep(each)
def shot(name): subprocess.run(['ffmpeg','-loglevel','error','-y','-f','x11grab','-video_size','1280x720','-draw_mouse','0','-i',':78','-frames:v','1',name])
mv(700,430)
def rec(name):
    global t0,ff
    ff=subprocess.Popen(['ffmpeg','-loglevel','error','-y','-f','x11grab','-framerate','30','-video_size','1280x720','-draw_mouse','0','-i',':78','-c:v','libx264','-preset','ultrafast','-qp','12','-pix_fmt','yuv444p',name],stdin=subprocess.PIPE); time.sleep(.5); t0=time.time()-.35
def stop(name): ff.communicate(b'q'); json.dump(log,open(name,'w'))
exec(open(sys.argv[1]).read())
app.terminate(); time.sleep(.5); xv.terminate()
