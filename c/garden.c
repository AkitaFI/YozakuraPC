// Original 3D title garden. All artwork and lighting are generated locally.
// One static scene, reflected geometry under the pond, and a procedural sky.
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef Vector3 P;
typedef unsigned int RGB;
#define V(x,y,z) ((P){(x),(y),(z)})
#define TAU_G 6.28318530718f
#define MAP_N 1024
enum { SKY, LAND, BRIDGE, TEMPLE, FAR1, FAR2, FAR3, TREE, LEAF1, LEAF2, LEAF3, LIGHTS,
       WIND0, WIND1, WIND2, WIND3, GROUPS };
enum { FLAT, TIMBER, ROCK, TILE, MOSS, PETAL, LIT, BLOOM, DRIFT, GLOW, REED };
typedef struct { P p,extra; Color c; float kind,t; } GV;
typedef struct { GV *v; int n,cap; Mesh mesh; } Batch;
static Batch parts[GROUPS];
static Material material;
static int batch,mode,initialized;
static int simpleMaterial, noShadowMap;
int garden_limited(void) { return simpleMaterial || noShadowMap; }
static unsigned random_state;
static unsigned char *shadow;
static int uStage,uEye,uFront,uRight,uUp,uQuality,uTime,uMore;
static int uTrace, traceSun;
// Eleven flowering branch volumes per foreground tree, in generation order.
// The canopy radii and centers come from the mesh generator (no second RNG).
static Vector4 canopy[6*11];
static int canopyCount;
int garden_trace(void) { return traceSun; }
void garden_rt(int enabled) { traceSun=enabled!=0; }
static float randg(void) {
    random_state = random_state*1664525u + 1013904223u;
    return (float)(random_state >> 8)*(1.0f/16777216.0f);
}
static float rr(float a,float b) {return a+(b-a)*randg();}
static P add(P a,P b) {return Vector3Add(a,b);}
static P mul(P a,float s) {return Vector3Scale(a,s);}
static P sub(P a,P b) {return Vector3Subtract(a,b);}
static P mixp(P a,P b,float f) {return Vector3Lerp(a,b,f);}
static P shift(P a,float x,float y,float z) {return add(a,V(x,y,z));}
static int sat(float f) {return (int)fmaxf(0.f,fminf(255.f,f+.5f));}
static RGB ink(RGB c,float v) {
    return (sat((c>>16)*v)<<16)|(sat((c>>8&255)*v)<<8)|sat((c&255)*v);
}
static RGB blend(RGB a,RGB b,float v) {
    float f=1-v;
    return (sat((a>>16)*f+(b>>16)*v)<<16)|(sat((a>>8&255)*f+(b>>8&255)*v)<<8)|sat((a&255)*f+(b&255)*v);
}
static void vertex(P p,P extra,RGB col,float t) {
    Batch *b=parts+batch;
    if (b->n==b->cap) {
        b->cap=b->cap?b->cap*2:2048;
        b->v=(GV*)realloc(b->v,b->cap*sizeof(GV));
    }
    GV *v=b->v+b->n++;
    v->p=p; v->extra=extra; v->kind=(float)mode; v->t=t;
    v->c=(Color){(unsigned char)(col>>16),(unsigned char)(col>>8&255),(unsigned char)(col&255),255};
}
static void tri(P a,P b,P c,RGB col) {
    vertex(a,V(0,0,0),col,0); vertex(b,V(0,0,0),col,0); vertex(c,V(0,0,0),col,0);
}
static void quad(P a,P b,P c,P d,RGB col) {
    tri(a,b,c,col); tri(c,d,a,col);
}
static void sprite(P center,float size,RGB col,float seed) {
    static const int corner[6][2]={{-1,-1},{1,-1},{1,1},{1,1},{-1,1},{-1,-1}};
    for (int i=0;i<6;i++) vertex(center,V((float)corner[i][0],(float)corner[i][1],size),col,seed);
}
static void box(P c,float w,float h,float d,RGB col) {
    w*=.5f; h*=.5f; d*=.5f;
    P a=shift(c,-w,-h,d), b=shift(c,w,-h,d), e=shift(c,-w,-h,-d), f=shift(c,w,-h,-d);
    P aa=shift(a,0,h*2,0), bb=shift(b,0,h*2,0), ee=shift(e,0,h*2,0), ff=shift(f,0,h*2,0);
    quad(a,b,bb,aa,col);quad(e,f,ff,ee,ink(col,.88f));
    quad(aa,bb,ff,ee,ink(col,1.24f));quad(a,b,f,e,ink(col,.64f));
    quad(a,aa,ee,e,ink(col,1.1f));quad(b,bb,ff,f,ink(col,.79f));
}
static void rod(P a,P b,float r1,float r2,int sides,RGB col) {
    P n=Vector3Normalize(sub(b,a));
    P u=Vector3Normalize(Vector3CrossProduct(n,fabsf(n.y)>.90f?V(0,0,1):V(0,1,0)));
    P w=Vector3CrossProduct(n,u);
    P from=add(a,mul(u,r1)),to=add(b,mul(u,r2));
    for(int i=1;i<=sides;i++) {
        float ang=i*TAU_G/sides;
        P dir=add(mul(u,cosf(ang)),mul(w,sinf(ang)));
        P x=add(a,mul(dir,r1)),y=add(b,mul(dir,r2));
        float shade=.9f + .18f*dir.y-.14f*dir.x-.105f*dir.z;
        quad(from,x,y,to,ink(col,shade));
        if (r2>.001f) tri(to,y,b,ink(col,1.12f));
        if (r1>.001f) tri(from,x,a,ink(col,.69f));
        from=x;to=y;
    }
}
static void pole(P a,float h,float r1,float r2,int sides,RGB c) {rod(a,shift(a,0,h,0),r1,r2,sides,c);}
// Broad angular volumes with individually tinted, irregular facets.
static void mound(P p,P r,int n,int levels,float scatter,RGB c) {
    P ring[2][20];
    float offset=rr(0,TAU_G);
    for(int l=0;l<=levels;l++) {
        float a=(float)l/levels*PI-PI*.5f;
        float y=sinf(a),xz=cosf(a);
        for(int i=0;i<n;i++) {
            float angle=TAU_G*i/n+offset+l*.32f;
            float k=xz*rr(1-scatter,1+scatter);
            ring[l%2][i]=shift(p,cosf(angle)*r.x*k,r.y*(y+rr(-scatter,scatter)*xz*.5f),sinf(angle)*r.z*k);
        }
        if(l) for(int i=0;i<n;i++) {
            int j=(i+1)%n;
            float h=(float)(l-.5f)/levels;
            float s=.69f+.44f*h-.1f*cosf(TAU_G*(i+.5f)/n+offset+l*.32f);
            RGB m=ink(c,s*rr(.94f,1.04f));
            P a0=ring[1-l%2][i],b0=ring[1-l%2][j],a1=ring[l%2][i],b1=ring[l%2][j];
            if (l!=1) tri(a0,b0,b1,m);
            if (l!=levels) tri(a0,b1,a1,ink(m,rr(.94f,1.06f)));
        }
    }
}
static void rock(P at,float r) {
    mode=ROCK;
    mound(at,V(r,rr(.49f,.96f)*r,rr(.63f,1.1f)*r),7,4,.21f,blend(0x343246,0x797080,randg()));
}
static void lamp(P p,float s,int stone) {
    int old=batch;
    RGB dark=stone?0x555363:0x452537;
    mode=stone?ROCK:TIMBER;
    if(stone) {
        box(shift(p,0,.10f*s,0),s*.76f,s*.19f,s*.76f,dark);
        pole(shift(p,0,.16f*s,0),s*.73f,s*.22f,s*.14f,6,dark);
        box(shift(p,0,.86f*s,0),s*.67f,s*.12f,s*.67f,0x7b6b72);
        p.y+=s*.91f;
    }
    box(shift(p,0,.025f*s,0),s*.45f,s*.07f,s*.45f,dark);
    mode=LIT;
    box(shift(p,0,.27f*s,0),.35f*s,.42f*s,.35f*s,0xffcc79);
    mode=TIMBER;
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2)
        box(shift(p,.183f*s*i,.27f*s,.183f*s*j),.037f*s,.5f*s,.037f*s,dark);
    box(shift(p,0,.26f*s,0),.39f*s,.025f*s,.39f*s,dark);
    box(shift(p,0,.49f*s,0),.54f*s,.07f*s,.54f*s,dark);
    pole(shift(p,0,.52f*s,0),s*.18f,.46f*s,.11f*s,4,dark);
    pole(shift(p,0,.69f*s,0),.12f*s,.07f*s,.035f*s,6,0x946542);
    if(old==BRIDGE||old==LAND||old==TEMPLE) {
        batch=LIGHTS; mode=GLOW;
        sprite(shift(p,0,.27f*s,.22f*s),1.14f*s,0xff9b44,rr(0,6));
        batch=old; mode=TIMBER;
    }
}


static void sakura(P root,float size,float lean,int distant) {
    int old=batch;
    batch=distant?old:TREE;
    mode=TIMBER;
    P a=shift(root,lean*.32f*size,.275f*size,.03f*size);
    P b=shift(root,lean*.23f*size,.43f*size,-.034f*size);
    P c=shift(root,lean*.58f*size,.59f*size,.012f*size);
    RGB bark=blend(0x301e33,0x583142,randg());
    pole(root,.16f*size,.091f*size,.048f*size,7,bark);
    rod(root,a,.061f*size,.043f*size,8,bark);
    rod(a,b,.046f*size,.037f*size,7,bark);rod(b,c,.037f*size,.031f*size,7,bark);
    for(int branch=0;branch<(distant?7:11);branch++) {
        float theta=branch*2.39996f+size*.4f;
        float len=(branch==10?.08f:rr(.25f,.47f));
        P start=(branch<3)?a:(branch<6?b:c);
        float y=(branch==10?.97f:rr(.58f,.83f))+.017f*branch;
        P end=shift(root,(cosf(theta)*len+lean)*size,y*size,sinf(theta)*len*.85f*size);
        P bend=shift(mixp(start,end,.57f),.03f*size,-rr(.02f,.11f)*size,.02f*size);
        mode=TIMBER;
        rod(start,bend,.023f*size,.014f*size,5,bark);
        rod(bend,end,.015f*size,.004f*size,5,bark);
        float rad=rr(.171f,.245f)*size;
        if(!distant && canopyCount<6*11)
            canopy[canopyCount++]=(Vector4){end.x,end.y,end.z,rad*1.21f};
        RGB base=blend(0xbe527e,0xffabc0,rr(.22f,.97f));
        mode=PETAL;
        mound(end,V(rad*1.21f,rad*.62f,rad),distant?6:9,4,.23f,base);
        if(distant) continue;
        for(int q=0;q<6;q++) {
            batch=q<3?TREE:q<5?LEAF1:LEAF2;
            float phi=TAU_G*q/6+rr(-.42f,.42f);
            P tuft=shift(end,cosf(phi)*rad*rr(.62f,1.19f),rr(-.49f,.45f)*rad,sinf(phi)*rad);
            float r=rad*rr(.35f,.69f);
            mode=TIMBER;
            if(q%2==0) rod(bend,tuft,.009f*size,.003f*size,4,bark);
            mode=PETAL;
            RGB puff=blend(base,tuft.y>end.y?0xffcfcb:0xab3d72,rr(.15f,.65f));
            mound(tuft,V(r*1.16f,r*.74f,r),6,3,.28f,puff);
            for(int j=0;j<26;j++) {
                batch=j<5?LEAF1:j<14?LEAF2:LEAF3;mode=BLOOM;
                float xx=rr(-1,1),yy=rr(-1,1),zz=rr(-1,1);
                P v=Vector3Normalize(V(xx,yy,zz));
                P at=shift(tuft,v.x*r*1.17f,v.y*r*.72f,v.z*r);
                RGB petal=blend(puff,yy>-.28f?0xffded2:0xe484a0,rr(.25f,.94f));
                sprite(at,size*rr(.008f,.024f),petal,rr(0,6));
            }
        }
        batch=TREE;
    }
    batch=old;
}
static void conifer(P p,float h,RGB c) {
    mode=TIMBER; pole(p,h,.045f*h,.012f*h,5,0x302338);
    mode=MOSS;
    for (int k=0;k<4;k++) {
        float r=(.236f-k*.039f)*h;
        pole(shift(p,0,h*(.17f+.166f*k),0),h*.38f,r,.006f*h,7,ink(c,.77f+.081f*k));
    }
}
static void torii(P p,float s) {
    batch=BRIDGE;mode=TIMBER;
    for(int i=-1;i<=1;i+=2) {
        P foot=shift(p,s*i*1.64f,0,0);
        P head=shift(p,s*i*1.49f,s*4.13f,0);
        rod(foot,head,s*.193f,s*.155f,12,0xc7382f);
        pole(foot,s*.52f,.22f*s,.217f*s,12,0x282135);
        pole(shift(foot,0,s*.51f,0),.077f*s,.224f*s,.224f*s,12,0xd69647);
        pole(shift(foot,0,.02f*s,0),.16f*s,.29f*s,.25f*s,8,0x695457);
        box(shift(head,0,-.12f*s,0),.526f*s,.168f*s,.48f*s,0x602133);
        box(shift(head,0,-.04f*s,0),.47f*s,.11f*s,.42f*s,0xe1a65d);
    }
    box(shift(p,0,3.17f*s,0),4.61f*s,.215f*s,.249f*s,0xe1432b);
    box(shift(p,0,3.23f*s,0),4.7f*s,.055f*s,.28f*s,0xff8050);
    for (int i=0;i<18;i++) {
        float u=(i-9.f)/9.f,v=u+1.f/9.f;
        P a=shift(p,2.73f*u*s,(4.13f+.31f*u*u*u*u)*s,0);
        P b=shift(p,2.73f*v*s,(4.13f+.31f*v*v*v*v)*s,0);
        rod(a,b,.243f*s,.243f*s,8,0xcf3529);
        rod(shift(a,0,s*.2f,0),shift(b,0,s*.2f,0),.219f*s,.219f*s,8,0x292134);
        rod(shift(a,0,s*.145f,.211f*s),shift(b,0,s*.145f,.211f*s),.019f*s,.019f*s,4,0xd49545);
        a=shift(p,u*1.55f*s,(2.77f+.32f*u*u)*s,.05f*s);
        b=shift(p,v*1.55f*s,(2.77f+.32f*v*v)*s,.05f*s);
        rod(a,b,.034f*s,.034f*s,5,0xcd9c53);
        if(i%4==3){
            P q=shift(a,0,-.10f*s,0);
            for(int j=0;j<3;j++) {
                P q2=shift(q,(j%2?-.09f:.064f)*s,-.10f*s,.01f*s);
                quad(q,q2,shift(q2,.078f*s,0,0),shift(q,.078f*s,0,0),0xffdfbb);
                q=q2;
            }
        }
    }
    box(shift(p,0,3.65f*s,.065f*s),.59f*s,.85f*s,.2f*s,0xcb945a);
    box(shift(p,0,3.65f*s,.185f*s),.49f*s,.739f*s,.08f*s,0x28213c);
    for(int i=0;i<5;i++){
        float a=TAU_G*i/5;
        P mid=shift(p,0,3.65f*s,.236f*s);
        P e=shift(mid,.16f*s*cosf(a),.16f*s*sinf(a),0);
        rod(mid,e,.024f*s,.046f*s,5,0xf6bc65);
    }
}
static P bridge_point(float u,float side) {
    return V(-8.5f+11.8f*u+.305f*side,.46f+4.f*u*(1-u)*1.05f,4.4f-3.9f*u+.924f*side);
}
static void bridge(void) {
    batch=BRIDGE;mode=TIMBER;
    int count=56;
    for(int i=0;i<count;i++) {
        float u0=(float)i/count,u1=(float)(i+1)/count;
        P a=bridge_point(u0,-1),b=bridge_point(u0,1),c=bridge_point(u1,1),d=bridge_point(u1,-1);
        quad(a,b,c,d,ink(0x905148,rr(.88f,1.13f)));
        quad(shift(a,0,-.022f,0),a,b,shift(b,0,-.022f,0),0x452032);
        for(int side=-1; side<=1; side+=2) {
            P f=bridge_point(u0,(float)side),t=bridge_point(u1,(float)side);
            quad(f,t,shift(t,0,-.24f,0),shift(f,0,-.24f,0),0x682336);
            rod(shift(f,0,-.17f,0),shift(t,0,-.17f,0),.039f,.039f,5,0xe35a32);
            rod(shift(f,0,.75f,0),shift(t,0,.75f,0),.069f,.069f,6,0xd84628);
            rod(shift(f,0,.29f,0),shift(t,0,.29f,0),.042f,.042f,4,0xa72a28);
            if(i%2==0) pole(f,.73f,.027f,.027f,4,0xb63426);
            if (i%7==0) {
                box(shift(f,0,.426f,0),.142f,.96f,.142f,0xd9432b);
                box(shift(f,0,.88f,0),.178f,.078f,.178f,0x382037);
                if(i%14==0) lamp(shift(f,0,.91f,0),.54f,0);
                else pole(shift(f,0,.93f,0),.125f,.082f,.021f,6,0xba904e);
            }
            if(i==7||i==49) pole(shift(f,0,-f.y-.1f,0),f.y,.125f,.11f,8,0x572333);
        }
    }
}
static void roof(P p,float w,float d,float rise) {
    mode=TILE;
    for(int side=-1;side<=1;side+=2)for(int s=0;s<2;s++) {
        P rows[2][16];
        for (int j=0;j<=5;j++) {
            float v=(float)j/5;
            for(int i=0;i<=14;i++) {
                float u=(i-7.f)/7.f;
                float up=rise*(.26f*u*u*u*u*(1-v)+v*v*.78f+v*.22f);
                float edge=side*(1-v),x=u*w*(1-v*.83f),z=edge*d;
                P pt=shift(p,s?edge*w:x,up,s?u*d*(1-v*.83f):z);
                rows[j%2][i]=pt;
                if(i) {
                    P prev=rows[j%2][i-1];
                    if(j) {
                        P a=rows[1-j%2][i-1],b=rows[1-j%2][i];
                        quad(prev,pt,b,a,ink(0x38364b,.88f+.046f*j+.05f*(i%2)));
                        rod(b,pt,.019f,.019f,4,0x675a6a);
                    } else {
                        rod(prev,pt,.066f,.066f,6,0x272238);
                        rod(shift(prev,0,-.078f,0),shift(pt,0,-.078f,0),.047f,.047f,4,0xb07854);
                    }
                }
            }
        }
    }
    pole(shift(p,0,rise-.012f,0),.28f,.15f,.08f,8,0xc8934d);
}
static void estate(P p,float scale,int stories) {
    for(int i=0;i<stories;i++) {
        float w=scale*(1.84f-.19f*i), d=w*.84f;
        float h=scale*(i==0?1.37f:.98f);
        mode=TIMBER;
        box(shift(p,0,h*.5f,0),w*2,h,d*2,0x642937);
        box(shift(p,0,h*.06f,0),w*2.3f,.12f,d*2.33f,0x342333);
        for(int side=-1;side<=1;side+=2)for(int j=0;j<7;j++) {
            float u=(j-3.f)/3.65f;
            mode=LIT;
            RGB light=blend(0xbb5542,0xffc875,rr(.43f,.97f));
            box(shift(p,w*u,h*.51f,side*(d+.014f)),w*.211f,h*.59f,.029f,light);
            box(shift(p,side*(w+.014f),h*.51f,d*u),.029f,h*.59f,d*.211f,light);
            mode=TIMBER;
            box(shift(p,w*u,h*.51f,side*(d+.038f)),.02f,h*.63f,.031f,0x602a32);
            box(shift(p,side*(w+.039f),h*.51f,d*u),.03f,h*.65f,.02f,0x602a32);
        }
        for (int k=0;k<3;k++)
            box(shift(p,0,h*(.2f+.30f*k),0),w*2+.091f,.052f,d*2+.09f,0x7b3537);
        p.y+=h;
        roof(p,w*1.42f,d*1.47f,scale*1.12f);
        p.y+=scale*.64f;
    }
    pole(p,scale*1.94f,.058f,.012f,8,0x593147);
    for(int i=0;i<5;i++)pole(shift(p,0,scale*(.48f+.18f*i),0),.08f,scale*(.2f-.02f*i),.04f,7,0xb57d4d);
}


static void island(P c,float rx,float rz,float h,RGB col) {
    mode=MOSS;
    P edge[2][28];
    for(int n=0;n<4;n++) {
        for(int i=0;i<28;i++) {
            float a=i*TAU_G/28;
            float rad=(n==0?1.06f:n==1?.97f:n==2?.82f:0.f)*(1+.045f*sinf(5*a)+.043f*cosf(3*a));
            float high=n==0?-.35f:n==1?.15f:n==2?.98f:1.f;
            edge[n%2][i]=shift(c,rx*cosf(a)*rad,h*high,rz*sinf(a)*rad);
        }
        if(n)for(int i=0;i<28;i++){
            int j=(i+1)%28;
            quad(edge[(n-1)%2][i],edge[(n-1)%2][j],edge[n%2][j],edge[n%2][i],
                 ink(col,(n==1?.61f:n==2?.83f:1.f)*rr(.94f,1.05f)));
        }
    }
}
static void shore(P c,float rx,float rz,float h,int stones) {
    island(c,rx,rz,h,0x515350);
    for(int i=0;i<stones;i++) {
        float a=rr(0,TAU_G);
        P p=shift(c,rx*.96f*cosf(a),.07f,rz*.955f*sinf(a));
        float r=rr(.19f,.63f);
        rock(p,r);
        for(int j=0;j<13;j++) {
            batch=j<4?LEAF1:j<9?LEAF2:LEAF3;
            mode=REED;
            P e=shift(p,rr(-.45f,.45f),.081f,rr(-.37f,.37f));
            for(int k=0;k<5;k++) {
                float w=rr(.014f,.045f);
                P tip=shift(e,rr(-.22f,.22f),rr(.19f,.66f),rr(-.11f,.11f));
                tri(shift(e,-w,0,-.01f),shift(e,w,0,.01f),tip,blend(0x34473c,0x938454,randg()));
            }
        }
        batch=LAND;
    }
}
static void make_garden(void) {
    batch=SKY;mode=FLAT;
    quad(V(-1,-1,0),V(1,-1,0),V(1,1,0),V(-1,1,0),0xffffff);
    batch=LAND;
    shore(V(8.2f,0,-1.4f),6.95f,5.94f,.46f,90);
    shore(V(-12.4f,0,1.31f),6.5f,6.04f,.49f,75);
    shore(V(7.75f,0,8.79f),4.27f,3.04f,.55f,42);
    shore(V(-8.24f,0,9.02f),4.15f,3.98f,.51f,49);
    for(int i=0;i<14;i++){
        mode=ROCK;
        box(V(4.48f+i*.22f,.437f+i*.019f,-.58f-i*.51f),2.75f,.1f,.487f,ink(0x776772,rr(.84f,1.06f)));
    }
    for (int i=0;i<11;i++) {
        P p=V(rr(-18,17),-.17f,rr(-24,-15));
        mode=MOSS; mound(p,V(rr(4,10),rr(1.75f,4.4f),rr(4.9f,8.1f)),11,5,.24f,0x493954);
    }
    lamp(V(3.05f,.42f,1.48f),1.14f,1);
    lamp(V(6.52f,.44f,1.62f),1.39f,1);
    lamp(V(-5.14f,.45f,7.85f),1.33f,1);
    lamp(V(5.09f,.47f,7.69f),1.44f,1);
    bridge();
    torii(V(4.68f,.48f,-.17f),1.21f);
    batch=TEMPLE;
    island(V(13.8f,0,-12.4f),9.88f,7.34f,2.8f,0x453948);
    island(V(2.8f,0,-15.2f),6.33f,5.2f,2.31f,0x433d4c);
    estate(V(1.92f,2.26f,-15.68f),1.08f,4);
    estate(V(18.2f,2.76f,-11.42f),1.36f,1);
    for(int i=0;i<3;i++) {
        batch=FAR1+i;
        for(int j=0;j<29;j++) {
            float x=rr(-38,41),z=rr(-28,-19)-i*3.61f;
            conifer(V(x,.51f,z),rr(2.6f,6.8f),blend(0x302c42,0x54435e,randg()));
        }
        for(int j=0;j<6;j++)
            sakura(V(rr(-25,22),.74f,rr(-21,-16)),rr(3.45f,5.64f),rr(-.19f,.19f),1);
    }
    batch=FAR2;
    estate(V(-15.5f,1.65f,-15.7f),1.36f,2);
    batch=LAND;
    sakura(V(10.53f,.35f,.48f),5.89f,-.09f,0);
    sakura(V(6.92f,.45f,-4.23f),4.53f,.21f,0);
    sakura(V(-8.8f,.38f,1.62f),6.55f,.15f,0);
    sakura(V(-10.33f,.4f,-2.1f),5.1f,.38f,0);
    sakura(V(-6.78f,.45f,8.19f),5.01f,.105f,0);
    sakura(V(7.43f,.41f,8.47f),4.64f,-.094f,0);
    for(int k=0;k<4;k++) {
        batch=WIND0+k; mode=DRIFT;
        for(int j=0;j<(k+1)*42;j++)
           sprite(V(rr(-11,11),rr(.04f,8.34f),rr(-3.4f,9.5f)),rr(.019f,.043f),blend(0xffafbb,0xffe3d7,randg()),rr(.5f,6.21f));
    }
}
// The static sun permits a single CPU-built light-space height image. The
// fragment shader filters this data at different radii and sample counts.
static P lightpos(P p) {return V((p.x+.51f*p.y+24.f)*MAP_N/48.f,(p.z+1.41f*p.y+27.f)*MAP_N/48.f,p.y*15.9f);}
static void shadow_tri(P a,P b,P c) {
    a=lightpos(a);b=lightpos(b);c=lightpos(c);
    int x0=(int)fmaxf(0,fminf(a.x,fminf(b.x,c.x))),y0=(int)fmaxf(0,fminf(a.y,fminf(b.y,c.y)));
    int x1=(int)fminf(MAP_N-1,fmaxf(a.x,fmaxf(b.x,c.x))),y1=(int)fminf(MAP_N-1,fmaxf(a.y,fmaxf(b.y,c.y)));
    P e=sub(b,a),f=sub(c,a);
    float det=e.x*f.y-f.x*e.y;
    if(fabsf(det)<.001f) return;
    for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++){
        float dx=x+.5f-a.x,dy=y+.5f-a.y;
        float u=(dx*f.y-dy*f.x)/det,v=(dy*e.x-dx*e.y)/det;
        if(u>=0&&v>=0&&u+v<=1) {
            unsigned char d=(unsigned char)sat(a.z+u*e.z+v*f.z);
            if(d>shadow[y*MAP_N+x])shadow[y*MAP_N+x]=d;
        }
    }
}
static void upload(int index) {
    Batch *b=parts+index;
    if(!b->n)return;
    Mesh *m=&b->mesh;
    m->vertexCount=b->n;m->triangleCount=b->n/3;
    m->vertices=(float*)MemAlloc(b->n*sizeof(P));
    m->normals=(float*)MemAlloc(b->n*sizeof(P));
    m->colors=(unsigned char*)MemAlloc(b->n*sizeof(Color));
    m->texcoords=(float*)MemAlloc(b->n*2*sizeof(float));
    for(int i=0;i<b->n;i++) {
        GV *v=&b->v[i];
        memcpy(m->vertices+i*3,&v->p,sizeof(P));
        memcpy(m->normals+i*3,&v->extra,sizeof(P));
        memcpy(m->colors+4*i,&v->c,sizeof(Color));
        m->texcoords[i*2]=v->kind;m->texcoords[i*2+1]=v->t;
        if(shadow&&i%3==0&&(index==LAND||index==BRIDGE||index==TREE||index==TEMPLE)&&v->kind!=LIT)
            shadow_tri(v->p,v[1].p,v[2].p);
    }
    free(b->v);b->v=NULL;
    UploadMesh(m,false);
    MemFree(m->vertices);m->vertices=NULL;MemFree(m->normals);m->normals=NULL;
    MemFree(m->colors);m->colors=NULL;MemFree(m->texcoords);m->texcoords=NULL;
}

static const char *garden_vs =
"#version 330\n"
"in vec3 vertexPosition; in vec3 vertexNormal; in vec4 vertexColor; in vec2 vertexTexCoord;\n"
"uniform mat4 mvp; uniform vec3 eye,rightV,upV,front; uniform float seconds; uniform int stage;\n"
"uniform vec4 quality,more;\n"
"out vec3 pos; out vec3 paint; out vec2 uv; flat out float kind; flat out float seed;\n"
"void main(){\n"
" vec3 p=vertexPosition; paint=vertexColor.rgb; kind=vertexTexCoord.x; seed=vertexTexCoord.y; uv=vertexNormal.xy;\n"
" if(stage==0){uv=p.xy;pos=p;gl_Position=vec4(uv,.999999,1.);return;}\n"
" if(kind==7.||kind==8.||kind==9.){\n"
"  if(kind==8.){float q=seconds*(.72+seed*.056)+seed*3.;p.x=mod(p.x+seconds*.39+sin(q)*.53+11.,22.)-11.;\n"
"      p.y=mod(p.y-.31*seconds+sin(q*.67)*.29,8.34);p.z+=cos(q*.89)*.41;}\n"
"  p+=(rightV*uv.x+upV*uv.y)*vertexNormal.z;\n"
" }else if(kind==10.){p.x+=sin(seconds*1.37+p.x*2.+p.z)*.036*clamp(p.y*.97,0.,1.);}\n"
" if(stage==1){p.y=-p.y;float t=seconds;float ry=p.y;float w=.011*sin(p.x*6.2+ry*15.1+t*1.8)+.008*cos(ry*31.+p.z*4.+t*1.2);\n"
" p.x+=w*min(abs(ry)*3.,1.);p.y+=w*.63;}\n"
" pos=p;gl_Position=mvp*vec4(p,1.);\n"
"}\n";
static const char *garden_fs =
"#version 330\n"
"in vec3 pos; in vec3 paint; in vec2 uv; flat in float kind; flat in float seed;out vec4 finalColor;\n"
"uniform vec3 eye,front,rightV,upV; uniform int stage; uniform float seconds;\n"
"uniform sampler2D texture0; uniform vec4 quality,more;\n"
"uniform int traceSun; uniform vec4 canopy[66];\n"
"float sat(float v){return clamp(v,0.,1.);}\n"
"float hash(vec2 p){vec3 q=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}\n"
"float gardenNoise(vec2 p){vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f);return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);}\n"
"float fb(vec2 p){float f=.56*gardenNoise(p)+.28*gardenNoise(p*2.12+4.);if(quality.w>0.5)f+=.13*gardenNoise(p*4.1-12.);if(quality.w>1.5)f+=.065*gardenNoise(p*8.7+2.);return f;}\n"
"const vec3 sun=vec3(-.146,.183,-.972);\n"
"vec3 skies(vec3 ray){\n"
" float y=max(0.,ray.y); float d=length(ray-sun);\n"
" vec3 v=mix(vec3(1.,.62,.47),vec3(.87,.421,.526),smoothstep(0.,.255,y));\n"
" v=mix(v,vec3(.267,.222,.49),smoothstep(.125,.54,y));\n"
" v=mix(v,vec3(.11,.128,.32),smoothstep(.53,.875,y));\n"
" v+=vec3(.409,.235,.092)*exp(-4.9*d)+vec3(.122,.093,.073)*exp(-16.*d);\n"
" vec2 c=ray.xy/max(.54,-ray.z);c.x+=seconds*.0027;\n"
" float a=fb(c*vec2(2.8,14.3)+vec2(3.,5.))-y*.08;\n"
" float b=fb(c*vec2(4.5,39.)+vec2(8.3,-6.));\n"
" float mist=smoothstep(.475,.708,a*.77+b*.37)*smoothstep(.04,.32,y);\n"
" v=mix(v,mix(vec3(1.,.754,.60),vec3(.54,.284,.497),sat((a-.51)*3.9+y*.75)),mist*.88);\n"
" if(more.z>.5&&y>.22){vec2 sc=c*vec2(130.,125.);float star=hash(floor(sc));float k=length(fract(sc)-.5);\n"
" v+=vec3(.89,.78,.73)*smoothstep(.982,1.,star)*(1.-smoothstep(.02,.166,k))*smoothstep(.22,.46,y)*(.72+.24*sin(seconds+star*713.));}\n"
" v=mix(v,vec3(1.,.953,.758),1.-smoothstep(.061,.0628,d));\n"
" v+=vec3(.123,.115,.072)*exp(-21.*abs(d-.061));\n"
" for(int i=0;i<4;i++){float f=float(i); if(f>more.y+.9)break;\n"
"  float u=ray.x/max(.53,-ray.z)*3.7+f*22.8;\n"
"  float h=.021+.15*gardenNoise(vec2(u,65.))+gardenNoise(vec2(u*4.2,18.))*.043+gardenNoise(vec2(u*23.,8.))*.008-.021*f;\n"
"  h+=.11*abs(ray.x);h-=.065*exp(-11.*abs(ray.x+.146));\n"
"  vec3 col=mix(vec3(.736,.379,.497),vec3(.31,.233,.414),f*.25)+vec3(.164,.11,.064)*exp(-4.*d);\n"
"  col=mix(col,vec3(.997,.626,.531),.46*sat((h-y)*6.));v=mix(v,col,1.-smoothstep(h-.0011,h+.0011,y));}\n"
" return v;\n"
"}\n"
// Analytical primary visibility ray to the sun. Sky-facing boxes are tested
// by the slab method. The penumbra grows with blocker/receiver separation.
"float rayBox(vec3 ro,vec3 invD,vec3 b){\n"
" vec3 m=-ro*invD,k=abs(invD)*b,lo=m-k,hi=m+k;\n"
" float enter=max(max(lo.x,lo.y),lo.z),leave=min(min(hi.x,hi.y),hi.z);\n"
" if(enter<.038)return 0.;\n"
" float width=.011+min(.30,enter*.018);\n"
" float gap=leave-enter;\n"
" return smoothstep(-width,width,gap);\n"
"}\n"
"float sunVisibilityLoss(vec3 p){\n"
" if(p.z< -17.||p.z>16.||abs(p.x)>17.||p.y>10.)return 0.;\n"
" vec3 invD=1./sun;float loss=0.;\n"
// Occlusion by the temple, torii posts, lintels and the curved bridge deck.
" if(p.z> -13.9)loss=rayBox(p-vec3(1.92,5.55,-15.68),invD,vec3(1.79,3.28,1.53));\n"
" if(p.z>-.44&&p.x>1.&&p.x<10.){\n"
"  vec3 q=p-vec3(4.68,.48,-.17);\n"
"  loss=max(loss,rayBox(q-vec3(0.,5.12,0.),invD,vec3(3.24,.32,.23)));\n"
"  loss=max(loss,rayBox(q-vec3(0.,3.84,0.),invD,vec3(2.78,.14,.15)));\n"
"  q.x=abs(q.x)-1.89;vec3 side=vec3(sign(p.x-4.68),1.,1.);\n"
"  loss=max(loss,rayBox(q-vec3(0.,2.44,0.),invD*side,vec3(.212,2.44,.217)));\n"
" }\n"
" if(p.z>-.54&&p.y<1.64&&p.x<6.){\n"
"  vec2 axis=normalize(vec2(11.8,-3.9));vec2 perp=vec2(-axis.y,axis.x);\n"
"  vec2 o=p.xz-vec2(-8.5,4.4); vec3 q=vec3(dot(o,axis),p.y,dot(o,perp));\n"
"  vec3 dir=vec3(dot(sun.xz,axis),sun.y,dot(sun.xz,perp));\n"
"  float u=clamp((q.x-dir.x*q.z/dir.z)/12.427,0.,1.);\n"
"  loss=max(loss,rayBox(q-vec3(6.213,.34+4.2*u*(1.-u),0.),1./dir,vec3(6.21,.121,1.)));\n"
" }\n"
// Transform the ray to ellipsoid space. First reject a whole tree by its
// bounding sphere, then measure the chord through each overlapping crown.
" vec3 scale=vec3(1.,1.66,1.13);vec3 rd=normalize(sun*scale);\n"
" for(int tree=0;tree<6;tree++){\n"
"  if(loss>.995)break;\n"
"  vec3 off=(canopy[tree*11+10].xyz-p)*scale;\n"
"  float t=dot(off,rd);if(t< -6.||dot(off,off)-t*t>42.25)continue;\n"
"  for(int j=0;j<11;j++){\n"
"   vec4 blob=canopy[tree*11+j];vec3 a=(blob.xyz-p)*scale;\n"
"   float d=dot(a,rd),r=blob.w;if(d<.08)continue;\n"
"   float h=r*r-(dot(a,a)-d*d);float blur=.07+.033*max(d-r,0.);\n"
"   if(h< -blur*r)continue;\n"
"   float path=min(2.*sqrt(max(0.,h)),d+sqrt(max(0.,h)));\n"
"   float density=smoothstep(-blur*r,blur*r,h)*(.32+.48*min(1.,path));\n"
"   loss+=(1.-loss)*density;\n"
"  }\n"
" }\n"
" return loss;\n"
"}\n"
"float shade(vec3 p){\n"
" if(quality.y<0.)return 0.;vec2 s=(p.xz+vec2(.51,1.41)*p.y+vec2(24.,27.))/48.;\n"
" if(min(s.x,s.y)<.003||max(s.x,s.y)>.997)return 0.;\n"
" float h=p.y+.067;float z=0.;int taps=int(quality.y)*3+1;\n"
" for(int i=0;i<10;i++){if(i==taps)break;float a=float(i)*2.39996;\n"
"  vec2 delta=vec2(cos(a),sin(a))*sqrt(float(i))*.00081;\n"
"  float sampleH=textureLod(texture0,s+delta,max(0.,1.-quality.y)).r*16.04;\n"
"  z+=smoothstep(.015,.23,sampleH-h);}\n"
" float map=z/float(taps);if(traceSun==0)return map;\n"
" return max(map*.66,sunVisibilityLoss(p));\n"
"}\n"
"vec3 pond(vec3 c,vec3 ray){\n"
" float h=max(.001,-ray.y); vec2 r=ray.xz*eye.y/h+eye.xz;float t=seconds;\n"
" vec2 p=r*vec2(1.2,10.9);float w=gardenNoise(p+vec2(.32*t,.78*t));\n"
" if(quality.w>0.) w+=.46*gardenNoise(p*1.78-vec2(.4*t,.62*t));\n"
" float suntrail=exp(-24.*abs(ray.x+.146+(w-.67)*.103))*exp(-4.*abs(ray.y+.183));\n"
" float gloss=smoothstep(.73,1.02,w+.081*sin(r.y*5.6+t));\n"
" vec3 water=mix(vec3(.65,.334,.454),vec3(.12,.16,.308),smoothstep(.05,.48,h));\n"
" float occ=shade(vec3(r.x,0,r.y));\n"
" vec3 color=mix(water,c,quality.z<0.?0.:mix(.726,.48,sat(h*1.75)));\n"
" color*=.934+.071*w; color*=1.-.21*occ;\n"
" color+=gloss*vec3(.143,.083,.078)*(.36+.68*sat(h*5.));\n"
" color+=vec3(1.,.68,.315)*suntrail*(.22+1.3*gloss)*(1.-occ*.83);\n"
" return color;\n"
"}\n"
"void main(){\n"
" if(stage==0){vec3 ray=normalize(front+rightV*uv.x*more.x+upV*uv.y*more.w);\n"
"  vec3 base=skies(vec3(ray.x,abs(ray.y),ray.z));\n"
"  if(ray.y<0.)base=pond(base,ray);\n"
"  finalColor=vec4(base+(hash(gl_FragCoord.xy)-.5)/255.,1.);return;}\n"
" vec3 p=pos;if(stage==1){p.y=-p.y;if(p.y<.002)discard;}else if(p.y<.001)discard;\n"
" vec3 d=pos-eye;float depth=length(d);vec3 ray=d/depth;vec3 color=paint;\n"
" if(kind==9.){float r=length(uv);if(r>1.)discard;\n"
"  finalColor=vec4(paint,(.84+.05*sin(seconds*2.7+seed))*exp(-4.7*r)*(1.-smoothstep(.58,1.,r)));return;}\n"
" if(kind==7.){float ab=atan(uv.y,uv.x)+seed;if(length(uv)>.71+.21*cos(5.*ab))discard;color+=vec3(.09,.025,.02)*smoothstep(.42,.74,length(uv));}\n"
" if(kind==8.){float a=seconds*1.4+seed;vec2 pt=mat2(cos(a),sin(a),-sin(a),cos(a))*uv;\n"
"   if(length(pt*vec2(1.,1.48+.52*cos(seconds*1.19+seed)))>.89)discard;}\n"
" if(quality.x>.5&&kind<5.5){\n"
"   vec2 coord=p.xz+vec2(p.y*.241,p.y*.93);if(kind==1.)coord*=vec2(13.,2.6);else coord*=4.5;\n"
"   float variation=gardenNoise(coord)-.5;if(quality.x>1.5)variation+=.47*(gardenNoise(coord*3.93)-.5);\n"
"   if(quality.x>2.5)variation+=.23*(gardenNoise(coord*11.72)-.5);\n"
"   color*=1.+variation*(kind==1.?.13:.17);}\n"
" if(kind!=6.&&kind!=8.){float oc=shade(p);color*=mix(vec3(1.),traceSun!=0?vec3(.577,.608,.783):vec3(.653,.671,.809),oc);}\n"
" if(kind==6.)color+=vec3(.065,.028,.012)*sin(seconds*2.4+p.x);\n"
" if(quality.w>0.){float k=exp(-4.9*length(ray-sun));color+=vec3(.95,.46,.25)*k*.39;}\n"
" float fog=smoothstep(10.,54.+more.y*4.,depth);color=mix(color,vec3(.924,.483,.568),fog*.78);\n"
" if(stage==1){color=pond(color,ray);}\n"
" finalColor=vec4(color,1.);\n"
"}\n";


static int setup_lighting(void) {
    Shader shader=LoadShaderFromMemory(garden_vs,garden_fs);
    // A failed link can return raylib's default program with a freshly
    // allocated location table. The program belongs to raylib, the table to us.
    if(!IsShaderValid(shader)||shader.id==rlGetShaderIdDefault()) {
        if(shader.locs&&shader.locs!=rlGetShaderLocsDefault()) MemFree(shader.locs);
        return 0;
    }
    material.shader=shader;
    uStage=GetShaderLocation(material.shader,"stage");
    uEye=GetShaderLocation(material.shader,"eye");
    uFront=GetShaderLocation(material.shader,"front");
    uRight=GetShaderLocation(material.shader,"rightV");
    uUp=GetShaderLocation(material.shader,"upV");
    uQuality=GetShaderLocation(material.shader,"quality");
    uMore=GetShaderLocation(material.shader,"more");
    uTrace=GetShaderLocation(material.shader,"traceSun");
    uTime=GetShaderLocation(material.shader,"seconds");
    int trees=GetShaderLocation(shader,"canopy[0]");
    if(uStage<0||uEye<0||uFront<0||uRight<0||uUp<0||uQuality<0||uMore<0||
       uTrace<0||uTime<0||trees<0||shader.locs[SHADER_LOC_MATRIX_MVP]<0) {
        UnloadShader(shader);
        material.shader=(Shader){rlGetShaderIdDefault(),rlGetShaderLocsDefault()};
        return 0;
    }
    SetShaderValueV(shader,trees,canopy,SHADER_UNIFORM_VEC4,canopyCount);
    return 1;
}

void garden_init(void) {
    if(initialized) return;
    random_state=3377132u;
    canopyCount=0;
    make_garden();
    material=LoadMaterialDefault();
    simpleMaterial=!setup_lighting();
    if(!simpleMaterial) shadow=(unsigned char*)calloc(MAP_N*MAP_N,1);
    for(int i=0;i<GROUPS;i++)upload(i);
    noShadowMap=1;
    if(shadow) {
        Image im={shadow,MAP_N,MAP_N,1,PIXELFORMAT_UNCOMPRESSED_GRAYSCALE};
        Texture shadowmap=LoadTextureFromImage(im);
        if(IsTextureValid(shadowmap)) {
            GenTextureMipmaps(&shadowmap);
            SetTextureFilter(shadowmap,TEXTURE_FILTER_TRILINEAR);
            material.maps[MATERIAL_MAP_ALBEDO].texture=shadowmap;
            noShadowMap=0;
        }
        free(shadow);shadow=NULL;
    }
    initialized=1;
}
static void draw_part(int i) {
    if(parts[i].mesh.vertexCount)DrawMesh(parts[i].mesh,material,MatrixIdentity());
}
static void stage(int s){SetShaderValue(material.shader,uStage,&s,SHADER_UNIFORM_INT);}
static void draw_geometry(int distance,int foliage) {
    draw_part(LAND);draw_part(BRIDGE);draw_part(TEMPLE);draw_part(TREE);
    for(int i=0;i<distance;i++) draw_part(FAR1+i);
    for(int i=0;i<foliage;i++) draw_part(LEAF1+i);
}
void garden_draw(float time,float aspect,float fov,int textures,int shadows,int reflections,int shaders,int distance,int foliage,int effects,int motion) {
    if(!initialized)garden_init();
    float t=motion?time:0.f;
    Camera3D camera={0};
    camera.position=V(.48f*sinf(t*.107f),2.91f+.073f*sinf(t*.235f),14.05f+.19f*sinf(t*.137f));
    camera.target=V(.065f+.116f*sinf(t*.121f),1.54f+.046f*sinf(t*.171f),0.f);
    camera.up=V(0,1,0);
    camera.fovy=fov;camera.projection=CAMERA_PERSPECTIVE;
    if(simpleMaterial) {
        // Keep the camera, vertex-painted meshes, and the horizon if the
        // driver's compiler rejects the procedural sky and lighting shader.
        int offscreen=rlGetActiveFramebuffer()!=0;
        int w=offscreen?rlGetFramebufferWidth():GetScreenWidth();
        int h=offscreen?rlGetFramebufferHeight():GetScreenHeight();
        int horizon=(int)(h*(.5f-.049f/tanf(.5f*fov*DEG2RAD)));
        Color dusk={255,155,123,255};
        DrawRectangleGradientV(0,0,w,horizon,(Color){65,53,125,255},dusk);
        DrawRectangleGradientV(0,horizon,w,h-horizon,dusk,(Color){38,41,82,255});
        BeginMode3D(camera);
        rlDisableBackfaceCulling();
        draw_geometry(distance,foliage);
        rlEnableBackfaceCulling();
        EndMode3D();
        return;
    }
    if(noShadowMap) shadows=-1;
    P front=Vector3Normalize(sub(camera.target,camera.position));
    P right=Vector3Normalize(Vector3CrossProduct(front,camera.up));
    P up=Vector3CrossProduct(right,front);
    float scale=tanf(.5f*fov*DEG2RAD);
    float quality[4]={(float)textures,(float)shadows,(float)reflections,(float)shaders};
    float more[4]={scale*aspect,(float)distance,(float)effects,scale};
    BeginMode3D(camera);
    rlDisableBackfaceCulling();
    SetShaderValue(material.shader,uTime,&t,SHADER_UNIFORM_FLOAT);
    SetShaderValue(material.shader,uTrace,&traceSun,SHADER_UNIFORM_INT);
    SetShaderValue(material.shader,uEye,&camera.position,SHADER_UNIFORM_VEC3);
    SetShaderValue(material.shader,uFront,&front,SHADER_UNIFORM_VEC3);
    SetShaderValue(material.shader,uRight,&right,SHADER_UNIFORM_VEC3);
    SetShaderValue(material.shader,uUp,&up,SHADER_UNIFORM_VEC3);
    SetShaderValue(material.shader,uQuality,quality,SHADER_UNIFORM_VEC4);
    SetShaderValue(material.shader,uMore,more,SHADER_UNIFORM_VEC4);
    stage(0);draw_part(SKY);
    if(reflections>=0){
        stage(1);draw_part(LAND);draw_part(BRIDGE);
        if(reflections>=1)draw_part(TREE);
        if(reflections>=2)draw_part(TEMPLE);
        if(reflections>=3){
            for(int j=0;j<distance;j++)draw_part(FAR1+j);
            for(int j=0;j<foliage;j++)draw_part(LEAF1+j);
        }
    }
    stage(2);
    draw_geometry(distance,foliage);
    for(int k=0;k<=effects;k++)draw_part(WIND0+k);
    if(effects>0){rlDisableDepthMask();draw_part(LIGHTS);rlEnableDepthMask();}
    rlEnableBackfaceCulling();
    EndMode3D();
}
void garden_free(void){
    if(!initialized)return;
    for(int i=0;i<GROUPS;i++)if(parts[i].mesh.vertexCount)UnloadMesh(parts[i].mesh);
    UnloadMaterial(material);
    memset(parts,0,sizeof(parts)); memset(&material,0,sizeof(material)); initialized=0;
    simpleMaterial=noShadowMap=0;
}
