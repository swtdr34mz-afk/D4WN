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
static float bump(float x,float c,float w){x=(x-c)/w;return expf(-x*x);}
static V fogc(float x,float y){float h=y/SH,u=x/SW;
 float air=bump(h,.50f+.03f*sinf(u*7.f),.135f),deep=ss(.62f,1.f,h);
 V c={.00042f,.00072f,.00125f};
 V teal={.0046f,.0165f,.0215f},rose={.0215f,.0046f,.0165f},amb2={.0230f,.0108f,.0054f};
 float a=air*(.35f+.9f*bump(u,.70f,.17f)),b=air*(.9f*bump(u,.20f,.16f)),d=air*(.75f*bump(u,.46f,.13f)+.55f*bump(u,.93f,.10f));
 c.r+=teal.r*a+rose.r*b+amb2.r*d;c.g+=teal.g*a+rose.g*b+amb2.g*d;c.b+=teal.b*a+rose.b*b+amb2.b*d;
 float n=.52f+1.55f*fbm(x*.007f,y*.013f+3);n*=1-.55f*deep;c.r*=n;c.g*=n;c.b*=n;return c;}
static float sky[SW*SH];   /* how much of the light in the clouds one sees here */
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
  for(int x=a<0?0:a;x<b&&x<SW;x++){V f=fogc(x,y);float h=cl(haze*(.5f+.7f*(float)y/SH),0,1);float u=(x-cx)/w;float k=.25f+.45f*ss(-.2f,1,u);float rib=((int)((u*.5f+.5f)*(10+d*3)))&1?1.f:.72f;V body={.00050f*k*rib,.00062f*k*rib,.00098f*k*rib};S[y*SW+x]=mx(body,f,h*.62f);sky[y*SW+x]=h*.55f;cov[y*SW+x]=++clockn;if(d>=4)mk[y*SW+x]=0;if(d>=6)nearm[y*SW+x]=0;}
  /* light runs along the edges and in seams, not in windows */
  float fr=(1-haze*.75f);if(d>1){float br=hs(y/23,seed);if(br>.86f)pix(b,y,seam,.14f*fr);if((kind==0||kind==2)&&hs(y/41,seed+3)>.62f)pix(cx+(int)(w*.33f),y,seam,.20f*fr);}
  {int gx=2+(d>2)+(d>4),gy=3+(d>1)+(d>3);if((y-top)%gy==0)for(int x=a+2;x<b-2;x+=gx){float cl0=fbm(x*.035f+seed*3.1f,y*.022f+seed);float on=hs(x*3+seed,y*5);float hh=(float)y/SH;if(on>1.f-(d<4?.62f:.26f)*(1-.5f*ss(.55f,.95f,hh))*ss(.40f,.70f,cl0)){float I=(d<4?.12f:.035f)+(d<4?2.3f:1.6f)*powf(hs(x+9,y+seed),d<4?8:12);I*=fr*(.55f+d*.10f)*(1-.62f*ss(.60f,.98f,hh));V c=hs(x/9+seed,y/14)>.80f?seam:hs(x/22,y/30+seed)>.3f?win:(V){1.f,.62f,.30f};pix(x,y,c,I);if(d>3)pix(x+1,y,c,I*.8f);if(d>4)pix(x,y+1,c,I*.6f);}}}
  /* thin decks of light, broken */
  int row=(int)((y-top)/ch);if(((y-top)-(int)(row*ch))==0){float on=hs(row,seed);if(on>.90f){float I=(on>.975f?.30f:.06f)*fr;for(int x=a+3;x<b-3;x++){float br=hs(x/(3+d),row*17+seed);if(br>.55f)pix(x,y,win,I*(.4f+1.6f*powf(hs(x/2,row+seed),3)));}}}}
 if(d>=1)for(int k=0;k<(d<3?4:d<5?8:5);k++){float t=.06f+.60f*R();int y=top+t*hgt;float w=hw*prof(kind,t,seed);int x=cx+(R()*1.7f-.85f)*w;int rw=1+(d>1)+(d>3)+(int)(R()*2),rh=1+(d>2)+(d>4);if(y<20||y>SH-30)continue;cur=layer(1,x-26,y-26,x+rw+26,y+rh+26,nl);V c=R()<.7f?win:R()<.5f?(V){1.f,.75f,.45f}:(V){.55f,.8f,1.f};float I=(.35f+1.05f*R())*(1-haze*.7f)*(d>4?.45f:1.f);for(int j=0;j<rh;j++)for(int i=0;i<rw;i++)pix(x+i,y+j,c,I);cur=-1;}
 /* a crown: ring of light, mast, a red eye */
 {int w=hw*prof(kind,.0f,seed);for(int i=-w;i<=w;i++){if(hs((cx+i)/7,seed)>.62f)pix(cx+i,top+1,seam,.16f*(1-haze*.6f));}
  int mh=20+d*14*R();for(int y=top-mh;y<top;y++){V f=y>0?fogc(cx,y):(V){0,0,0};if(y>=0&&cx>=0&&cx<SW){S[y*SW+cx]=mx((V){.0004,.0005,.0008},f,haze*.6f);cov[y*SW+cx]=++clockn;}}cur=layer(2,cx-26,top-mh-26,cx+28,top-mh+29,nl);for(int k=0;k<3;k++)pix(cx+(k%2),top-mh+k,(V){1,.05f,.04f},1.5f);cur=-1;}
}
static void bridge(int x0,int x1,int y,int th,int d,float haze){for(int x=x0;x<x1;x++)for(int j=0;j<th;j++){int yy=y+j+(int)(4*sinf((float)(x-x0)/(x1-x0)*3.14f));if(x<0||x>=SW||yy<0||yy>=SH)continue;V f=fogc(x,yy);S[yy*SW+x]=mx((V){.0004,.0005,.0008},f,haze*.6f);sky[yy*SW+x]=haze*.5f;cov[yy*SW+x]=++clockn;if(d>=4)mk[yy*SW+x]=0;if(j==0&&hs(x/9,y)>.4f)pix(x,yy,(V){.2f,.8f,1.f},.05f);if(j==th-1&&hs(x/3,y)>.86f)pix(x,yy,(V){1.f,.5f,.2f},.30f);}}
/* a banner: type in light, a frame, a glow in the air */
static void banner(int id,float x,float y,float sc,V c,float I,float skew){Sp*q=&sp[id%nsp];int w=q->w*sc,h=q->h*sc;for(int j=0;j<h;j++)for(int i=0;i<w;i++){int px=x+i,py=y+j;if(px<0||py<0||px>=SW||py>=SH)continue;V*p=&S[py*SW+px];p->r*=.25f;p->g*=.25f;p->b*=.25f;cov[py*SW+px]=++clockn;}int L0=layer(sc>.5f?3:4,x-46,y-46,x+w+46,y+h+46,id);cur=L0;int cellw=w>h?h:w,ncell=(w>h?w:h)/(cellw>0?cellw:1),flaky=(sc>.5f&&ncell>1&&R()<.62f)?(int)(R()*ncell*.999f):-1,L1=-1;if(flaky>=0)L1=w>h?layer(5,x+flaky*cellw-10,y-14,x+(flaky+1)*cellw+10,y+h+14,L0):layer(5,x-14,y+flaky*cellw-10,x+w+14,y+(flaky+1)*cellw+10,L0);for(int j=0;j<h;j++)for(int i=0;i<w;i++){float u=(i+.5f)/sc,v=(j+.5f)/sc;int a=cl(u,0,q->w-1),b=cl(v,0,q->h-1);float s0=0;int n=0;for(int m=-1;m<=1;m++)for(int k=-1;k<=1;k++){int aa=cl(a+k/sc*.4f,0,q->w-1),bb=cl(b+m/sc*.4f,0,q->h-1);s0+=q->p[bb*q->w+aa];n++;}s0/=n*255.f;float led=(j%3==2)?.72f:1.f;float dirt=.45f+.75f*fbm((x+i)*.05f,(y+j)*.06f);int cell=(w>h?i:j)/cellw;float dead=hs(cell+id*5,(int)x)>.90f?.16f:1.f;{float J=.62f*I*s0*s0*led*dirt*dead;pix(x+i,y+j,c,J);int cc=(w>h?i:j)/cellw;if(L1>=0&&cc==flaky){Lay*l=&ly[L1];int px=(int)(x+i)-l->x0,py=(int)(y+j)-l->y0;if(px>=0&&py>=0&&px<l->x1-l->x0&&py<l->y1-l->y0){V*z=&l->p[py*(l->x1-l->x0)+px];z->r+=c.r*J;z->g+=c.g*J;z->b+=c.b*J;}}}}
 for(int j=-34;j<h+34;j++)for(int i=-34;i<w+34;i++){float dx=i<0?-i:i>=w?i-w+1:0,dy=j<0?-j:j>=h?j-h+1:0;pix(x+i,y+j,c,.0075f*I*expf(-(dx*dx+dy*dy)/210.f));}cur=-1;}
static void neon(int x,int y,int w,int len,V c,float I){for(int j=0;j<len;j++){int cell=w+7,k=j/cell,in=j%cell;if(in>=w)continue;for(int i=0;i<w;i++){float on=hs(x*7+k,3)>.24f?(hs(x*7+i/3,k*31+in/3)>.42f?1.35f*(.45f+.9f*hs(k,x)):.10f):.02f;int px=x+i,py=y+j;if(px<0||px>=SW||py<0||py>=SH)continue;V*p=&S[py*SW+px];p->r+=c.r*I*on;p->g+=c.g*I*on;p->b+=c.b*I*on;}}
 for(int j=-40;j<len+40;j++)for(int i=-40;i<w+40;i++){int px=x+i,py=y+j;if(px<0||px>=SW||py<0||py>=SH)continue;float dx=i<0?-i:i>=w?i-w+1:0,dy=j<0?-j:j>=len?j-len+1:0;float g=.030f*I*expf(-(dx*dx+dy*dy)/260.f);V*p=&S[py*SW+px];p->r+=c.r*g;p->g+=c.g*g;p->b+=c.b*g;}}
static void disc(V*src,V*dst,float rad){int n=0;int ox[4000],oy[4000];float wt[4000],sw=0;int r=ceilf(rad);for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){float d=sqrtf(x*x+y*y);if(d>rad+.5f)continue;float w=cl(rad+.5f-d,0,1)*(.75f+.45f*d/rad);ox[n]=x;oy[n]=y;wt[n]=w;sw+=w;n++;}
 memset(dst,0,sizeof(V)*SW*SH);for(int k=0;k<n;k++){float w=wt[k]/sw;for(int y=0;y<SH;y++){int yy=cl(y+oy[k],0,SH-1);for(int x=0;x<SW;x++){int xx=x+ox[k];xx=xx<0?0:xx>=SW?SW-1:xx;V*a=&src[yy*SW+xx],*b=&dst[y*SW+x];b->r+=a->r*w;b->g+=a->g*w;b->b+=a->b*w;}}}}
static void lamp(V*im,float x,float y,float rad,V c,float I,float*mask){int r=ceilf(rad)+1;for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){int px=(int)x+i,py=(int)y+j;if(px<0||px>=SW||py<0||py>=SH)continue;float dx=px-x,dy=py-y,d=sqrtf(dx*dx+dy*dy);float a=cl(rad+.5f-d,0,1)*(.7f+.5f*d/rad)*I;if(mask)a*=mask[py*SW+px];V*p=&im[py*SW+px];p->r+=c.r*a;p->g+=c.g*a;p->b+=c.b*a;}}
static void glow(V*im,float x,float y,float rad,V c,float I,float*mask){int r=rad*2.6f;for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){int px=(int)x+i,py=(int)y+j;if(px<0||px>=SW||py<0||py>=SH)continue;float a=(expf(-(i*i+j*j)/(rad*rad))-.0012f)*I*mask[py*SW+px];if(a<0)a=0;V*p=&im[py*SW+px];p->r+=c.r*a;p->g+=c.g*a;p->b+=c.b*a;}}
static inline V smp(V*im,float x,float y){x=cl(x,0,SW-1.01f);y=cl(y,0,SH-1.01f);int i=x,j=y;float u=x-i,v=y-j;V*a=&im[j*SW+i];return mx(mx(a[0],a[1],u),mx(a[SW],a[SW+1],u),v);}
typedef struct{float x,y,r,vy,p,q,hold,tr;int run;}D;static D d[6000];static int nd=0;static float wipe[(W/2+1)*(H/2+1)];static V F[W*H];
static void addd(float x,float y,float r,int run){if(nd<6000){D e={x,y,r,0,R()*6.28f,R()*6.28f,R()*3,0,run};d[nd++]=e;}}
static V q4(V*q,int w,int h,int x,int y){int x1=x+1<w?x+1:x,y1=y+1<h?y+1:y;return mx(mx(q[y*w+x],q[y*w+x1],.25f),mx(q[y1*w+x],q[y1*w+x1],.25f),.25f);}   /* a point of the half size picture lies between four of the scene */
int main(int ac,char**av){int N=atoi(av[1]);float fps=atof(av[2]);
 for(int i=0;i<SW*SH;i++){mk[i]=nearm[i]=1;sky[i]=1;S[i]=fogc(i%SW,i/SW);}
 {FILE*q=fopen("sprites.bin","rb");fread(&nsp,4,1,q);for(int i=0;i<nsp;i++){fread(&sp[i].w,4,1,q);fread(&sp[i].h,4,1,q);sp[i].p=malloc(sp[i].w*sp[i].h);fread(sp[i].p,1,sp[i].w*sp[i].h,q);}fclose(q);}
 /* the ring that hangs over the city */
 for(int k=0;k<9000;k++){float a=k/9000.f*6.2832f;float x=610+430*cosf(a),y=96+58*sinf(a)-.10f*(x-610);float I=(sinf(a)>0?.022f:.008f)*(hs(k/40,5)>.25f?1:.25f);pix(x,y,(V){.35f,.75f,1.f},I*.5f);pix(x,y+1,(V){.35f,.75f,1.f},I*.25f);if(k%1500==700)pix(x,y,(V){1,.2f,.1f},1.3f);}
 V red={1.f,.085f,.070f},amb={1.f,.42f,.09f},cy={.08f,.80f,1.f},mag={1.f,.09f,.46f},wh={.85f,.95f,1.f},jade={.10f,1.f,.55f};
 { /* far to near: d, haze */
  float hz[7]={.95f,.86f,.72f,.52f,.30f,.12f,.03f};
  for(int x=-20,i=0;x<SW+40;x+=42+R()*46,i++)mega((int)(R()*6),x,14+22*R(),SH*(.36f+.18f*R()),0,hz[0],i);
  mega(0,470,120,240,1,hz[1],3);mega(2,600,56,215,1,hz[1],4);
  for(int x=-10,i=0;x<SW+40;x+=84+R()*80,i++)if(fabsf(x-505)>130)mega((int)(R()*6),x,20+24*R(),SH*(.24f+.22f*R()),1,hz[1],20+i);
  int cx2[]={120,268,352,668,772,905},k2[]={2,4,1,3,2,0},t2[]={140,205,320,290,110,220},w2[]={44,30,34,34,36,60};for(int i=0;i<6;i++)mega(k2[i],cx2[i],w2[i],t2[i],2,hz[2],40+i);
  mega(1,436,40,372,2,hz[2],47);mega(5,520,30,340,2,hz[2],48);
  banner(0,252,300,.62f,cy,.62f,0);banner(15,716,236,.5f,mag,.55f,.0f);
  int cx3[]={40,212,330,704,836,975},k3[]={3,0,5,4,1,2},t3[]={50,320,520,440,190,96},w3[]={50,52,34,34,46,46};for(int i=0;i<6;i++)mega(k3[i],cx3[i],w3[i],t3[i],3,hz[3],60+i);
  mega(3,432,40,560,3,hz[3],67);
  
  banner(1,190,392,.86f,red,.95f,0);banner(6,816,252,.80f,amb,.62f,0);banner(4,694,520,.62f,cy,.62f,0);banner(14,28,190,.70f,mag,.55f,0);
  int cx4[]={-14,118,908,1012},k4[]={5,3,4,5},t4[]={-40,520,430,-40},w4[]={64,46,44,62};for(int i=0;i<4;i++)mega(k4[i],cx4[i],w4[i],t4[i],4,hz[4],80+i);
  mega(5,588,46,300,4,hz[4],85);
  banner(13,566,392,.86f,red,1.0f,0);
  mega(1,470,58,640,4,hz[4],86);mega(4,752,40,610,4,hz[4],87);
  bridge(150,400,668,9,4,hz[4]);bridge(700,860,706,9,4,hz[4]);
  banner(9,876,470,.95f,cy,.85f,0);banner(2,92,560,.90f,amb,.75f,0);banner(12,962,520,1.0f,red,.80f,0);banner(17,716,740,.60f,cy,.55f,0);banner(5,446,690,.70f,mag,.70f,0);
  {V cc[6]={red,amb,cy,mag,amb,cy};for(int k=0;k<15;k++){float x=30+R()*940,y=380+R()*300;V c=cc[(int)(R()*5.99f)];float s0=.20f+.16f*R(),I0=.45f+.45f*R();int id=(int)(R()*14.9f);int near=0;{int bx[][4]={{190,392,60,170},{252,300,40,110},{566,392,60,190},{816,252,60,160},{694,520,50,130},{92,560,60,190},{876,470,60,190},{962,520,60,200},{446,690,60,120},{28,190,50,130}};for(int q=0;q<10;q++)if(x>bx[q][0]-34&&x<bx[q][0]+bx[q][2]&&y>bx[q][1]-80&&y<bx[q][1]+bx[q][3])near=1;}if(near||(x>530&&x<645))continue;banner(id,x,y,s0,c,I0,0);}}
  /* right in front of the glass: black, hardly a light. They make the depth */
  mega(0,556,96,770,6,hz[6],92);mega(3,226,62,700,5,hz[5],90);mega(1,812,70,716,5,hz[5],91);mega(5,352,56,770,6,hz[6],93);mega(4,664,52,748,6,hz[6],94);mega(5,60,70,740,6,hz[6],95);mega(3,950,64,748,6,hz[6],96);
  banner(10,800,770,.9f,amb,.55f,0);
 }
 disc(S,B0,3.3f);disc(S,M0,1.7f);memcpy(S0,S,sizeof S);disc(S0,T,1.2f);memcpy(S0,T,sizeof S);
 // bloom: wide soft halo in the wet air
 disc(B0,T,20);for(int i=0;i<SW*SH;i++){B0[i].r=B0[i].r*.90f+T[i].r*.16f;B0[i].g=B0[i].g*.90f+T[i].g*.16f;B0[i].b=B0[i].b*.90f+T[i].b*.16f;M0[i].r+=T[i].r*.1f;M0[i].g+=T[i].g*.1f;M0[i].b+=T[i].b*.1f;}
 for(int pass=0;pass<2;pass++)for(int m=0;m<2;m++){float*a=m?nearm:mk;static float q[SW*SH];for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=a[y*SW+(int)cl(x+k,0,SW-1)];q[y*SW+x]=v/13;}for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=q[(int)cl(y+k,0,SH-1)*SW+x];a[y*SW+x]=v/13;}}
 for(int i=0;i<2300;i++){float u=R();addd(R()*W,R()*H,1.1f+2.6f*u*u*u+ (R()<.10f?2.f+4.f*R():0),0);}
 for(int i=0;i<210;i++)addd(R()*W,R()*H,6+9*R()*R(),0);

 FILE*fo;static float cover[W*H];static unsigned char o8[W*H*3];
 #define GRADE(c,x,y,o){float ex=1.95f;float v3[3]={(c).r,(c).g,(c).b};for(int k=0;k<3;k++){float q=1-expf(-cl(v3[k]-.00012f,0,99)*ex);q=powf(q,1/2.2f);q=q*(.66f+.34f*ss(0,.55f,q));q=q*255*.90f+(float[]){2.0f,3.4f,5.0f}[k]*(1-q);q=255*powf(q/255,.55f)+.5f;(o)[k]=cl(q,0,255);}}
 /* the wiped glass: sharper, no drops */
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){V c=smp(M0,OX+x*.5f,OY+y*.5f);GRADE(c,x,y,&o8[(y*W+x)*3]);}
 fo=fopen("wiped.raw","wb");fwrite(o8,1,W*H*3,fo);fclose(fo);
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){V b=smp(B0,OX+x*.5f,OY+y*.5f);F[y*W+x]=b;}
 for(int y=0;y<H;y++)for(int x=0;x<W;x++)GRADE(F[y*W+x],x,y,&o8[(y*W+x)*3]);
 fo=fopen("on.raw","wb");fwrite(o8,1,W*H*3,fo);fclose(fo);
 static V P[W*H];
 for(int i=0;i<nd;i++){D*a=&d[i];float r=a->r,ry=r*1.12f;int R0=ceilf(ry*1.3f)+1;for(int j=-R0;j<=R0;j++){int Y=(int)a->y+j;if(Y<0||Y>=H)continue;for(int k=-R0;k<=R0;k++){int X=(int)a->x+k;if(X<0||X>=W)continue;
   float u=(X-a->x)/r,v=(Y-a->y)/ry;float an=atan2f(v,u),irr=1+(r>3?.09f*sinf(2*an+a->p)+.06f*sinf(3*an+a->q):0);float q=sqrtf(u*u+v*v)/irr;if(q>1.1f)continue;float al=cl((1-q)*r+.5f,0,1);if(al<=0)continue;
   float bend=q*q*.6f+.4f;V c=smp(M0,OX+a->x*.5f-u*bend*120,OY+a->y*.5f-v*bend*150);c=mx(c,smp(B0,OX+a->x*.5f-u*bend*120,OY+a->y*.5f-v*bend*150),r<5?.45f:.12f);
   float rim=ss(.60f,1.f,q);float k1=1.75f*(1-.72f*rim);c.r*=k1;c.g*=k1;c.b*=k1;float low=cl(v,0,1)*rim*(1-ss(.92f,1.f,q))*1.6f;V av=smp(B0,OX+a->x*.5f,OY+a->y*.5f-40);c.r+=av.r*low;c.g+=av.g*low;c.b+=av.b*low;
   if(r>3.2f){float hx=u+.34f,hy=v+.46f;float sp2=expf(-(hx*hx+hy*hy*1.6f)*26)*.16f;c.r+=sp2*.8f;c.g+=sp2*.95f;c.b+=sp2;}
   float A=al*(r<2?.7f:.96f);V*p=&P[Y*W+X];p->r=p->r*(1-A)+c.r*A;p->g=p->g*(1-A)+c.g*A;p->b=p->b*(1-A)+c.b*A;cover[Y*W+X]=1-(1-cover[Y*W+X])*(1-A);}}}
 /* the drops, a picture of their own: the glass stays where it is when you move your head */
 {static unsigned char al[W*H];for(int i=0;i<W*H;i++){float k=cover[i]>.004f?1/cover[i]:0;V c={P[i].r*k,P[i].g*k,P[i].b*k};GRADE(c,i%W,i/W,&o8[i*3]);if(k==0)o8[i*3]=o8[i*3+1]=o8[i*3+2]=6;al[i]=cover[i]*255;}
  fo=fopen("drops.raw","wb");fwrite(o8,1,W*H*3,fo);fwrite(al,1,W*H,fo);fclose(fo);}
 /* light in the clouds: two places in the sky */
 {static float t0[SW*SH];static unsigned char q8[W*H];fo=fopen("storm.raw","wb");
  for(int pass=0;pass<2;pass++){float X0=pass?.74f:.27f;for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float cx=(float)x/SW,cy=(float)y/SH;float n=fbm(x*.0085f+pass*40,y*.017f+9),m=fbm(x*.030f+5,y*.050f+pass*7);float v=bump(cx,X0,.26f)*bump(cy,.17f+.05f*pass,.24f)*ss(.30f,.78f,n)*(.45f+.9f*m);t0[y*SW+x]=v*sky[y*SW+x];}
   for(int k=0;k<2;k++){static float q[SW*SH];for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int i=-3;i<=3;i++)v+=t0[y*SW+(int)cl(x+i,0,SW-1)];q[y*SW+x]=v/7;}for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int i=-3;i<=3;i++)v+=q[(int)cl(y+i,0,SH-1)*SW+x];t0[y*SW+x]=v/7;}}
   for(int y=0;y<H;y++)for(int x=0;x<W;x++){float v=t0[(int)(OY+y*.5f)*SW+(int)(OX+x*.5f)];q8[y*W+x]=cl(powf(v,.8f)*330,0,255);}fwrite(q8,1,W*H,fo);}fclose(fo);}
 /* each light off, half size, only where it changes something */
 fo=fopen("patches.bin","wb");int cnt=0;fwrite(&cnt,4,1,fo);
 for(int i=0;i<nl;i++){Lay*l=&ly[i];int w=l->x1-l->x0,h=l->y1-l->y0;float vis=0;for(int y=0;y<h;y++)for(int x=0;x<w;x++){V*p=&l->p[y*w+x];if(cov[(y+l->y0)*SW+x+l->x0]>l->stamp){p->r=p->g=p->b=0;}else vis+=p->r+p->g+p->b;}
   if(vis<.25f)continue;
   V*q=calloc(w*h,sizeof(V)),*wide=calloc(w*h,sizeof(V));
   for(int pass=0;pass<2;pass++){float rad=pass?20:3.3f;int R1=ceilf(rad);V*dst=pass?wide:q;V*src=pass?q:l->p;double sw2=0;for(int b=-R1;b<=R1;b++)for(int a=-R1;a<=R1;a++){float dd=sqrtf(a*a+b*b);if(dd<=rad+.5f)sw2+=cl(rad+.5f-dd,0,1)*(.75f+.45f*dd/rad);}
     for(int b=-R1;b<=R1;b++)for(int a=-R1;a<=R1;a++){float dd=sqrtf(a*a+b*b);if(dd>rad+.5f)continue;float ww=cl(rad+.5f-dd,0,1)*(.75f+.45f*dd/rad)/sw2;for(int y=0;y<h;y++){int yy=y+b;if(yy<0||yy>=h)continue;for(int x=0;x<w;x++){int xx=x+a;if(xx<0||xx>=w)continue;V*z=&src[yy*w+xx];if(z->r+z->g+z->b<=0)continue;V*o=&dst[y*w+x];o->r+=z->r*ww;o->g+=z->g*ww;o->b+=z->b*ww;}}}}
   int X0=l->x0-OX,Y0=l->y0-OY;int head[8]={X0*2,Y0*2,w,h,l->type,i,l->id,0};unsigned char*o=malloc(w*h*4);
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){int fx=cl((X0+x)*2,0,W-1),fy=cl((Y0+y)*2,0,H-1);V c={0,0,0};float cvr=0;for(int m=0;m<2;m++)for(int k=0;k<2;k++){int gx=cl(fx+k,0,W-1),gy=cl(fy+m,0,H-1);V*z=&F[gy*W+gx];c.r+=z->r*.25f;c.g+=z->g*.25f;c.b+=z->b*.25f;}
     float k=1.f;V nn=q4(q,w,h,x,y),gg=q4(wide,w,h,x,y);V*n=&nn,*g=&gg;c.r=cl(c.r-k*(n->r*.90f+g->r*.16f),.0f,99);c.g=cl(c.g-k*(n->g*.90f+g->g*.16f),.0f,99);c.b=cl(c.b-k*(n->b*.90f+g->b*.16f),.0f,99);unsigned char*op=&o[(y*w+x)*4];GRADE(c,fx,fy,op);
     float e=cl(fminf(fminf(x,w-1-x),fminf(y,h-1-y))/8.f,0,1);op[3]=255*e;}
   fwrite(head,4,8,fo);fwrite(o,1,w*h*4,fo);cnt++;free(o);free(q);free(wide);}
 fseek(fo,0,SEEK_SET);fwrite(&cnt,4,1,fo);fclose(fo);
 /* where something that flies is hidden: by the towers in the middle, or only by the ones right in front */
 {static unsigned char h8[(W/4)*(H/4)];fo=fopen("hide.raw","wb");for(int m=0;m<2;m++){float*a=m?nearm:mk;for(int y=0;y<H/4;y++)for(int x=0;x<W/4;x++)h8[y*(W/4)+x]=255*a[(int)(OY+y*2+1)*SW+(int)(OX+x*2+1)];fwrite(h8,1,sizeof h8,fo);}fclose(fo);}
 fprintf(stderr,"%d layers, %d kept\n",nl,cnt);return 0;}
