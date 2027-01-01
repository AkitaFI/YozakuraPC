// Head geometry is authored in millimetres around the skull pivot, +Z forward.
// The artwork is registered to the moving jaw, cranium and nose.
#ifndef YOZAKURA_ANIME_HEAD_H
#define YOZAKURA_ANIME_HEAD_H

typedef struct {float y,rx,rz,z;} AhRing;
// The lower rings follow the jaw on the paired portrait. Z offsets keep
// the chin ahead of the throat, including in three-quarter views.
static const AhRing ah_taiyo_skull[]={
    {-156,1,4,108},{-152,16,15,99},{-146,32,33,87},{-134,49,56,71},
    {-119,65,83,49},{-102,80,102,33},{-85,91,115,21},{-68,99,124,13},
    {-52,107,132,7},{-23,119,140,1},{11,130,144,0},{50,136,146,-2},
    {89,132,134,-4},{123,112,115,-6},{154,79,85,-8},{176,44,51,-9},{185,1,1,-10}
};
static const AhRing ah_mutsumi_skull[]={
    {-165,1,4,99},{-161,18,16,91},{-153,38,36,79},{-141,54,59,62},
    {-131,67,82,43},{-120,80,100,29},{-103,94,116,16},{-86,104,127,8},
    {-58,114,136,3},{-23,123,141,0},{11,133,145,-2},{50,138,146,-4},
    {89,135,138,-6},{123,112,116,-8},{154,80,88,-9},{176,45,51,-9},{185,1,1,-10}
};
// Register the expression atlas to the skull, leaving jaw and hair to the mesh.
// UVs are in head-local space: they deform with the mesh and never face the camera.
static void ah_face(unsigned rgb,int blue,float open,float speak) {
    Vector3 previous[64],normals[64];
    int start=points3;
    mat(FACE);
    const AhRing *skull=blue?ah_mutsumi_skull:ah_taiyo_skull;
    int count=blue?sizeof ah_mutsumi_skull/sizeof *skull:sizeof ah_taiyo_skull/sizeof *skull;
    for(int i=0;i<count;++i) {
        AhRing r=skull[i],lo=skull[i>0?i-1:i],hi=skull[i+1<count?i+1:i];
        Vector3 current[64],normal[64];
        for(int j=0;j<64;++j) {
            float a=(2*PI/64)*j,co=cosf(a),si=sinf(a);
            float x=r.rx*si;
            // A narrow bridge and raised nose, blended directly into the cheeks.
            float nx=x/17.f,ny=(r.y+71.f)/26.f;
            float bump=co>0?(blue?11:15)*expf(-nx*nx-ny*ny):0;
            current[j]=V(x,r.y,r.z+r.rz*co+bump);
            Vector3 dy=V((hi.rx-lo.rx)*si,hi.y-lo.y,hi.z-lo.z+(hi.rz-lo.rz)*co);
            normal[j]=unit3(Vector3CrossProduct(V(r.rx*co,0,-r.rz*si),dy));
            normal[j]=unit3(Vector3Add(normal[j],V(nx*bump*.092f,ny*bump*.047f,0)));
        }
        if(i)for(int j=0;j<64;++j) {
            int k=(j+1)&63;
            smooth3(previous[j],previous[k],current[k],normals[j],normals[k],normal[k],rgb);
            smooth3(previous[j],current[k],current[j],normals[j],normal[k],normal[j],rgb);
        }
        memcpy(previous,current,sizeof previous);
        memcpy(normals,normal,sizeof normals);
    }
    // A separate material island for each eye/mouth combination. Vertex RGB
    // carries the blend weights and distance around the cheek, not a tint.
    for(int i=start;i<points3;i++){
        MeshPoint *p=&buffer3[i];
        float localX=p->uv.x,localY=p->uv.y;
        float dx=localX/2.58f;
        // Compress the lower expression slightly toward the eye line.
        float dy=(-localY-23)/2.61f;
        if(dy>0)dy*=blue?1.058f:1.036f;
        p->uv=(Vector2){(blue*256+128.5f+dx)/512.f,(144.5f+dy)/2048.f};
        p->rgba[0]=(unsigned char)(Clamp(1-open,0,1)*255);
        p->rgba[1]=(unsigned char)(Clamp(speak*1.42f,0,1)*255);
    }
    mat(SKIN);
    for(int side=-1;side<=1;side+=2) {
        // A tapered lobe, rolled helix and recessed bowl. The outer
        // edge tucks under the temple; the inner edge meets the cheek.
        m_push();m_move(side*123,-36,17);m_rz(-.35f*side);m_ry(.84f*side);
        static const float shell[][3]={
            {0,0,-10},{1,1,-3},{.97f,.96f,5},{.82f,.84f,10},
            {.60f,.70f,9},{.53f,.58f,5},{.32f,.42f,3},{0,0,3}};
        const unsigned ink[]={0x8a4b59,0x733d50,0xc48283,
                             blue?0xf4c4bd:0xeab0a5,0xd68c87,0x924f61,0xc7787a};
        Vector3 last[20];
        for(int k=0;k<8;k++){
            Vector3 ring[20];
            for(int j=0;j<20;j++){
                float a=2*PI*j/20,up=cosf(a),width=21+4*up;
                ring[j]=V(side*(width*sinf(a)*shell[k][0]-2*k/7.f),
                          31*up*shell[k][1],shell[k][2]);
            }
            if(k)for(int j=0;j<20;j++){
                int q=(j+1)%20;
                if(k>1)tri(last[j],last[q],ring[q],ink[k-1]);
                if(k<7)tri(last[j],ring[q],ring[j],ink[k-1]);
            }
            memcpy(last,ring,sizeof ring);
        }
        m_pop();
    }
}

// A lock is a closed, curved, lenticular shell with two hard edges and
// a parting line. Section axes follow the local tangent as the lock curls.
typedef struct { unsigned shade,mid,light; } AhDye;
static const AhDye ah_red={0x661932,0xa83355,0xb83b5b};
static const AhDye ah_wine={0x4c132f,0x8c2443,0x98284a};
static const AhDye ah_navy={0x181d42,0x2c396f,0x32417a};
static const AhDye ah_blue={0x19224e,0x364780,0x3c508b};

static void ah_lock(Vector3 p,Vector3 q,Vector3 r,Vector3 end,Vector3 outward,
                    float span,float depth,AhDye dye,int steps) {
    const float dx[6]={-1,-.54f,.16f,1,.35f,-.42f},dz[6]={0,.78f,1,0,-.88f,-.82f};
    Vector3 last[6],prior[6];
    for(int i=0;i<=steps;++i) {
        float u=i/(float)steps;
        Vector3 a=Vector3Lerp(p,q,u),b=Vector3Lerp(q,r,u),c=Vector3Lerp(r,end,u);
        Vector3 d=Vector3Lerp(a,b,u),e=Vector3Lerp(b,c,u);
        Vector3 center=Vector3Lerp(d,e,u),along=Vector3Normalize(Vector3Subtract(e,d));
        Vector3 across=Vector3Normalize(Vector3CrossProduct(outward,along));
        Vector3 normal=Vector3CrossProduct(along,across);
        float profile=(.36f+2.25f*u)*(1-u*u)*(1-.31f*u);
        Vector3 ring[6],ns[6];
        for(int j=0;j<6;++j) {
            Vector3 lift=Vector3Scale(normal,dz[j]*depth*profile);
            Vector3 width=Vector3Scale(across,dx[j]*span*profile);
            ring[j]=Vector3Add(center,Vector3Add(lift,width));
            float bend=dz[j]>=0?1.f:-1.f;
            ns[j]=unit3(Vector3Add(Vector3Scale(across,dx[j]*depth/span),
                                  Vector3Scale(normal,bend*(.23f+fabsf(dz[j])))));
        }
        if(!i) {
            for(int j=1;j<5;j++)tri(ring[0],ring[j+1],ring[j],dye.shade);
        } else {
            for(int j=0;j<6;++j) {
                int k=(j+1)%6;
                unsigned col=j==1?dye.light:(j<3?dye.mid:dye.shade);
                // Normals follow the curl instead of each triangle. Store
                // distances to the two pinched borders in the secondary UV.
                int begin=points3;
                smooth3(last[j],last[k],ring[k],prior[j],prior[k],ns[k],col);
                if(i<steps)smooth3(last[j],ring[k],ring[j],prior[j],ns[k],ns[j],col);
                if(!failed3){
                    float t0=2+(i-1)/(float)steps,t1=2+u;
                    buffer3[begin].uv=(Vector2){dx[j],t0};
                    buffer3[begin+1].uv=(Vector2){dx[k],t0};
                    buffer3[begin+2].uv=(Vector2){dx[k],t1};
                    if(i<steps){
                        buffer3[begin+3].uv=(Vector2){dx[j],t0};
                        buffer3[begin+4].uv=(Vector2){dx[k],t1};
                        buffer3[begin+5].uv=(Vector2){dx[j],t1};
                    }
                }
            }
        }
        memcpy(last,ring,sizeof last);
        memcpy(prior,ns,sizeof prior);
    }
}
static Vector3 ah_polar(float a,float radius,float y) {
    return V(sinf(a)*radius,y,cosf(a)*radius);
}
static void ah_cap(int kind) {
    const int n=32;
    Vector3 last[32];
    for(int i=0;i<=10;++i) {
        Vector3 ring[32];
        for(int j=0;j<n;++j) {
            float a=j*(2*PI/n),front=cosf(a);
            float edge=kind==2?1.82f-.20f*front:1.82f-.55f*front;
            float theta=edge*(i*.1f),r=(kind==2?154:kind==1?193:174)*sinf(theta);
            ring[j]=V(sinf(a)*r,(kind==2?192:kind==1?266:238)*cosf(theta)+8,front*r*(kind==1?.87f:1.f)-4);
        }
        if(i)for(int j=0;j<n;++j) {
            int k=(j+1)%n;
            unsigned col=kind==2?0x292940:(kind==1?ah_navy.mid:ah_wine.mid);
            if(i==1)tri(last[j],ring[j],ring[k],col);
            else quad3(last[j],ring[j],ring[k],last[k],col);
        }
        memcpy(last,ring,sizeof last);
    }
}

// Use the portrait coordinate frame for the sculpt. Control points in XY
// are offsets from the midpoint between the pupils. Z is depth on the rig.
static Vector3 ah_art(float x,float y,float z) {
    return V(x*2.58f,-23-y*2.61f,z);
}
#include "hair_mesh.h"

// The two surfaces share a boundary but not a depth profile. In particular
// the bangs have a thin underside; the crown wraps over the back of the head.
#define AH_COUNT(a) ((int)(sizeof(a)/sizeof(*(a))))
static void ah_coiffure(int blue,float time,float motion) {
    const HairSample *samples=blue?mutsumi_vertices:taiyo_vertices;
    const HairTri *faces=blue?mutsumi_faces:taiyo_faces;
    const unsigned short (*edge)[2]=blue?mutsumi_seams:taiyo_seams;
    int count=blue?AH_COUNT(mutsumi_vertices):AH_COUNT(taiyo_vertices);
    int polys=blue?AH_COUNT(mutsumi_faces):AH_COUNT(taiyo_faces);
    int sides=blue?AH_COUNT(mutsumi_seams):AH_COUNT(taiyo_seams);
    enum {maxSamples=AH_COUNT(mutsumi_vertices)>AH_COUNT(taiyo_vertices)?
            AH_COUNT(mutsumi_vertices):AH_COUNT(taiyo_vertices)};
    Vector3 front[maxSamples],back[maxSamples],nf[maxSamples],nb[maxSamples];
    Vector2 uv[maxSamples];
    for(int i=0;i<count;++i){
        HairSample h=samples[i];
        float x=.1f*h.x,y=.1f*h.y;
        uv[i]=(Vector2){(blue*256+128.5f+x)/512.f,(1168.5f+y)/2048.f};
        // The bangs arch over the forehead. Ease the crown inwards
        // above the eyebrows without moving the tips by the eyes.
        float top=Clamp((-y-5.f)/58.f,0,1);
        float center=Clamp((81.f-fabsf(x))*.027f,0,1);
        y+=top*(blue?5.9f:3.2f)*center;
        x*=1.f-(blue?.018f:.006f)*top;
        // The pale lock hooks inwards as it reaches the sailor collar.
        if(blue && x>24) x-=Clamp((y-9)/82.f,0,1)*6.f*Clamp((85-x)/21,0,1);
        float wave=sinf(time*(blue?2.5f:5.f)+x*.021f);
        float loose=blue?Clamp((y-8)/96,0,1):Clamp((-y-81)/51,0,1)*.3f;
        x+=loose*(1.6f+4.1f*motion)*wave;
        float flutter=loose*(1.1f+motion*3.f)*wave;
        front[i]=ah_art(x,y,h.front*.26f+flutter);
        back[i]=ah_art(x,y,h.back*.26f+flutter);
        nf[i]=unit3(V(x*.90f,fmaxf(-22,-y-34),fmaxf(10,h.front*.1f)));
        nb[i]=unit3(V(x*.9f,fmaxf(-30,-y-34),fminf(-14,h.back*.1f)));
    }
    unsigned dye=blue?ah_navy.mid:ah_red.mid;
    mat(COIFFURE);
    for(int i=0;i<polys;++i){
        HairTri f=faces[i];
        int a=f.a,b=f.b,c=f.c;
        smooth3(front[a],front[c],front[b],nf[a],nf[c],nf[b],dye);
        if(failed3)return;
        buffer3[points3-3].uv=uv[a];
        buffer3[points3-2].uv=uv[c];
        buffer3[points3-1].uv=uv[b];
    }
    mat(HAIR);
    for(int i=0;i<polys;++i){
        HairTri f=faces[i];
        int a=f.a,b=f.b,c=f.c;
        smooth3(back[a],back[b],back[c],nb[a],nb[b],nb[c],dye);
    }
    for(int i=0;i<sides;++i){
        int a=edge[i][0],b=edge[i][1];
        Vector3 tangent=Vector3Subtract(front[b],front[a]);
        Vector3 outward=unit3(V(-tangent.y,tangent.x,0));
        Vector3 u=unit3(Vector3Add(outward,nf[a])),v=unit3(Vector3Add(outward,nf[b]));
        Vector3 s=unit3(Vector3Add(outward,nb[a])),r=unit3(Vector3Add(outward,nb[b]));
        unsigned shade=blue?0x29386c:0x8c2541;
        smooth3(front[a],front[b],back[b],u,v,r,shade);
        smooth3(back[b],back[a],front[a],r,s,u,shade);
    }
}
#undef AH_COUNT

static void ah_taiyo(float sway) {
    mat(HAIR);
    // Locks curve from the parting over the occiput to the nape.
    for(int i=0;i<15;i++) {
        float a=1.46f+(2*PI-2.92f)*i/14,turn=.13f*sinf(1.8f*i);
        float side=fabsf(sinf(a)),lift=cosf(i*2.1f);
        ah_lock(ah_polar(a-.21f,56,231),ah_polar(a-.12f,192,191),
                ah_polar(a,200,66),ah_polar(a+turn,183+lift*11,51+lift*42+sway),
                ah_polar(a,1,.1f),43,21,i%4?ah_red:ah_wine,9);
        ah_lock(ah_polar(a+.12f,127,126),ah_polar(a,199,54),
                ah_polar(a-.05f,175,-23),ah_polar(a-.14f,126+side*29,-127+side*91+lift*14+sway),
                ah_polar(a,1,0),37,20,ah_wine,9);
    }
}
// Curved temple locks spreading outside the sleeves. Each row measures
// the two edges in the frontal study and its distance behind the ear.
// A lenticular cross section closes the reverse side for the orbit camera.
static void ah_cascade(int side,float time,float motion){
    static const float shape[][6]={
        // row, left limits, right limits, depth (portrait pixels)
        {280,  -76,-56,  56, 77,  -7},
        {309,  -87,-57,  59, 88,  -9},
        {335,  -92,-65,  66, 93, -14},
        {360,  -98,-68,  73, 99, -22},
        {395, -106,-75,  76,104, -30},
        {430, -116,-83,  80,112, -35},
        {466, -127,-86,  85,121, -40},
        {508, -142,-91,  90,136, -44},
        {542, -150,-96,  96,147, -49},
        {575, -160,-104,102,158, -54},
        {606, -166,-114,108,161, -56},
        {629, -165,-120,115,155, -56},
        {649, -155,-129,120,145, -53},
        {667, -137,-137,132,132, -47}
    };
    const AhDye dye={0x171a3b,0x202953,0x354479};
    Vector2 uv[12],prevUV[12];
    Vector3 last[12],prior[12];
    mat(HAIR);
    for(int i=0;i<14;i++){
        const float *cut=shape[i];
        int edge=side<0?1:3;
        float u=(cut[0]-280)/387.f;
        float sway=sinf(time*2.24f-3*u+side*.42f)*u*u*(3+motion*23);
        float curl=Clamp((cut[0]-324)/88.f,0,1)*(side<0?3.6f:5.2f);
        float lo=cut[edge]+curl,hi=cut[edge+1]+curl;
        float depth=cut[5]-motion*u*u*68;
        Vector3 p[12],n[12];
        for(int k=0;k<12;k++){
            float a=k*(2*PI/12),x=sinf(a),z=cosf(a);
            float width=(hi-lo)*.5f;
            float bulge=(.59f+.10f*cosf(7*u))*width;
            p[k]=ah_art(.5f*(hi+lo)+width*x+sway,cut[0]-255,
                        2.60f*(depth+bulge*z+u*sway*.2f));
            n[k]=unit3(V(x*.68f,-.13f,z));
            float across=.5f+.5f*side*x;
            uv[k]=(Vector2){((side<0?911:973)+across*42.f)/1024.f,
                            (506.5f+cut[0]-280)/1024.f};
        }
        if(!i){
            for(int j=1;j<11;j++)tri(p[0],p[j+1],p[j],dye.shade);
        }else for(int j=0;j<12;j++){
            int k=(j+1)%12;
            unsigned color=(j==1||j==10)?dye.light:(j>=4&&j<=7?dye.shade:dye.mid);
            mat(TAILORED);
            int start=points3;
            smooth3(last[j],last[k],p[k],prior[j],prior[k],n[k],color);
            if(i<13)smooth3(last[j],p[k],p[j],prior[j],n[k],n[j],color);
            if(failed3)return;
            buffer3[start].uv=prevUV[j];buffer3[start+1].uv=prevUV[k];buffer3[start+2].uv=uv[k];
            if(i<13){
                buffer3[start+3].uv=prevUV[j];buffer3[start+4].uv=uv[k];buffer3[start+5].uv=uv[j];
            }
        }
        memcpy(last,p,sizeof p);memcpy(prior,n,sizeof n);
        memcpy(prevUV,uv,sizeof uv);
    }
}
static void ah_mutsumi(float time,float motion) {
    ah_cascade(-1,time,motion);
    ah_cascade(1,time,motion);
    mat(HAIR);
    // The ends trail behind the shoulder blades; only the lower controls
    // move with the gait, keeping the roots pinned to the skull.
    for(int i=0;i<15;++i) {
        float a=1.39f+(2*PI-2.78f)*i/14;
        float x=sinf(a),z=cosf(a),u=cosf(i*2.35f);
        float drift=(15+37*motion)*sinf(2.63f*time+1.1f*x);
        float endY=-1238+121*u+97*x*x,tail=-245-110*motion+43*u;
        // Separate the tapered ends from the single rear mass at rest.
        float curl=45*sinf(i*1.62f+time*1.53f)*(.32f+.68f*motion);
        ah_lock(V(x*139,100,z*140-10),V(x*225,-194,z*180-102),
                V(x*291+drift*.6f,-874,tail-8),V(x*(337+53*u)+drift+curl,endY,tail+36*z),
                V(x*.45f,0,-1),73,35,i%3?ah_navy:ah_blue,10);
    }
    for(int i=0;i<13;++i) {
        float a=1.12f+(2*PI-2.24f)*i/12;
        ah_lock(ah_polar(a-.28f,30,197),ah_polar(a,186,178),
                ah_polar(a,179,-29),ah_polar(a+.05f,155,-154+16*cosf(i)),
                ah_polar(a,1,0),42,18,i%3?ah_navy:ah_blue,9);
    }
}

static void ah_mask(void) {
    mat(CLOTH);
    ball(V(0,-3,-5),V(151,181,147),22,16,0x171628);
    ah_cap(2);
    // Angular ceramic cheek plates wrap a padded balaclava. The narrow
    // emitted strips are inset under the brow of the metal visor.
    for(int side=-1;side<=1;side+=2) {
        mat(METAL);
        Vector3 a=V(0,78,147),b=V(side*110,62,116),c=V(side*153,31,44);
        Vector3 d=V(0,-4,163),e=V(side*112,19,119),f=V(side*157,-27,35);
        quad3(a,b,e,d,0x45455d);quad3(b,c,f,e,0x303149);
        Vector3 nose=V(0,-29,167),cheek=V(side*112,-8,123),ear=V(side*152,-47,27);
        quad3(d,e,cheek,nose,0x0b0c1f);quad3(e,f,ear,cheek,0x141426);
        mat(EMIT);
        quad3(V(side*14,-9,161),V(side*105,12,128),
              V(side*86,-3,136),V(side*31,-16,157),0xff264a);
        mat(METAL);
        Vector3 jaw=V(side*92,-139,92),tip=V(0,-179,104),peak=V(0,-75,179);
        tri(nose,cheek,peak,0x51516b);quad3(cheek,peak,tip,jaw,0x34354f);
        quad3(cheek,ear,V(side*115,-134,25),jaw,0x212239);
        tube(V(side*144,-25,0),V(side*163,-25,0),43,39,12,0x454661);
        tube(V(side*163,-25,0),V(side*166,-25,0),30,27,12,0x191831);
        for(int i=0;i<3;++i) {
            float y=-83-13*i;
            tube(V(side*17,y,174-9*i),V(side*58,y-6,145-8*i),3,2,5,0x101123);
        }
    }
}
static void anime_head(int kind,float time,float speak,float motion) {
    m_push();
    if(kind!=2)m_move(kind==1?-.001f:-.003f,kind==1?.0265f:.014f,0);
    float size=kind==2?.000862f:(kind==1?.000719f:.000641f);
    m_scale(kind==2?size:size*.974f,size,size);
    if(kind==2)ah_mask();
    else {
        int blue=kind==1;
        float phase=fmodf(time+(blue?1.62f:.28f),blue?4.17f:3.71f);
        float open=Clamp(fabsf(phase-.105f)*12-.16f,0,1);
        unsigned skinTone=blue?0xffe2d6:0xffd4c4;
        ah_face(skinTone,blue,open,speak);
        ah_coiffure(blue,time,motion);
        if(blue)ah_mutsumi(time,motion);
        else ah_taiyo((1.2f+3.6f*motion)*sinf(time*6));
    }
    m_pop();
}
#endif
