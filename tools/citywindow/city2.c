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
static V fogc(float x,float y){float h=y/SH;V top={.0026,.0045,.0090},mid={.019,.023,.035},low={.120,.042,.022};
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
static void pix(int x,int y,V c,float I){if(x<0||y<0||x>=SW||y>=SH)return;V*p=&S[y*SW+x];p->r+=c.r*I;p->g+=c.g*I;p->b+=c.b*I;}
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
  for(int x=a<0?0:a;x<b&&x<SW;x++){V f=fogc(x,y);float h=cl(haze*(.5f+.7f*(float)y/SH),0,1);float u=(x-cx)/w;float k=.25f+.45f*ss(-.2f,1,u);float rib=((int)((u*.5f+.5f)*(10+d*3)))&1?1.f:.72f;V body={.0022f*k*rib+.006f*ss(.6,1,(float)y/SH),.0027f*k*rib,.0042f*k*rib};S[y*SW+x]=mx(body,f,h);if(d>=4)mk[y*SW+x]=0;if(d>=6)nearm[y*SW+x]=0;}
  /* light runs along the edges and in seams, not in windows */
  float fr=(1-haze*.75f);if(d>1){float br=hs(y/23,seed);if(br>.72f)pix(b,y,seam,.30f*fr);if(br<.16f)pix(a,y,seam,.22f*fr);if((kind==0||kind==2)&&hs(y/41,seed+3)>.35f)pix(cx+(int)(w*.33f),y,seam,.50f*fr);}
  {int gx=2+(d>2)+(d>4),gy=3+(d>1)+(d>3);if((y-top)%gy==0)for(int x=a+2;x<b-2;x+=gx){float cl0=fbm(x*.035f+seed*3.1f,y*.022f+seed);float on=hs(x*3+seed,y*5);if(on>1.f-.75f*ss(.42f,.68f,cl0)){float I=.16f+3.2f*powf(hs(x+9,y+seed),6);I*=fr*(.55f+d*.13f);V c=hs(x/9+seed,y/14)>.80f?seam:hs(x/22,y/30+seed)>.3f?win:(V){1.f,.62f,.30f};pix(x,y,c,I);if(d>3)pix(x+1,y,c,I*.8f);if(d>4)pix(x,y+1,c,I*.6f);}}}
  /* thin decks of light, broken */
  int row=(int)((y-top)/ch);if(((y-top)-(int)(row*ch))==0){float on=hs(row,seed);if(on>.62f){float I=(on>.95f?.8f:.12f)*fr;for(int x=a+3;x<b-3;x++){float br=hs(x/(3+d),row*17+seed);if(br>.55f)pix(x,y,win,I*(.4f+1.6f*powf(hs(x/2,row+seed),3)));}}}}
 /* a crown: ring of light, mast, a red eye */
 {int w=hw*prof(kind,.0f,seed);for(int i=-w;i<=w;i++){if(hs((cx+i)/7,seed)>.45f)pix(cx+i,top+1,seam,.55f*(1-haze*.6f));}
  int mh=20+d*14*R();for(int y=top-mh;y<top;y++){V f=y>0?fogc(cx,y):(V){0,0,0};if(y>=0&&cx>=0&&cx<SW)S[y*SW+cx]=mx((V){.001,.001,.002},f,haze*.7f);}for(int k=0;k<3;k++)pix(cx+(k%2),top-mh+k,(V){1,.05f,.04f},5);}
}
static void bridge(int x0,int x1,int y,int th,int d,float haze){for(int x=x0;x<x1;x++)for(int j=0;j<th;j++){int yy=y+j+(int)(4*sinf((float)(x-x0)/(x1-x0)*3.14f));if(x<0||x>=SW||yy<0||yy>=SH)continue;V f=fogc(x,yy);S[yy*SW+x]=mx((V){.0016,.002,.003},f,haze);if(d>=4)mk[yy*SW+x]=0;if(j==0)pix(x,yy,(V){.2f,.8f,1.f},.22f);if(j==th-1&&hs(x/3,y)>.6f)pix(x,yy,(V){1.f,.5f,.2f},.7f);}}
/* a banner: type in light, a frame, a glow in the air */
static void banner(int id,float x,float y,float sc,V c,float I,float skew){Sp*q=&sp[id%nsp];int w=q->w*sc,h=q->h*sc;for(int j=0;j<h;j++)for(int i=0;i<w;i++){float u=(i+.5f)/sc,v=(j+.5f)/sc;int a=cl(u,0,q->w-1),b=cl(v,0,q->h-1);float s0=0;int n=0;for(int m=-1;m<=1;m++)for(int k=-1;k<=1;k++){int aa=cl(a+k/sc*.4f,0,q->w-1),bb=cl(b+m/sc*.4f,0,q->h-1);s0+=q->p[bb*q->w+aa];n++;}s0/=n*255.f;float led=(j%3==2)?.72f:1.f;float dirt=.45f+.75f*fbm((x+i)*.05f,(y+j)*.06f);int cell=j/(w>h?h:w);float dead=hs(cell+id*5,id)>.88f?.22f:1.f;pix(x+i,y+j+skew*i,c,.62f*I*s0*s0*led*dirt*dead);}
 for(int j=-34;j<h+34;j++)for(int i=-34;i<w+34;i++){float dx=i<0?-i:i>=w?i-w+1:0,dy=j<0?-j:j>=h?j-h+1:0;pix(x+i,y+j,c,.015f*I*expf(-(dx*dx+dy*dy)/300.f));}}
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
  mega(0,505,205,205,1,hz[1],3);                                        /* the pyramid at the end of the street */
  for(int x=-10,i=0;x<SW+40;x+=74+R()*70,i++)if(fabsf(x-505)>130)mega((int)(R()*6),x,22+26*R(),SH*(.27f+.22f*R()),1,hz[1],20+i);
  banner(10,489,300,.72f,red,1.5f,0);
  int cx2[]={120,268,352,668,762,905},k2[]={2,4,1,3,2,0},t2[]={150,215,320,300,130,240},w2[]={46,34,40,40,44,70};for(int i=0;i<6;i++)mega(k2[i],cx2[i],w2[i],t2[i],2,hz[2],40+i);
  bridge(268,352,430,5,2,hz[2]);bridge(668,762,372,5,2,hz[2]);
  banner(0,252,300,.62f,cy,1.7f,0);banner(13,655,392,.62f,amb,1.7f,0);banner(15,712,250,.5f,mag,1.4f,.0f);
  int cx3[]={48,205,330,700,820,965},k3[]={3,0,5,4,1,2},t3[]={60,330,470,410,205,110},w3[]={58,62,42,46,58,54};for(int i=0;i<6;i++)mega(k3[i],cx3[i],w3[i],t3[i],3,hz[3],60+i);
  bridge(100,190,505,7,3,hz[3]);bridge(745,800,480,7,3,hz[3]);
  banner(1,182,372,.86f,red,1.9f,0);banner(4,316,505,.60f,jade,1.0f,0);banner(4,690,455,.80f,cy,1.6f,0);banner(6,800,262,.92f,amb,1.8f,0);banner(14,40,170,.80f,mag,1.6f,0);banner(14,948,190,.92f,cy,1.4f,0);
  int cx4[]={-4,128,890,1004},k4[]={5,3,4,5},t4[]={-40,455,400,-40},w4[]={78,58,60,72};for(int i=0;i<4;i++)mega(k4[i],cx4[i],w4[i],t4[i],4,hz[4],80+i);
  bridge(150,440,618,9,4,hz[4]);bridge(600,860,655,9,4,hz[4]);
  banner(2,96,470,1.05f,amb,2.0f,0);banner(9,868,430,1.05f,red,2.1f,0);banner(8,22,360,1.10f,cy,1.5f,0);banner(12,948,470,1.15f,mag,1.6f,0);banner(16,190,596,.70f,amb,1.5f,0);banner(17,640,628,.72f,cy,1.4f,0);banner(5,372,560,.55f,mag,1.6f,0);{for(int k=0;k<46;k++){float x=30+R()*940,y=360+R()*330;V c=(V[]){red,amb,cy,mag,amb,red}[(int)(R()*5.99f)];if(fabsf(x-505)<55)continue;banner((int)(R()*14.9f),x,y,.20f+.22f*R(),c,1.1f+.9f*R(),0);}}
  mega(3,214,54,640,5,hz[5],90);mega(1,800,62,650,5,hz[5],91);banner(5,204,690,1.1f,red,1.7f,0);banner(10,790,700,1.2f,jade,1.1f,0);
 }
 // the street far below: rows of lights converging
 for(int k=0;k<900;k++){float t=powf(R(),1.6f);float y=SH*(.70f+.30f*t);float x=SW*.505f+(R()-.5f)*(26+230*t);int px=x,py=y;if(px<1||px>=SW-2||py>=SH-2)continue;if(nearm[py*SW+px]<.5f)continue;float I=.5f+2.f*R()*R();V c=R()<.6?(V){1.f*I,.45f*I,.12f*I}:R()<.6?(V){1.f*I,.10f*I,.04f*I}:(V){.7f*I,.85f*I,.9f*I};box(px,py,px+1+(int)(t*2),py+1+(int)(t*1.6),c,1);}
 disc(S,B0,3.3f);disc(S,M0,1.7f);memcpy(S0,S,sizeof S);disc(S0,T,1.2f);memcpy(S0,T,sizeof S);
 // bloom: wide soft halo in the wet air
 disc(B0,T,20);for(int i=0;i<SW*SH;i++){B0[i].r=B0[i].r*.86f+T[i].r*.30f;B0[i].g=B0[i].g*.86f+T[i].g*.30f;B0[i].b=B0[i].b*.86f+T[i].b*.30f;M0[i].r+=T[i].r*.2f;M0[i].g+=T[i].g*.2f;M0[i].b+=T[i].b*.2f;}
 for(int pass=0;pass<2;pass++)for(int m=0;m<2;m++){float*a=m?nearm:mk;static float q[SW*SH];for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=a[y*SW+(int)cl(x+k,0,SW-1)];q[y*SW+x]=v/13;}for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){float v=0;for(int k=-6;k<=6;k++)v+=q[(int)cl(y+k,0,SH-1)*SW+x];a[y*SW+x]=v/13;}}
 C cars[256];int nc=0;for(int i=0;i<120;i++){C c;int lane=i%5;float s=(i*7%10)/10.f;c.ph=R();c.deep=lane<3;
   if(lane==0){c=(C){-40,330,SW+40,250,.026f,R(),2.2f,1,1};}else if(lane==1){c=(C){SW+40,285,-40,372,.022f,R(),2.4f,0,1};}
   else if(lane==2){c=(C){470,560,452,-30,.030f,R(),2.f,i&8?1:0,1};}else if(lane==3){c=(C){-60,520,SW+60,395,.040f,R(),4.2f,1,0};}else c=(C){SW+60,470,-60,600,.036f,R(),4.6f,0,0};
   c.ph=(float)i/120.f*13.7f+R()*.12f;c.y0+=(R()-.5f)*14;c.y1+=(R()-.5f)*14;c.sp*=.9f+.25f*R();cars[nc++]=c;}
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
  if(fl<0)for(int y=425;y<650;y++)for(int x=860;x<940;x++){float k=1+fl*ss(860,868,x)*(1-ss(925,940,x))*ss(425,435,y)*(1-ss(630,650,y));V*q=&B[y*SW+x];q->r*=k;q->g*=k;q->b*=k;q=&M[y*SW+x];q->r*=k;q->g*=k;q->b*=k;q=&S[y*SW+x];q->r*=k;q->g*=k;q->b*=k;}
  { /* koi made of light, swimming between the towers; and a ring of script that turns */
   static V hol[SW*SH];memset(hol,0,sizeof hol);
   for(int q=0;q<2;q++){float sz=q?0.60f:1.f,T0=t*.35f+q*2.6f;float bx=(q?700:392)+(q?-70:62)*sinf(T0*.55f),by=(q?205:262)+26*sinf(T0*.9f+q),dir=(q?-1:1)*(1.f);V a=q?(V){1.f,.16f,.42f}:(V){.12f,.80f,1.f},b2=q?(V){1.f,.55f,.25f}:(V){.95f,.35f,.75f};
    for(int k=0;k<560;k++){float u=k/560.f;float ph=t*2.2f-u*4.6f;float px=bx+dir*(.5f-u)*(1-.12f*sinf(ph))*270*sz,py=by+sinf(ph)*(5+34*u*u)*sz;float wd=(u<.12f?26*sqrtf(u/.12f):u<.80f?26*(1-powf((u-.12f)/.74f,1.7f))+3:4)*sz;
      float tail=u>.80f?(u-.80f)/.20f:0;if(tail>0)wd=(4+34*tail)*sz;
      for(float v=-1;v<=1;v+=.035f){float yy=py+v*wd;float edge=powf(fabsf(v),3.f);float sc=.5f+.5f*sinf(u*150+((int)(v*5))*2.1f);float pat=vn(u*9+q*4,v*2+7);V c=mx(a,b2,ss(.45f,.62f,pat));float I=(.006f+.085f*edge+.020f*sc*(.4f+.6f*(v<0)))*(tail>0?.55f*(1-.5f*tail)*(.4f+.9f*(sinf(v*24)>.1f)):1.f);if(u>.05f&&u<.075f&&fabsf(v+.35f)<.14f)I=.7f;int X=px,Y=yy;if(X<1||Y<1||X>=SW-1||Y>=SH-1)continue;V*p=&hol[Y*SW+X];p->r+=c.r*I;p->g+=c.g*I;p->b+=c.b*I;}
      /* fins */
      if(k%2==0&&((u>.20f&&u<.34f)||(u>.38f&&u<.56f))){int top=u>.38f;float L=(top?22:34)*sz*sinf(top?(u-.38f)/.18f*3.14f:(u-.20f)/.14f*3.14f);for(float w=0;w<L;w+=1.f){float fx=px-dir*w*.75f,fy=top?py-wd-w*.55f:py+wd+w*.7f+3*sinf(t*3+u*20);int X=fx,Y=fy;if(X<1||Y<1||X>=SW-1||Y>=SH-1)continue;V*p=&hol[Y*SW+X];float I=.045f*(1-w/L);p->r+=a.r*I;p->g+=a.g*I;p->b+=a.b*I;}}}}
   /* turning ring of signs round the pyramid's head */
   for(int k=0;k<46;k++){float an=k/46.f*6.2832f+t*.22f;float x=505+118*cosf(an),y=232+20*sinf(an);float fr=.35f+.65f*(sinf(an)>0);int id=k;for(int j=0;j<11;j++)for(int i=0;i<7;i++){if(hs(i/2+id*3,j/2+id*7)<.45f)continue;int X=x+i*fabsf(sinf(an))+0,Y=y+j;if(X<0||Y<0||X>=SW||Y>=SH)continue;V*p=&hol[Y*SW+X];p->r+=1.f*.17f*fr;p->g+=.36f*.17f*fr;p->b+=.10f*.17f*fr;}}
   /* a hologram flickers, has lines, and stands in the haze */
   float gl=(hs((int)(t*9),1)>.93f)?.45f:1.f;static V h2[SW*SH];
   for(int y=2;y<SH-2;y++){float ln=(y+(int)(t*20))%4<3?1.f:.70f;for(int x=2;x<SW-2;x++){V s1={0,0,0};for(int m=-2;m<=2;m++)for(int k=-2;k<=2;k++){V*p=&hol[(y+m)*SW+x+k];s1.r+=p->r;s1.g+=p->g;s1.b+=p->b;}h2[y*SW+x]=(V){s1.r/25,s1.g/25,s1.b/25};V*p=&hol[y*SW+x];float g=gl*ln;
     V*bb=&B[y*SW+x];bb->r+=h2[y*SW+x].r*g*1.3f;bb->g+=h2[y*SW+x].g*g*1.3f;bb->b+=h2[y*SW+x].b*g*1.3f;V*mm=&M[y*SW+x];mm->r+=p->r*g;mm->g+=p->g*g;mm->b+=p->b*g;V*ss1=&S[y*SW+x];ss1->r+=p->r*g;ss1->g+=p->g*g;ss1->b+=p->b*g;}}
   glow(B,392+62*sinf((t*.35f)*.55f),262,74,(V){.12f,.6f,.9f},.030f*gl,mk);glow(B,700-70*sinf((t*.35f+2.6f)*.55f),205,50,(V){1.f,.2f,.4f},.028f*gl,mk);
   /* two searchlights cut through the haze */
   for(int q=0;q<2;q++){float ax=q?820:205,ay=q?205:330,an=-1.57f+(q?-.35f:.30f)+.32f*sinf(t*.23f+q*2);float dx=cosf(an),dy=sinf(an);for(int y=0;y<(int)ay;y++)for(int x=0;x<SW;x++){float rx=x-ax,ry=y-ay,l=rx*dx+ry*dy;if(l<0)continue;float w=fabsf(rx*dy-ry*dx)/(3+l*.055f);if(w>1)continue;float I=.022f*(1-w*w)*expf(-l/260.f);V*p=&B[y*SW+x];p->r+=.6f*I;p->g+=.85f*I;p->b+=I;}}
  }
  for(int i=0;i<nc;i++){C*c=&cars[i];float u=fmodf(c->ph+t*c->sp,1.f);float x=c->x0+(c->x1-c->x0)*u,y=c->y0+(c->y1-c->y0)*u+2.5f*sinf(t*.7f+i);float z=c->sz;int far=c->deep;float*mm=far?mk:nearm;V hd={.95f,.90f,.74f},tl={1.f,.09f,.035f};V col=c->white?hd:tl;float I=far?.62f:.42f;float rad=far?2.2f:4.2f;float gap=far?1.7f:5.f;
    for(int s=-1;s<=1;s+=2){lamp(B,x+s*gap,y,rad,col,I,mm);lamp(M,x+s*gap,y,rad*.45f,col,I*3,mm);lamp(S,x+s*gap,y,1.4f,col,I*12,mm);}
    glow(B,x,y,far?9:22,col,far?.05f:.075f,mm);{float sx=(c->x1-c->x0),sy=(c->y1-c->y0),sl=sqrtf(sx*sx+sy*sy);for(int k=1;k<(far?9:16);k++)lamp(B,x-sx/sl*k*1.6f,y-sy/sl*k*1.6f,rad*.6f,col,I*.10f*(1-k/16.f),mm);}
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
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){V c=F[y*W+x];float ex=1.95f;float e=ss(0,90,x)*ss(0,90,W-1-x);ex*=.55f+.45f*e;ex*=1-.25f*ss(.75,1.,(float)y/H);float n=(hs(x+f*131,y+f*57)-.5f)*1.6f;float v[3]={c.r,c.g,c.b};for(int k=0;k<3;k++){float q=1-expf(-cl(v[k]-.0045f,0,99)*ex);q=powf(q,1/2.2f);q=q*(.62f+.38f*ss(0,.55f,q));q=q*255*.86f+(float[]){4,7,10}[k]*(1-q)+n;out[(y*W+x)*3+k]=cl(q,0,255);}}
  fwrite(out,1,W*H*3,stdout);
 }}
