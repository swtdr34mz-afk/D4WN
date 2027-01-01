def up(n):
    for i in range(n): but(4,1); but(4,0); time.sleep(.01)
t0=time.time()
scroll(40,.12); time.sleep(2); up(60); time.sleep(.5)
go(890,44,.1); click(); time.sleep(2); shot('a1.png'); go(600,44,.1); go(498,44,.1); click(); go(700,430,.1); time.sleep(1)
log.clear(); rec('/tmp/pt/p.mkv')
M={}
def m(n): M[n]=round(time.time()-t0,3)
m('scroll'); wait(.15); scroll(34,.07); wait(.3)
go(890,44,.4); click(); m('tools'); wait(.3); go(1136,186,.4); m('install'); click(); wait(6); m('installed')
go(400,44,.3); click(); go(200,115,.25); click(); wait(.5); m('list'); go(1164,44,.5); m('update'); click(); wait(9); m('end')
stop('/tmp/pt/p.json'); json.dump(M,open('/tmp/pt/m.json','w')); print(M); shot('a9.png')
