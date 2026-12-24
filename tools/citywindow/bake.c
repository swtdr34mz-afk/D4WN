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
#define MAXL 700
typedef struct{int x0,y0,x1,y1,stamp,type,id,vert;V*p;}Lay;static Lay ly[MAXL];static int nl=0,cur=-1,clockn=0;static int cov[SW*SH];
static int layer(int type,int x0,int y0,int x1,int y1,int id){if(nl>=MAXL)return -1;if(x0<0)x0=0;if(y0<0)y0=0;if(x1>SW)x1=SW;if(y1>SH)y1=SH;if(x1-x0<4||y1-y0<4)return -1;Lay*l=&ly[nl];l->x0=x0;l->y0=y0;l->x1=x1;l->y1=y1;l->type=type;l->id=id;l->stamp=++clockn;l->p=calloc((x1-x0)*(y1-y0),sizeof(V));return nl++;}
static inline void put(int x,int y,V c){V*p=&S[y*SW+x];p->r+=c.r;p->g+=c.g;p->b+=c.b;if(cur>=0){Lay*l=&ly[cur];if(x>=l->x0&&x<l->x1&&y>=l->y0&&y<l->y1){V*q=&l->p[(y-l->y0)*(l->x1-l->x0)+x-l->x0];q->r+=c.r;q->g+=c.g;q->b+=c.b;}}}
static unsigned rs=77;static float R(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return (rs&0xffffff)/16777216.f;}
static float cl(float x,float a,float b){return x<a?a:x>b?b:x;}
static float ss(float a,float b,float x){x=cl((x-a)/(b-a),0,1);return x*x*(3-2*x);}
static V mx(V a,V b,float t){V c={a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};return c;}
static float hs(int x,int y){unsigned h=x*374761393u+y*668265263u;h=(h^(h>>13))*1274126177u;return ((h^(h>>16))&0xffff)/65536.f;}
static float vn(float x,float y){int i=floorf(x),j=floorf(y);float u=x-i,v=y-j;u=u*u*(3-2*u);v=v*v*(3-2*v);return (hs(i,j)*(1-u)+hs(i+1,j)*u)*(1-v)+(hs(i,j+1)*(1-u)+hs(i+1,j+1)*u)*v;}
static float fbm(float x,float y){float s=0,a=.5;for(int i=0;i<5;i++){s+=a*vn(x,y);x*=2.03;y*=2.03;a*=.5;}return s;}
static V fogc(float x,float y){float h=y/SH;V top={.0026,.0045,.0090},mid={.019,.023,.035},low={.070,.030,.026};
 V c=mx(top,mid,ss(.0,.60,h));float cx=(x/SW-.50f);c=mx(c,low,ss(.40,1.,h)*expf(-cx*cx*5.f)*.85f);V mg={.075,.016,.060};float qx=(x/SW-.16f);c=mx(c,mg,ss(.2,.8,h)*expf(-qx*qx*22.f)*.55f);V tl={.012,.070,.078};qx=(x/SW-.86f);c=mx(c,tl,ss(.15,.75,h)*expf(-qx*qx*20.f)*.55f);
 float n=.55f+1.0f*fbm(x*.006f,y*.012f+3);c.r*=n;c.g*=n;c.b*=n;return c;}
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
typedef struct{int w,h;unsigned char*p;}Sp;static Sp sp[64];static int nsp;
static void pix(int x,int y,V c,float I){if(x<0||y<0||x>=SW||y>=SH)return;put(x,y,(V){c.r*I,c.g*I,c.b*I});}
/* half width of a structure at height t (0 top .. 1 street) */
static float prof(int kind,float t,int seed){switch(kind){
 case 0:return .34f+.66f*powf(t,1.25f);                                                  /* pyramid */
 case 1:{float s=floorf(t*7)/7;return .42f+.58f*s;}                                     /* ziggurat */
 case 2:return .62f+.38f*powf(fabsf(2*t-1),2.2f);                                       /* waisted, like a cooling tower */
 case 3:return t<.16f?.95f:t<.22f?.55f:t<.55f?.66f:t<.60f?.98f:.74f;                    /* slabs stacked on a stem */
 case 4:return t<.10f?.18f+3.2f*t:.50f+.30f*ss(.10f,.13f,t)+.12f*(hs((int)(t*13),seed)-.5f); /* needle on a block with modules */
 default:return .86f+.14f*(hs((int)(t*17),seed)>.5f);}}                                 /* wall with bays */
static void mega(int kind,int cx,int hw,int top,int d,float haze,int seed){
 V seam=R()<.45f?(V){.10f,.85f,1.f}:R()<.5f?(V){1.f,.30f,.10f}:(V){1.f,.13f,.42f};V win=R()<.5f?(V){1.f,.56f,.22f}:(V){.45f,.85f,1.f};
 int hgt=SH-top;float ch=3.f+d*1.1f;
 for(int y=top<0?0:top;y<SH;y++){float t=(float)(y-top)/hgt;float w=hw*prof(kind,t,seed);int a=cx-w,b=cx+w;
  for(int x=a<0?0:a;x<b&&x<SW;x++){V f=fogc(x,y);float h=cl(haze*(.5f+.7f*(float)y/SH),0,1);float u=(x-cx)/w;float k=.25f+.45f*ss(-.2f,1,u);float rib=((int)((u*.5f+.5f)*(10+d*3)))&1?1.f:.72f;V body={.0022f*k*rib+.006f*ss(.6,1,(float)y/SH),.0027f*k*rib,.0042f*k*rib};S[y*SW+x]=mx(body,f,h);cov[y*SW+x]=++clockn;if(d>=4)mk[y*SW+x]=0;if(d>=6)nearm[y*SW+x]=0;}
  /* light runs along the edges and in seams, not in windows */
  float fr=(1-haze*.75f);if(d>1){float br=hs(y/23,seed);if(br>.72f)pix(b,y,seam,.30f*fr);if(br<.16f)pix(a,y,seam,.22f*fr);if((kind==0||kind==2)&&hs(y/41,seed+3)>.35f)pix(cx+(int)(w*.33f),y,seam,.50f*fr);}
  {int gx=2+(d>2)+(d>4),gy=3+(d>1)+(d>3);if((y-top)%gy==0)for(int x=a+2;x<b-2;x+=gx){float cl0=fbm(x*.035f+seed*3.1f,y*.022f+seed);float on=hs(x*3+seed,y*5);if(on>1.f-.75f*ss(.42f,.68f,cl0)){float I=.16f+3.2f*powf(hs(x+9,y+seed),6);I*=fr*(.55f+d*.13f);V c=hs(x/9+seed,y/14)>.80f?seam:hs(x/22,y/30+seed)>.3f?win:(V){1.f,.62f,.30f};pix(x,y,c,I);if(d>3)pix(x+1,y,c,I*.8f);if(d>4)pix(x,y+1,c,I*.6f);}}}
  /* thin decks of light, broken */
  int row=(int)((y-top)/ch);if(((y-top)-(int)(row*ch))==0){float on=hs(row,seed);if(on>.62f){float I=(on>.95f?.8f:.12f)*fr;for(int x=a+3;x<b-3;x++){float br=hs(x/(3+d),row*17+seed);if(br>.55f)pix(x,y,win,I*(.4f+1.6f*powf(hs(x/2,row+seed),3)));}}}}
 if(d>=1)for(int k=0;k<(d<3?4:9);k++){float t=.06f+.60f*R();int y=top+t*hgt;float w=hw*prof(kind,t,seed);int x=cx+(R()*1.7f-.85f)*w;int rw=1+(d>1)+(d>3)+(int)(R()*2),rh=1+(d>2)+(d>4);if(y<20||y>SH-30)continue;cur=layer(1,x-26,y-26,x+rw+26,y+rh+26,nl);V c=R()<.7f?win:R()<.5f?(V){1.f,.75f,.45f}:(V){.55f,.8f,1.f};float I=(1.1f+2.6f*R())*(1-haze*.7f);for(int j=0;j<rh;j++)for(int i=0;i<rw;i++)pix(x+i,y+j,c,I);cur=-1;}
 /* a crown: ring of light, mast, a red eye */
 {int w=hw*prof(kind,.0f,seed);for(int i=-w;i<=w;i++){if(hs((cx+i)/7,seed)>.45f)pix(cx+i,top+1,seam,.55f*(1-haze*.6f));}
  int mh=20+d*14*R();for(int y=top-mh;y<top;y++){V f=y>0?fogc(cx,y):(V){0,0,0};if(y>=0&&cx>=0&&cx<SW)S[y*SW+cx]=mx((V){.001,.001,.002},f,haze*.7f);}cur=layer(2,cx-26,top-mh-26,cx+28,top-mh+29,nl);for(int k=0;k<3;k++)pix(cx+(k%2),top-mh+k,(V){1,.05f,.04f},5);cur=-1;}
}
static void bridge(int x0,int x1,int y,int th,int d,float haze){for(int x=x0;x<x1;x++)for(int j=0;j<th;j++){int yy=y+j+(int)(4*sinf((float)(x-x0)/(x1-x0)*3.14f));if(x<0||x>=SW||yy<0||yy>=SH)continue;V f=fogc(x,yy);S[yy*SW+x]=mx((V){.0016,.002,.003},f,haze);cov[yy*SW+x]=++clockn;if(d>=4)mk[yy*SW+x]=0;if(j==0)pix(x,yy,(V){.2f,.8f,1.f},.22f);if(j==th-1&&hs(x/3,y)>.6f)pix(x,yy,(V){1.f,.5f,.2f},.7f);}}
/* a banner: type in light, a frame, a glow in the air */
static void banner(int id,float x,float y,float sc,V c,float I,float skew){Sp*q=&sp[id%nsp];int w=q->w*sc,h=q->h*sc;int L0=layer(sc>.5f?3:4,x-46,y-46,x+w+46,y+h+46,id);cur=L0;int cellw=w>h?h:w,ncell=(w>h?w:h)/(cellw>0?cellw:1),flaky=(sc>.5f&&ncell>1&&R()<.62f)?(int)(R()*ncell*.999f):-1,L1=-1;if(flaky>=0)L1=w>h?layer(5,x+flaky*cellw-10,y-14,x+(flaky+1)*cellw+10,y+h+14,L0):layer(5,x-14,y+flaky*cellw-10,x+w+14,y+(flaky+1)*cellw+10,L0);for(int j=0;j<h;j++)for(int i=0;i<w;i++){float u=(i+.5f)/sc,v=(j+.5f)/sc;int a=cl(u,0,q->w-1),b=cl(v,0,q->h-1);float s0=0;int n=0;for(int m=-1;m<=1;m++)for(int k=-1;k<=1;k++){int aa=cl(a+k/sc*.4f,0,q->w-1),bb=cl(b+m/sc*.4f,0,q->h-1);s0+=q->p[bb*q->w+aa];n++;}s0/=n*255.f;float led=(j%3==2)?.72f:1.f;float dirt=.45f+.75f*fbm((x+i)*.05f,(y+j)*.06f);int cell=(w>h?i:j)/cellw;float dead=hs(cell+id*5,(int)x)>.90f?.16f:1.f;{float J=.62f*I*s0*s0*led*dirt*dead;pix(x+i,y+j,c,J);int cc=(w>h?i:j)/cellw;if(L1>=0&&cc==flaky){Lay*l=&ly[L1];int px=(int)(x+i)-l->x0,py=(int)(y+j)-l->y0;if(px>=0&&py>=0&&px<l->x1-l->x0&&py<l->y1-l->y0){V*z=&l->p[py*(l->x1-l->x0)+px];z->r+=c.r*J;z->g+=c.g*J;z->b+=c.b*J;}}}}
 for(int j=-34;j<h+34;j++)for(int i=-34;i<w+34;i++){float dx=i<0?-i:i>=w?i-w+1:0,dy=j<0?-j:j>=h?j-h+1:0;pix(x+i,y+j,c,.015f*I*expf(-(dx*dx+dy*dy)/300.f));}cur=-1;}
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
 {FILE*q=fopen("sprites.bin","rb");fread(&nsp,4,1,q);for(int i=0;i<nsp;i++){fread(&sp[i].w,4,1,q);fread(&sp[i].h,4,1,q);sp[i].p=malloc(sp[i].w*sp[i].h);fread(sp[i].p,1,sp[i].w*sp[i].h,q);}fclose(q);}
 /* the ring that hangs over the city */
 for(int k=0;k<9000;k++){float a=k/9000.f*6.2832f;float x=610+430*cosf(a),y=96+58*sinf(a)-.10f*(x-610);float I=(sinf(a)>0?.085f:.035f)*(hs(k/40,5)>.25f?1:.25f);pix(x,y,(V){.35f,.75f,1.f},I*.5f);pix(x,y+1,(V){.35f,.75f,1.f},I*.25f);if(k%360==0)pix(x,y,(V){1,.2f,.1f},6);}
 V red={1.f,.085f,.070f},amb={1.f,.42f,.09f},cy={.08f,.80f,1.f},mag={1.f,.09f,.46f},wh={.85f,.95f,1.f},jade={.10f,1.f,.55f};
 { /* far to near: d, haze */
  float hz[7]={.93f,.86f,.74f,.58f,.40f,.20f,.06f};
  for(int x=-20,i=0;x<SW+40;x+=42+R()*46,i++)mega((int)(R()*6),x,14+22*R(),SH*(.38f+.20f*R()),0,hz[0],i);
  mega(0,470,120,250,1,hz[1],3);mega(2,600,60,225,1,hz[1],4);
  for(int x=-10,i=0;x<SW+40;x+=74+R()*70,i++)if(fabsf(x-505)>130)mega((int)(R()*6),x,22+26*R(),SH*(.27f+.22f*R()),1,hz[1],20+i);
  banner(10,440,330,.72f,red,1.5f,0);
  int cx2[]={120,268,352,668,762,905},k2[]={2,4,1,3,2,0},t2[]={150,215,320,300,130,240},w2[]={46,34,40,40,44,70};for(int i=0;i<6;i++)mega(k2[i],cx2[i],w2[i],t2[i],2,hz[2],40+i);
  mega(1,436,48,392,2,hz[2],47);mega(5,520,34,352,2,hz[2],48);
  bridge(268,352,430,5,2,hz[2]);bridge(668,762,372,5,2,hz[2]);
  banner(0,252,300,.62f,cy,1.7f,0);banner(13,655,392,.62f,amb,1.7f,0);banner(15,712,250,.5f,mag,1.4f,.0f);
  int cx3[]={48,205,330,700,820,965},k3[]={3,0,5,4,1,2},t3[]={60,330,470,410,205,110},w3[]={58,62,42,46,58,54};for(int i=0;i<6;i++)mega(k3[i],cx3[i],w3[i],t3[i],3,hz[3],60+i);
  mega(3,432,50,520,3,hz[3],67);
  bridge(100,190,505,7,3,hz[3]);bridge(745,800,480,7,3,hz[3]);
  banner(1,182,372,.86f,red,1.9f,0);banner(4,316,505,.60f,jade,1.0f,0);banner(4,690,455,.80f,cy,1.6f,0);banner(6,800,262,.92f,amb,1.8f,0);banner(14,40,170,.80f,mag,1.6f,0);banner(14,948,190,.92f,cy,1.4f,0);
  int cx4[]={-4,128,890,1004},k4[]={5,3,4,5},t4[]={-40,455,400,-40},w4[]={78,58,60,72};for(int i=0;i<4;i++)mega(k4[i],cx4[i],w4[i],t4[i],4,hz[4],80+i);
  mega(5,612,92,330,4,hz[4],85);
  for(int y=360;y<664;y++)for(int x=544;x<680;x++){int e=(x<547||x>=677||y<363||y>=661);float led=((x&1)?.8f:1.f)*((y%3)==2?.6f:1.f);S[y*SW+x]=e?(V){.010f,.05f,.06f}:(V){.0022f*led,.0085f*led,.0115f*led};cov[y*SW+x]=++clockn;}
  for(int j=-70;j<374;j++)for(int i2=-70;i2<206;i2++){float dx=i2<0?-i2:i2>=136?i2-135:0,dy=j<0?-j:j>=304?j-303:0;if(dx+dy>0)pix(544+i2,360+j,(V){.08f,.62f,.80f},.020f*expf(-(dx*dx+dy*dy)/900.f));}
  mega(1,452,64,600,4,hz[4],86);mega(4,730,46,560,4,hz[4],87);
  bridge(150,400,628,9,4,hz[4]);bridge(700,860,668,9,4,hz[4]);
  banner(2,96,470,1.05f,amb,2.0f,0);banner(9,868,430,1.05f,red,2.1f,0);banner(8,22,360,1.10f,cy,1.5f,0);banner(12,948,470,1.15f,mag,1.6f,0);banner(16,190,596,.70f,amb,1.5f,0);banner(17,716,700,.66f,cy,1.5f,0);banner(6,424,655,.8f,mag,1.6f,0);banner(5,372,560,.55f,mag,1.6f,0);{for(int k=0;k<46;k++){float x=30+R()*940,y=360+R()*330;V c=(V[]){red,amb,cy,mag,amb,red}[(int)(R()*5.99f)];if(x>505&&x<700)continue;banner((int)(R()*14.9f),x,y,.20f+.22f*R(),c,1.1f+.9f*R(),0);}}
  mega(0,560,84,742,5,hz[5],92);mega(3,214,54,640,5,hz[5],90);mega(1,800,62,650,5,hz[5],91);mega(5,360,58,720,5,hz[5],93);mega(4,664,50,730,5,hz[5],94);banner(11,344,772,.8f,amb,1.6f,0);banner(5,204,690,1.1f,red,1.7f,0);banner(10,790,700,1.2f,jade,1.1f,0);
 }
 disc(S,B0,3.3f);disc(S,M0,1.7f);memcpy(S0,S,sizeof S);disc(S0,T,1.2f);memcpy(S0,T,sizeof S);
 // bloom: wide soft halo in the wet air
 disc(B0,T,20);for(int i=0;i<SW*SH;i++){B0[i].r=B0[i].r*.86f+T[i].r*.30f;B0[i].g=B0[i].g*.86f+T[i].g*.30f;B0[i].b=B0[i].b*.86f+T[i].b*.30f;M0[i].r+=T[i].r*.2f;M0[i].g+=T[i].g*.2f;M0[i].b+=T[i].b*.2f;}
 for(int pass=0;pass<2;pass++)for(int m=0;m<2;m++){float*a=m?nearm:mk;static float q[SW*SH];for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=a[y*SW+(int)cl(x+k,0,SW-1)];q[y*SW+x]=v/13;}for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=q[(int)cl(y+k,0,SH-1)*SW+x];a[y*SW+x]=v/13;}}
 for(int i=0;i<2300;i++){float u=R();addd(R()*W,R()*H,1.1f+2.6f*u*u*u+ (R()<.10f?2.f+4.f*R():0),0);}
 for(int i=0;i<210;i++)addd(R()*W,R()*H,6+9*R()*R(),0);

 FILE*fo;static float cover[W*H];static unsigned char o8[W*H*3];
 #define GRADE(c,x,y,o){float ex=1.95f;float v3[3]={(c).r,(c).g,(c).b};float n=(hs((x)+131,(y)+57)-.5f)*1.2f;for(int k=0;k<3;k++){float q=1-expf(-cl(v3[k]-.0045f,0,99)*ex);q=powf(q,1/2.2f);q=q*(.62f+.38f*ss(0,.55f,q));q=q*255*.90f+(float[]){4,7,10}[k]*(1-q)+n;(o)[k]=cl(q,0,255);}}
 /* the wiped glass: sharper, no drops */
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){V c=smp(M0,OX+x*.5f,OY+y*.5f);GRADE(c,x,y,&o8[(y*W+x)*3]);}
 fo=fopen("wiped.raw","wb");fwrite(o8,1,W*H*3,fo);fclose(fo);
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){V b=smp(B0,OX+x*.5f,OY+y*.5f);b.r=b.r*.95f+.0028f;b.g=b.g*.95f+.0038f;b.b=b.b*.95f+.0044f;F[y*W+x]=b;}
 for(int i=0;i<nd;i++){D*a=&d[i];float r=a->r,ry=r*1.12f;int R0=ceilf(ry*1.3f)+1;for(int j=-R0;j<=R0;j++){int Y=(int)a->y+j;if(Y<0||Y>=H)continue;for(int k=-R0;k<=R0;k++){int X=(int)a->x+k;if(X<0||X>=W)continue;
   float u=(X-a->x)/r,v=(Y-a->y)/ry;float an=atan2f(v,u),irr=1+(r>3?.09f*sinf(2*an+a->p)+.06f*sinf(3*an+a->q):0);float q=sqrtf(u*u+v*v)/irr;if(q>1.1f)continue;float al=cl((1-q)*r+.5f,0,1);if(al<=0)continue;
   float bend=q*q*.6f+.4f;V c=smp(M0,OX+a->x*.5f-u*bend*120,OY+a->y*.5f-v*bend*150);c=mx(c,smp(B0,OX+a->x*.5f-u*bend*120,OY+a->y*.5f-v*bend*150),r<5?.45f:.12f);
   float rim=ss(.60f,1.f,q);float k1=1.75f*(1-.72f*rim);c.r*=k1;c.g*=k1;c.b*=k1;float low=cl(v,0,1)*rim*(1-ss(.92f,1.f,q))*1.6f;V av=smp(B0,OX+a->x*.5f,OY+a->y*.5f-40);c.r+=av.r*low;c.g+=av.g*low;c.b+=av.b*low;
   if(r>3.2f){float hx=u+.34f,hy=v+.46f;float sp2=expf(-(hx*hx+hy*hy*1.6f)*26)*.16f;c.r+=sp2*.8f;c.g+=sp2*.95f;c.b+=sp2;}
   float A=al*(r<2?.7f:.96f);V*p=&F[Y*W+X];*p=mx(*p,c,A);cover[Y*W+X]=1-(1-cover[Y*W+X])*(1-A);}}}
 for(int y=0;y<H;y++)for(int x=0;x<W;x++)GRADE(F[y*W+x],x,y,&o8[(y*W+x)*3]);
 fo=fopen("on.raw","wb");fwrite(o8,1,W*H*3,fo);fclose(fo);
 /* each light off, half size, only where it changes something */
 fo=fopen("patches.bin","wb");int cnt=0;fwrite(&cnt,4,1,fo);
 for(int i=0;i<nl;i++){Lay*l=&ly[i];int w=l->x1-l->x0,h=l->y1-l->y0;float vis=0;for(int y=0;y<h;y++)for(int x=0;x<w;x++){V*p=&l->p[y*w+x];if(cov[(y+l->y0)*SW+x+l->x0]>l->stamp){p->r=p->g=p->b=0;}else vis+=p->r+p->g+p->b;}
   if(vis<.6f)continue;
   V*q=calloc(w*h,sizeof(V)),*wide=calloc(w*h,sizeof(V));
   for(int pass=0;pass<2;pass++){float rad=pass?20:3.3f;int R1=ceilf(rad);V*dst=pass?wide:q;V*src=pass?q:l->p;double sw2=0;for(int b=-R1;b<=R1;b++)for(int a=-R1;a<=R1;a++){float dd=sqrtf(a*a+b*b);if(dd<=rad+.5f)sw2+=cl(rad+.5f-dd,0,1)*(.75f+.45f*dd/rad);}
     for(int b=-R1;b<=R1;b++)for(int a=-R1;a<=R1;a++){float dd=sqrtf(a*a+b*b);if(dd>rad+.5f)continue;float ww=cl(rad+.5f-dd,0,1)*(.75f+.45f*dd/rad)/sw2;for(int y=0;y<h;y++){int yy=y+b;if(yy<0||yy>=h)continue;for(int x=0;x<w;x++){int xx=x+a;if(xx<0||xx>=w)continue;V*z=&src[yy*w+xx];if(z->r+z->g+z->b<=0)continue;V*o=&dst[y*w+x];o->r+=z->r*ww;o->g+=z->g*ww;o->b+=z->b*ww;}}}}
   int X0=l->x0-OX,Y0=l->y0-OY;int head[8]={X0*2,Y0*2,w,h,l->type,i,l->id,0};unsigned char*o=malloc(w*h*4);
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){int fx=cl((X0+x)*2,0,W-1),fy=cl((Y0+y)*2,0,H-1);V c={0,0,0};float cvr=0;for(int m=0;m<2;m++)for(int k=0;k<2;k++){int gx=cl(fx+k,0,W-1),gy=cl(fy+m,0,H-1);V*z=&F[gy*W+gx];c.r+=z->r*.25f;c.g+=z->g*.25f;c.b+=z->b*.25f;cvr+=cover[gy*W+gx]*.25f;}
     float k=.95f*(1-cvr);V*n=&q[y*w+x],*g=&wide[y*w+x];c.r=cl(c.r-k*(n->r*.86f+g->r*.30f),.0045f,99);c.g=cl(c.g-k*(n->g*.86f+g->g*.30f),.0045f,99);c.b=cl(c.b-k*(n->b*.86f+g->b*.30f),.0045f,99);unsigned char*op=&o[(y*w+x)*4];GRADE(c,fx,fy,op);
     float e=cl(fminf(fminf(x,w-1-x),fminf(y,h-1-y))/8.f,0,1);op[3]=255*e;}
   fwrite(head,4,8,fo);fwrite(o,1,w*h*4,fo);cnt++;free(o);free(q);free(wide);}
 fseek(fo,0,SEEK_SET);fwrite(&cnt,4,1,fo);fclose(fo);
 /* where the lanes are free: 128 points on each */
 {float ln[5][5]={{-40,330,SW+40,250,0},{SW+40,285,-40,372,0},{470,560,452,-30,0},{-60,520,SW+60,395,1},{SW+60,470,-60,600,1}};fo=fopen("lanes.txt","w");for(int i=0;i<5;i++){for(int k=0;k<128;k++){float u=k/127.f;int x=ln[i][0]+(ln[i][2]-ln[i][0])*u,y=ln[i][1]+(ln[i][3]-ln[i][1])*u;float v=(x<0||y<0||x>=SW||y>=SH)?1:(i>=3?nearm:mk)[y*SW+x];fprintf(fo,"%d%s",(int)(v*255),k<127?",":"\n");}}fclose(fo);}
 fprintf(stderr,"%d layers, %d kept\n",nl,cnt);return 0;}
