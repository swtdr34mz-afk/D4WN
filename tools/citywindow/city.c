// night city behind a wet window: HDR layers, bokeh blur, refracting drops. usage: city frames fps outprefix|- 
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 1770
#define H 1546
#define SW 1000
#define SH 880
#define OX 57
#define OY 53
typedef struct{float r,g,b;}V;
static V S[SW*SH],B[SW*SH],M[SW*SH],T[SW*SH],S0[SW*SH],B0[SW*SH],M0[SW*SH];static float mk[SW*SH],nearm[SW*SH];
static unsigned rs=77;static float R(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return (rs&0xffffff)/16777216.f;}
static float cl(float x,float a,float b){return x<a?a:x>b?b:x;}
static float ss(float a,float b,float x){x=cl((x-a)/(b-a),0,1);return x*x*(3-2*x);}
static V mx(V a,V b,float t){V c={a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};return c;}
static float hs(int x,int y){unsigned h=x*374761393u+y*668265263u;h=(h^(h>>13))*1274126177u;return ((h^(h>>16))&0xffff)/65536.f;}
static float vn(float x,float y){int i=floorf(x),j=floorf(y);float u=x-i,v=y-j;u=u*u*(3-2*u);v=v*v*(3-2*v);return (hs(i,j)*(1-u)+hs(i+1,j)*u)*(1-v)+(hs(i,j+1)*(1-u)+hs(i+1,j+1)*u)*v;}
static float fbm(float x,float y){float s=0,a=.5;for(int i=0;i<5;i++){s+=a*vn(x,y);x*=2.03;y*=2.03;a*=.5;}return s;}
static V fogc(float x,float y){float h=y/SH;V top={.0025,.0070,.0105},mid={.020,.036,.040},low={.120,.052,.016};
 V c=mx(top,mid,ss(.0,.62,h));float cx=(x/SW-.47f);c=mx(c,low,ss(.45,1.,h)*expf(-cx*cx*7.f)*.9f);float n=.65f+.8f*fbm(x*.006f,y*.011f+3);c.r*=n;c.g*=n;c.b*=n;return c;}
static void box(int x0,int y0,int x1,int y1,V c,int add){for(int y=y0<0?0:y0;y<y1&&y<SH;y++)for(int x=x0<0?0:x0;x<x1&&x<SW;x++){V*p=&S[y*SW+x];if(add){p->r+=c.r;p->g+=c.g;p->b+=c.b;}else *p=c;}}
static void tower(int x0,int w,int top,int d,float haze){
 float cw=2.f+d*.9f,ch=2.6f+d*1.25f;int warm=R()<.62;float lit=.10f+.22f*R()*R()+ (d<3?.10f:0);float tint=R();int bands=R()<.18;int step=R()<.6?(int)(w*.16f):0;int st=top+(int)(20+60*R());
 for(int y=top<0?0:top;y<SH;y++){int a=x0,b=x0+w;if(y<st){a+=step;b-=step;}
  for(int x=a<0?0:a;x<b&&x<SW;x++){V f=fogc(x,y);float h=haze*(.55f+.65f*(float)y/SH);h=cl(h,0,1);float side=(float)(x-x0)/w;float k=.35f+.25f*side;V body={.0016f*k+.004f*ss(.5,1,(float)y/SH),.0024f*k,.0030f*k};V c=mx(body,f,h);
   S[y*SW+x]=c;if(d>=4)mk[y*SW+x]=0;if(d>=6)nearm[y*SW+x]=0;}}
 V base=warm?(V){1.f,.50f+.12f*tint,.16f+.14f*tint}:(V){.42f+.2f*tint,.86f,.95f};
 int row=0;for(float y=top+ch*1.5f;y<SH;y+=ch,row++){int a=x0+1,b=x0+w-1;if(y<st){a+=step;b-=step;}float fl=R()<.12?2.4f:R()<.3?.2f:1.f;
  if(bands&&row%5==0){V c={base.r*.10f,base.g*.10f,base.b*.10f};box(a,y,b,y+1,c,1);}
  for(float x=a;x+cw<=b;x+=cw){if(R()<lit*fl){float I=.10f+.9f*powf(R(),5.f)*2.6f;I*=(1-haze*.72f)*(.6f+d*.10f);V c={base.r*I,base.g*I,base.b*I};if(R()<.05f)c=(V){.3f*I,.9f*I,1.1f*I};box(x+cw*.15f,y+ch*.2f,x+cw*.85f+.5f,y+ch*.72f+.5f,c,1);}}}
 if(d>=2&&R()<.7){int mxx=x0+w/2+(int)((R()-.5f)*w*.4f);int hh=10+d*8*R();for(int y=top-hh;y<top;y++)if(y>=0&&mxx>=0&&mxx<SW){V f=fogc(mxx,y);S[y*SW+mxx]=mx((V){.001,.0015,.002},f,haze*.7f);}box(mxx-1,top-hh-1,mxx+1,top-hh+1,(V){2.6f,.12f,.06f},1);}
}
static void neon(int x,int y,int w,int len,V c,float I){for(int j=0;j<len;j++){int cell=w+7,k=j/cell,in=j%cell;if(in>=w)continue;for(int i=0;i<w;i++){float on=hs(x*7+k,3)>.24f?(hs(x*7+i/3,k*31+in/3)>.42f?1.35f*(.45f+.9f*hs(k,x)):.10f):.02f;int px=x+i,py=y+j;if(px<0||px>=SW||py<0||py>=SH)continue;V*p=&S[py*SW+px];p->r+=c.r*I*on;p->g+=c.g*I*on;p->b+=c.b*I*on;}}
 for(int j=-40;j<len+40;j++)for(int i=-40;i<w+40;i++){int px=x+i,py=y+j;if(px<0||px>=SW||py<0||py>=SH)continue;float dx=i<0?-i:i>=w?i-w+1:0,dy=j<0?-j:j>=len?j-len+1:0;float g=.030f*I*expf(-(dx*dx+dy*dy)/260.f);V*p=&S[py*SW+px];p->r+=c.r*g;p->g+=c.g*g;p->b+=c.b*g;}}
static void disc(V*src,V*dst,float rad){int n=0;int ox[4000],oy[4000];float wt[4000],sw=0;int r=ceilf(rad);for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){float d=sqrtf(x*x+y*y);if(d>rad+.5f)continue;float w=cl(rad+.5f-d,0,1)*(.75f+.45f*d/rad);ox[n]=x;oy[n]=y;wt[n]=w;sw+=w;n++;}
 memset(dst,0,sizeof(V)*SW*SH);for(int k=0;k<n;k++){float w=wt[k]/sw;for(int y=0;y<SH;y++){int yy=cl(y+oy[k],0,SH-1);for(int x=0;x<SW;x++){int xx=x+ox[k];xx=xx<0?0:xx>=SW?SW-1:xx;V*a=&src[yy*SW+xx],*b=&dst[y*SW+x];b->r+=a->r*w;b->g+=a->g*w;b->b+=a->b*w;}}}}
static void lamp(V*im,float x,float y,float rad,V c,float I,float*mask){int r=ceilf(rad)+1;for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){int px=(int)x+i,py=(int)y+j;if(px<0||px>=SW||py<0||py>=SH)continue;float dx=px-x,dy=py-y,d=sqrtf(dx*dx+dy*dy);float a=cl(rad+.5f-d,0,1)*(.7f+.5f*d/rad)*I;if(mask)a*=mask[py*SW+px];V*p=&im[py*SW+px];p->r+=c.r*a;p->g+=c.g*a;p->b+=c.b*a;}}
static void glow(V*im,float x,float y,float rad,V c,float I,float*mask){int r=rad*2.6f;for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){int px=(int)x+i,py=(int)y+j;if(px<0||px>=SW||py<0||py>=SH)continue;float a=(expf(-(i*i+j*j)/(rad*rad))-.0012f)*I*mask[py*SW+px];if(a<0)a=0;V*p=&im[py*SW+px];p->r+=c.r*a;p->g+=c.g*a;p->b+=c.b*a;}}
static inline V smp(V*im,float x,float y){x=cl(x,0,SW-1.01f);y=cl(y,0,SH-1.01f);int i=x,j=y;float u=x-i,v=y-j;V*a=&im[j*SW+i];return mx(mx(a[0],a[1],u),mx(a[SW],a[SW+1],u),v);}
typedef struct{float x,y,r,vy,p,q,hold,tr;int run;}D;static D d[6000];static int nd=0;static float wipe[(W/2+1)*(H/2+1)];static V F[W*H];
static void addd(float x,float y,float r,int run){if(nd<6000){D e={x,y,r,0,R()*6.28f,R()*6.28f,R()*3,0,run};d[nd++]=e;}}
typedef struct{float x0,y0,x1,y1,sp,ph,sz;int white;int deep;}C;
int main(int ac,char**av){int N=atoi(av[1]);float fps=atof(av[2]);
 for(int i=0;i<SW*SH;i++){mk[i]=nearm[i]=1;S[i]=fogc(i%SW,i/SW);}
 for(int L=0;L<7;L++){float haze=(float[]){.93,.84,.72,.56,.38,.20,.07}[L];int x=-30;while(x<SW+20){int w=(int)((16+L*9)*(.7f+1.0f*R()));float c=fabsf((x+w*.5f)/SW-.47f);float hgt=(L<3?.16f+.30f*R()+.12f*(R()<.12f):.10f+.24f*R()+.85f*ss(.12,.5,c)*(L<6?.75f:1.f)*(.65f+.5f*R()));
   int gap=(L>=4&&c<(L-3)*.075f);if(!gap){int top=(int)(SH*(.70f-hgt*.92f)+ (L<3?0:L*14));tower(x,w,top,L,haze);}x+=w+(R()<.4?(int)(R()*(6+L*5)):0);}
  for(int i=0;i<SW*SH;i++){int X=i%SW,Y=i/SW;float a=.10f*ss(.35,1.,(float)Y/SH)*(6-L)/6.f;S[i]=mx(S[i],fogc(X,Y),a);}
  if(L==3){neon(405,330,5,120,(V){1.f,.20f,.06f},2.6f);neon(585,300,5,96,(V){.12f,.80f,1.f},2.0f);neon(520,430,4,70,(V){1.f,.46f,.10f},2.6f);}
  if(L==4){neon(318,300,8,190,(V){1.f,.42f,.09f},2.6f);neon(676,250,8,170,(V){1.f,.12f,.08f},2.6f);neon(742,420,7,120,(V){.10f,.72f,.95f},1.9f);}
  if(L==5){neon(200,390,10,200,(V){.10f,.75f,1.f},1.8f);neon(842,330,11,230,(V){1.f,.40f,.08f},2.3f);}
  if(L==6){neon(70,250,13,260,(V){1.f,.13f,.10f},2.0f);}}
 // big screens on the towers
 {int bx[3]={760,250,470},by[3]={470,520,395},bw[3]={58,44,30},bh[3]={92,60,52};V bc[3]={{1.f,.34f,.16f},{.10f,.55f,.70f},{.95f,.30f,.30f}};
  for(int q=0;q<3;q++)for(int j=0;j<bh[q];j++)for(int i=0;i<bw[q];i++){float n=fbm(i*.07f+q*9,j*.05f+q*5);float I=(.10f+1.1f*ss(.38f,.75f,n))*(j%4==3?.5f:1.f);V*p=&S[(by[q]+j)*SW+bx[q]+i];p->r=p->r*.3f+bc[q].r*I;p->g=p->g*.3f+bc[q].g*I;p->b=p->b*.3f+bc[q].b*I;}}
 // the street far below: rows of lights converging
 for(int k=0;k<900;k++){float t=powf(R(),1.6f);float y=SH*(.70f+.30f*t);float x=SW*.47f+(R()-.5f)*(20+260*t);int px=x,py=y;if(px<1||px>=SW-2||py>=SH-2)continue;if(nearm[py*SW+px]<.5f)continue;float I=.5f+2.f*R()*R();V c=R()<.6?(V){1.f*I,.45f*I,.12f*I}:R()<.6?(V){1.f*I,.10f*I,.04f*I}:(V){.7f*I,.85f*I,.9f*I};box(px,py,px+1+(int)(t*2),py+1+(int)(t*1.6),c,1);}
 disc(S,B0,6.0f);disc(S,M0,2.6f);memcpy(S0,S,sizeof S);disc(S0,T,1.2f);memcpy(S0,T,sizeof S);
 // bloom: wide soft halo in the wet air
 disc(B0,T,24);for(int i=0;i<SW*SH;i++){B0[i].r=B0[i].r*.86f+T[i].r*.30f;B0[i].g=B0[i].g*.86f+T[i].g*.30f;B0[i].b=B0[i].b*.86f+T[i].b*.30f;M0[i].r+=T[i].r*.2f;M0[i].g+=T[i].g*.2f;M0[i].b+=T[i].b*.2f;}
 for(int pass=0;pass<2;pass++)for(int m=0;m<2;m++){float*a=m?nearm:mk;static float q[SW*SH];for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=a[y*SW+(int)cl(x+k,0,SW-1)];q[y*SW+x]=v/13;}for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=q[(int)cl(y+k,0,SH-1)*SW+x];a[y*SW+x]=v/13;}}
 C cars[64];int nc=0;for(int i=0;i<34;i++){C c;int lane=i%5;float s=(i*7%10)/10.f;c.ph=R();c.deep=lane<3;
   if(lane==0){c=(C){-40,330,SW+40,250,.026f,R(),2.2f,1,1};}else if(lane==1){c=(C){SW+40,285,-40,372,.022f,R(),2.4f,0,1};}
   else if(lane==2){c=(C){470,560,452,-30,.030f,R(),2.f,i&8?1:0,1};}else if(lane==3){c=(C){-60,520,SW+60,395,.040f,R(),4.2f,1,0};}else c=(C){SW+60,470,-60,600,.036f,R(),4.6f,0,0};
   c.ph=(float)i/34.f*3.7f+R()*.12f;c.y0+=(R()-.5f)*14;c.y1+=(R()-.5f)*14;c.sp*=.9f+.25f*R();cars[nc++]=c;}
 for(int i=0;i<2300;i++){float u=R();addd(R()*W,R()*H,1.1f+2.6f*u*u*u+ (R()<.10f?2.f+4.f*R():0),0);}
 for(int i=0;i<210;i++)addd(R()*W,R()*H,6+9*R()*R(),0);
 for(int i=0;i<30;i++)addd(R()*W,R()*H*1.0f-60,10+6*R(),1);
 int warm=(int)(7*fps);unsigned char*out=malloc(W*H*3);
 for(int f=-warm;f<N;f++){float t=f/fps,dt=1/fps;
  for(int i=0;i<(W/2+1)*(H/2+1);i++)wipe[i]*=1-.10f*dt;
  int n0=nd;for(int i=0;i<n0;i++){D*a=&d[i];if(!a->run)continue;a->hold-=dt;float want=0;if(a->hold<0){want=(26+13*(a->r-8))*(1.f+.8f*sinf(t*2.1f+a->p));if(want<8)want=8;if(R()<.35f*dt)a->hold=.4f+2.2f*R();}
    a->vy+=(want-a->vy)*(1-expf(-dt*3.5f));float dy=a->vy*dt;a->y+=dy;a->x+=sinf(a->y*.021f+a->p)*dy*.10f+sinf(a->y*.0067f+a->q)*dy*.13f;a->tr+=dy;
    if(dy>.05f){int cx=a->x/2,cy=(a->y-a->r*.3f)/2,rr=(int)(a->r*.42f)+1;for(int j=-rr;j<=rr;j++)for(int k=-rr;k<=rr;k++){int X=cx+k,Y=cy+j;if(X<0||Y<0||X>=W/2||Y>=H/2)continue;float q=1-(float)(j*j+k*k)/(rr*rr);if(q>0){float*w=&wipe[Y*(W/2+1)+X];q=cl(q*2,0,1);if(q>*w)*w=q;}}
      for(int k=0;k<n0;k++)if(k!=i&&!d[k].run&&d[k].r>0&&fabsf(d[k].x-a->x)<a->r&&fabsf(d[k].y-a->y)<a->r*1.2f){a->r=cl(sqrtf(a->r*a->r+d[k].r*d[k].r*.10f),0,15);d[k].r=0;}}
    if(a->tr>16+34*hs((int)a->y,i)){a->tr=0;addd(a->x+(R()-.5f)*4,a->y-a->r*1.7f,1.2f+a->r*.20f*R(),0);a->r=a->r*.992f;}
    if(a->y>H+30){a->y=-20-120*R();a->x=R()*W;a->r=9+5*R();a->vy=0;a->hold=R()*2;}}
  int m=0;for(int i=0;i<nd;i++)if(d[i].r>.3f)d[m++]=d[i];nd=m;while(nd<2500)addd(R()*W,R()*H,1.f+2.2f*R()*R(),0);
  if(f<0)continue;
  memcpy(B,B0,sizeof B);memcpy(M,M0,sizeof M);memcpy(S,S0,sizeof S);
  float fl=(sinf(t*31)*sinf(t*13.7f)>.55f&&fmodf(t,6.5f)<.8f)?-.75f:0;
  if(fl<0)for(int y=230;y<440;y++)for(int x=655;x<706;x++){float k=1+fl*ss(655,672,x)*(1-ss(690,706,x))*ss(230,250,y)*(1-ss(420,440,y));V*q=&B[y*SW+x];q->r*=k;q->g*=k;q->b*=k;q=&M[y*SW+x];q->r*=k;q->g*=k;q->b*=k;q=&S[y*SW+x];q->r*=k;q->g*=k;q->b*=k;}
  for(int i=0;i<nc;i++){C*c=&cars[i];float u=fmodf(c->ph+t*c->sp,1.f);float x=c->x0+(c->x1-c->x0)*u,y=c->y0+(c->y1-c->y0)*u+2.5f*sinf(t*.7f+i);float z=c->sz;int far=c->deep;float*mm=far?mk:nearm;V hd={.95f,.90f,.74f},tl={1.f,.09f,.035f};V col=c->white?hd:tl;float I=far?.26f:.34f;float rad=far?4.6f:7.4f;float gap=far?2.6f:7.f;
    for(int s=-1;s<=1;s+=2){lamp(B,x+s*gap,y,rad,col,I,mm);lamp(M,x+s*gap,y,rad*.45f,col,I*3,mm);lamp(S,x+s*gap,y,1.4f,col,I*12,mm);}
    glow(B,x,y,far?15:30,col,far?.05f:.085f,mm);
    if(!far){float bl=fmodf(t*1.1f+i*.37f,1.f)<.12f?1.f:0;lamp(B,x,y-5,6,(V){.3f,.7f,1.f},.35f*bl,mm);}}
  #pragma omp parallel for
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){float sx=OX+x*.5f,sy=OY+y*.5f;float w=wipe[(y/2)*(W/2+1)+x/2];V b=smp(B,sx,sy);if(w>.01f)b=mx(b,smp(M,sx,sy),w*.8f);float hz=(1-w)*.0035f;b.r=b.r*.95f+hz*.8f;b.g=b.g*.95f+hz*1.1f;b.b=b.b*.95f+hz*1.25f;F[y*W+x]=b;}
  for(int i=0;i<nd;i++){D*a=&d[i];float r=a->r,ry=r*(a->run?1.35f:1.12f);int R0=ceilf(ry*1.3f)+1;for(int j=-R0;j<=R0;j++){int Y=(int)a->y+j;if(Y<0||Y>=H)continue;for(int k=-R0;k<=R0;k++){int X=(int)a->x+k;if(X<0||X>=W)continue;
     float u=(X-a->x)/r,v=(Y-a->y)/ry;if(a->run)u*=1+.38f*cl(-v,0,1);float an=atan2f(v,u),irr=1+(r>3?.09f*sinf(2*an+a->p)+.06f*sinf(3*an+a->q):0);float q=sqrtf(u*u+v*v)/irr;if(q>1.1f)continue;float al=cl((1-q)*r+.5f,0,1);if(al<=0)continue;
     float bend=q*q*.6f+.4f;V c=smp(S,OX+a->x*.5f-u*bend*120,OY+a->y*.5f-v*bend*150);V c2=smp(M,OX+a->x*.5f-u*bend*120,OY+a->y*.5f-v*bend*150);c=mx(c,c2,.9f);c=mx(c,smp(B,OX+a->x*.5f-u*bend*120,OY+a->y*.5f-v*bend*150),r<5?.45f:.12f);
     float rim=ss(.60,1.,q);float k1=1.75f*(1-.72f*rim);c.r*=k1;c.g*=k1;c.b*=k1;float low=cl(v,0,1)*rim*(1-ss(.92,1.,q))*1.6f;V av=smp(B,OX+a->x*.5f,OY+a->y*.5f-40);c.r+=av.r*low;c.g+=av.g*low;c.b+=av.b*low;
     if(r>3.2f){float hx=u+.34f,hy=v+.46f;float sp=expf(-(hx*hx+hy*hy*1.6f)*26)*.16f;c.r+=sp*.8f;c.g+=sp*.95f;c.b+=sp;}
     V*p=&F[Y*W+X];*p=mx(*p,c,al*(r<2?.7f:.96f));}}}
  #pragma omp parallel for
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){V c=F[y*W+x];float ex=1.65f;float e=ss(0,90,x)*ss(0,90,W-1-x);ex*=.55f+.45f*e;ex*=1-.25f*ss(.75,1.,(float)y/H);float n=(hs(x+f*131,y+f*57)-.5f)*1.6f;float v[3]={c.r,c.g,c.b};for(int k=0;k<3;k++){float q=1-expf(-cl(v[k]-.0045f,0,99)*ex);q=powf(q,1/2.2f);q=q*(.62f+.38f*ss(0,.55f,q));q=q*255*.86f+(float[]){4,7,10}[k]*(1-q)+n;out[(y*W+x)*3+k]=cl(q,0,255);}}
  fwrite(out,1,W*H*3,stdout);
 }}
