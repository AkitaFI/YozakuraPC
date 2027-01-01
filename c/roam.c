#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include "geometry.h"
#include "heads.h"
#include "bodies.h"
#include "estate.h"
#include "garden3.h"
enum {ALBEDO,SURFACE,GLOW,EXPRESSIONS,UNIFORMS,BRIDGE_ART,BRIDGE_MASK,CHERRY_ART,ART_COUNT};
static Texture2D art[ART_COUNT];
static Shader ink,depthShader;
static Group3 world,actors3,skybox;
static int cacheKey=-1,ready,active,flags,talk,trace,lightSize;
static unsigned shadowFbo,depthTex;
static RenderTexture2D pond;
static int pondWidth,pondHeight,uPond,uPondInfo;
static int depthTime,depthDetail,depthCherry,uScenery;
static const float waterY=-.048f; // garden3's pond plane, in world space.
static int uQuality,uEye,uDetail,uLight,uShadow,uFeet,uMaps[ART_COUNT],feetCount;
static float spot[10][2],pose[5],sunset,t,w,h;
static Vector3 eye;
static Vector4 feet[10];
static float fadePartner;
static Camera3D viewCamera;
static const int *quality;
#define C(a,b,c,d) ((Color){(a),(b),(c),(d)})
static float frac(float x){return x-floorf(x);}
static void vec4(int id,float a,float b,float c,float d){
    float values[]={a,b,c,d};rlSetUniform(id,values,RL_SHADER_UNIFORM_VEC4,1);
}
static void setup_pond(int width,int height){
    // Remember rejected sizes as well: fall back to the sky without retrying
    // the same unsupported allocation every frame.
    if(width==pondWidth&&height==pondHeight)return;
    unsigned current=rlGetActiveFramebuffer();
    if(pond.id)UnloadRenderTexture(pond);
    pond=(RenderTexture2D){0};
    pondWidth=width;pondHeight=height;
    if(width&&height){
        pond=LoadRenderTexture(width,height);
        if(!IsRenderTextureValid(pond)||!rlFramebufferComplete(pond.id)){
            if(pond.id)UnloadRenderTexture(pond);
            pond=(RenderTexture2D){0};
        }else{
            SetTextureFilter(pond.texture,TEXTURE_FILTER_BILINEAR);
            SetTextureWrap(pond.texture,TEXTURE_WRAP_CLAMP);
        }
    }
    rlEnableFramebuffer(current);
}
static void setup_shadow(int size){
    if(size==lightSize)return;
    // Unloading a raylib FBO binds the back buffer, even if another target was active.
    unsigned current=rlGetActiveFramebuffer();
    if(shadowFbo)rlUnloadFramebuffer(shadowFbo);
    shadowFbo=depthTex=lightSize=0;
    if(!size){rlEnableFramebuffer(current);return;}
    shadowFbo=rlLoadFramebuffer();
    depthTex=rlLoadTextureDepth(size,size,false);
    rlFramebufferAttach(shadowFbo,depthTex,RL_ATTACHMENT_DEPTH,RL_ATTACHMENT_TEXTURE2D,0);
    if(rlFramebufferComplete(shadowFbo))lightSize=size;
    else{rlUnloadFramebuffer(shadowFbo);shadowFbo=depthTex=0;}
    rlEnableFramebuffer(current);
}
typedef struct { float x,z,hp,alert,hit,facing,wind,stride,moving; } Guard;
typedef struct { float distance,step,speed,low,climb,rise,strike,damage,aim,burst,air,roll,partner,facing; Guard npc[6]; float hero,guard,inspect,angle,zoom; } View;
static View view;
int guard_anchor(int index,float *x,float *y){
    if(index<0 || index>=6 || view.npc[index].hp<=0 || !active)return 0;
    Guard g=view.npc[index];
    Vector3 pos={g.x,1.99f,g.z};
    if(Vector3DotProduct(Vector3Subtract(pos,eye),Vector3Subtract(viewCamera.target,eye))<.25f)return 0;
    float width=(float)GetScreenWidth(),height=(float)GetScreenHeight();
    float fit=fminf(width/1440.f,height/810.f);
    if(fit<=0)return 0;
    Vector2 q=GetWorldToScreenEx(pos,viewCamera,(int)width,(int)height);
    *x=720.f+(q.x-width*.5f)/fit; *y=405.f+(q.y-height*.5f)/fit;
    return *x>68 && *x<1372 && *y>62 && *y<706;
}

void roam_view(const View *state){view=*state;}
void garden_rt(int mode){trace=mode;}
void patrol_mouse(float *x,float *y){Vector2 d=GetMouseDelta();*x=d.x;*y=d.y;}
void roam_asset(int n,const unsigned char *data,int len){
    if(n<0||n>=ART_COUNT||art[n].id)return;
    Image im=LoadImageFromMemory(n>=GLOW&&n!=BRIDGE_ART?".png":".jpg",data,len);
    if(!im.data)return;
    art[n]=LoadTextureFromImage(im);
    UnloadImage(im);
    GenTextureMipmaps(&art[n]);
    SetTextureFilter(art[n],TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(art[n],TEXTURE_WRAP_CLAMP);
}
int roam_init(const char *vs,const char *fs,const float *points){
    if(ready)return 1;
    for(int i=0;i<ART_COUNT;i++)if(!art[i].id)return 0;
    ink=LoadShaderFromMemory(vs,fs);
    if(!IsShaderValid(ink)||ink.id==rlGetShaderIdDefault())return 0;
    depthShader=LoadShaderFromMemory(vs,"#version 330 core\n"
        "flat in int material; in vec2 seam; uniform sampler2D cherryArt;"
        "void main(){if(material==21 && texture(cherryArt,seam).a < .42)discard;}");
    if(!IsShaderValid(depthShader)||depthShader.id==rlGetShaderIdDefault())return 0;
    depthTime=GetShaderLocation(depthShader,"eyeTime");
    depthDetail=GetShaderLocation(depthShader,"detail");
    uQuality=GetShaderLocation(ink,"quality");
    uDetail=GetShaderLocation(ink,"detail");
    uEye=GetShaderLocation(ink,"eyeTime");
    uLight=GetShaderLocation(ink,"lightMatrix");
    uShadow=GetShaderLocation(ink,"shadowInfo");
    uFeet=GetShaderLocation(ink,"contacts[0]");
    uMaps[0]=GetShaderLocation(ink,"albedo");
    uMaps[1]=GetShaderLocation(ink,"surface");
    uMaps[2]=GetShaderLocation(ink,"shadowMap");
    uMaps[3]=GetShaderLocation(ink,"expressions");
    uMaps[UNIFORMS]=GetShaderLocation(ink,"uniforms");
    uMaps[BRIDGE_ART]=GetShaderLocation(ink,"bridgeArt");
    uMaps[BRIDGE_MASK]=GetShaderLocation(ink,"bridgeMask");
    uMaps[CHERRY_ART]=GetShaderLocation(ink,"cherryArt");
    depthCherry=GetShaderLocation(depthShader,"cherryArt");
    uScenery=GetShaderLocation(ink,"scenery");
    uPond=GetShaderLocation(ink,"pondMap");
    uPondInfo=GetShaderLocation(ink,"pondInfo");
    memcpy(spot,points,sizeof spot);
    begin_group();mat(SKY);box(V(0,0,0),V(190,190,190),0xffffff);
    upload_group(&skybox,0);
    return ready=1;
}
void roam_free(void){
    setup_pond(0,0);
    setup_shadow(0);
    for(int n=0;n<ART_COUNT;n++)if(art[n].id)UnloadTexture(art[n]);
    if(ink.id)UnloadShader(ink);
    if(depthShader.id)UnloadShader(depthShader);
    drop_group(&world);drop_group(&actors3);drop_group(&skybox);
    free(buffer3);buffer3=NULL;reserved3=0;cacheKey=-1;
    memset(art,0,sizeof art);ink=depthShader=(Shader){0};ready=active=0;
}
static int solid3(float x,float z,float pad){
    float a=fabsf(x),b=fabsf(z);
    if((fabsf(a-2.08f)<pad&&fabsf(z+8)<pad)||
       (fabsf(fabsf(a-20)-2.9f)<pad&&fabsf(fabsf(z+12)-2.9f)<pad)||
       (fabsf(fabsf(x-20)-2.13f)<pad&&fabsf(z+7)<pad)||
       (fabsf(a-3.60f)<pad&&fabsf(z-20.05f)<pad)||
       (fabsf(a-2.55f)<pad&&fabsf(z-28)<pad)||
       (fabsf(a-16)<pad&&fabsf(b-5)<pad))return 1;
    if(fabsf(a-6)<pad+.13f&&(fabsf(z-13.65f)<pad+.13f||fabsf(z-9.2f)<pad+.13f))return 1;
    for(int j=1;j<=3;j++)if(fabsf(a-6*j)<pad&&fabsf(b-9.65f)<pad)return 1;
    for(int i=0;i<(int)(sizeof(orchard)/sizeof(orchard[0]));i++){
        float u=x-orchard[i][0],v=z-orchard[i][1],r=pad+.17f*orchard[i][2];
        if(u*u+v*v<r*r)return 1;
    }
    return 0;
}
void roam_pose(const float *camera,int state,float day,int speaker){
    active=camera!=NULL;
    if(!active)return;
    memcpy(pose,camera,sizeof pose);flags=state;sunset=day;talk=speaker;
    view=(View){0};
}
static int mansion(float x,float z){return fabsf(x)<9 && z<-18 && z>-28;}
int roam_can(float x,float z,int state){
    float a=fabsf(x),b=fabsf(z);
    if(!ready||!isfinite(x)||!isfinite(z)||a>28.65f||b>30.65f)return 0;
    if(a<13.22f&&a>1.83f&&b<8.22f)return 0;
    if((a<9.34f&&fabsf(z+18)<.46f&&(!(state&8)||a>1.24f))||
       (a<9.34f&&fabsf(z+28)<.34f)||(fabsf(a-9)<.34f&&fabsf(z+23)<5.34f))return 0;
    if(x>9&&x<16.28f&&z<-17.56f&&z>-23.32f)return 0;
    if(solid3(x,z,.322f))return 0;
    if(mansion(x,z)&&!(state&8))return 0;
    for(int i=0;i<10;i++){
        if(i==1||i==5)continue; // One shared companion anchor and a separate door test.
        float dx=fabsf(x-spot[i][0]),dz=fabsf(z-spot[i][1]);
        if(i==0){if(dx<.48f&&dz<.48f)return 0;}
        else if(dx<(i>=8?1.43f:.63f)&&dz<(i>=8?.54f:.52f))return 0;
    }
    if((fabsf(a-2.53f)<.35f&&fabsf(z-24)<.34f)||
       (fabsf(a-2.48f)<.29f&&fabsf(b-14.7f)<.29f))return 0;
    return 1;
}
static void overlay(int id,float x,float y,float size,float angle,Color c){
    Texture2D tex=art[id];float span=size*tex.width/tex.height;
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){x,y,span,size},
        (Vector2){span*.5f,size*.5f},angle,c);
}
static void effects(void){
    if(view.strike>0 || view.burst>0){
        float a=view.burst>0?view.burst:view.strike;
        int burst=view.burst>0;
        for(int j=0;j<3;j++){
            float angle=(burst?360:136)*(1-a)+j*7-80;
            float r=h*(burst?.63f-.47f*a:.32f+.031f*j);
            DrawRing((Vector2){w*.5f,h*.54f},r-h*.018f*(j+1),r,angle-88,angle+8,66,
                Fade(burst?SKYBLUE:PINK,.4f*a));
            DrawRing((Vector2){w*.5f,h*.54f},r-h*.002f,r,angle-103,angle,66,Fade(WHITE,.84f*a));
        }
    }
    if((view.burst>0||view.strike>0)&&quality[7]>0){
        int burst=view.burst>0;
        float charge=burst?view.burst:view.strike;
        float spread=1-charge;
        BeginBlendMode(BLEND_ADDITIVE);
        for(int i=0;i<12+quality[7]*9;i++){
            float theta=i*2.39996f+spread*.35f;
            Vector2 dir={cosf(theta),sinf(theta)};
            float radius=h*(.024f+spread*(.11f+frac(i*.631f)*(burst?.49f:.28f)));
            Vector2 core={w*.5f+dir.x*radius,h*.49f+dir.y*radius};
            float len=h*charge*(.009f+.036f*frac(i*.313f));
            Color light=burst?C(91,174,255,190):C(255,132,193,210);
            overlay(GLOW,core.x,core.y,5*len,0,Fade(light,charge));
            DrawLineEx(core,Vector2Add(core,Vector2Scale(dir,len)),fmaxf(1,h*.0032f),Fade(WHITE,sqrtf(charge)));
        }
        EndBlendMode();
    }
    if(view.partner>.5f && view.burst>0 && quality[7]>0){
        float f=1-view.burst;
        BeginBlendMode(BLEND_ADDITIVE);
        for(int i=0;i<24;i++){
            float u=Clamp(f*2.1f-i*.026f,0,1);
            float size=(.014f+frac(.627f*i)*.051f)*h*sinf(PI*u);
            if(size>0)overlay(GLOW,w*.5f+h*(.32f*(1-u)+.114f*u*cosf(2.4f*i)),
                h*(.69f-.2f*u-.14f*sinf(PI*u)+.041f*cosf(i*2.3f)),size,0,C(135,168,255,231));
        }
        EndBlendMode();
    }
    if(view.damage>0){
        DrawRectangleGradientH(0,0,(int)(w*.2f),(int)h,Fade(RED,.5f*view.damage),Fade(RED,0));
        DrawRectangleGradientH((int)(w*.8f),0,(int)(w*.2f),(int)h,Fade(RED,0),Fade(RED,.5f*view.damage));
    }
}
static float ground_y(float x,float z){
    float a=fabsf(x),b=fabsf(z);
    if(a<2.15f&&b<8.2f)return .035f;
    if(mansion(x,z)||(fabsf(a-20)<3.4f&&fabsf(z+12)<3.4f))return .022f;
    if((a<3.5f&&z>-18)||(a<23&&fabsf(b-12)<2.03f)||(fabsf(a-19)<2&&z>-14&&z<21.55f)||
        (x>0&&x<20&&fabsf(z-21.6f)<1.5f)||(a<16.5f&&fabsf(z+14.4f)<3.61f))return .006f;
    return -.065f;
}
static void figure(int kind,float x,float y,float z,float facing,float phase,float speed,float low,float hit,float climbing,float air,float speak){
    if(feetCount<10)feet[feetCount++]=(Vector4){x,y,z,.66f/(1+air*2)};
    m_push();m_move(x,y+air,z);m_ry(PI-facing);
    if(kind==1)m_scale(.923f,.923f,.923f);
    int first=points3;
    anime_body(kind,t+kind*.78f,phase,speed,low,hit,climbing,air,speak,kind==(int)view.hero&&talk==0?view.guard:0);
    if(kind==1-(int)view.hero&&view.partner>.5f&&talk==0)
        for(int i=first;i<points3;i++)buffer3[i].rgba[3]+=32;
    m_pop();
}
static void scroll3(float x,float y,float z){
    m_push();m_move(x,y+.093f,z);m_ry(-.34f);
    mat(CLOTH);tube(V(-.28f,0,0),V(.28f,0,0),.082f,.082f,14,0xffdfab);
    mat(WOODEN);tube(V(-.324f,0,0),V(.324f,0,0),.034f,.034f,10,0x6f3731);
    mat(EMIT);tube(V(-.033f,0,0),V(.033f,0,0),.087f,.087f,14,0xf93c50);m_pop();
}
// World-space, folded blossom petals. They tumble through the light, then
// settle on the deck or drift on the pond before the next wind cycle.
static void falling_petals(void){
    static const unsigned pink[]={0xf994b5,0xffbfd3,0xffe0e9,0xffaec5,0xffccd9};
    static const Vector3 rim[]={
        {0,0,-1},{-.49f,.08f,-.31f},{-.68f,.21f,.36f},{-.37f,.18f,.94f},
        {0,.11f,.71f},{.31f,.16f,.91f},{.62f,.18f,.45f},{.51f,.09f,-.33f}
    };
    mat(PETAL);
    int count=quality[7]*148+quality[6]*54;
    for(int i=0;i<count;i++){
        float u=frac(i*.7548777f+.87f),v=frac(i*.5698403f+.28f);
        float k=frac(i*.4142136f+.12f),phase=6.283185f*k;
        float age=frac(i*.618034f+t*(.085f+.064f*frac(i*.33185f)));
        float a=t*(1.23f+v)+phase;
        float x,z;
        if(i%2){
            // A crosswind carries sprays from the banks across the bridge.
            x=(u-.5f)*17;z=(v-.5f)*23;
        }else{
            const float *tree=orchard[(i/2)%(sizeof orchard/sizeof orchard[0])];
            x=tree[0]+(u-.5f)*7;z=tree[1]+(v-.5f)*7;
        }
        x+=2.6f*(age-.5f)+.61f*sinf(a)+.27f*cosf(2.3f*a);
        z+=.81f*cosf(a*.81f)+.25f*sinf(2.7f*a);
        float dx=x-eye.x,dz=z-eye.z;
        if(dx*dx+dz*dz>26*26||mansion(x,z)||
           (fabsf(fabsf(x)-20)<3.8f&&fabsf(z+12)<3.8f)||
           (x>9&&x<16.3f&&z<-17.5f&&z>-23.4f))continue;
        float floorY=fabsf(x)>2.14f&&fabsf(x)<13.2f&&fabsf(z)<8.17f?waterY:ground_y(x,z);
        float height=fmaxf(0,(.88f-age)*(5.78f+k*2.6f));
        float flutter=Clamp(height*3,0,1);
        float y=floorY+.004f+height+.061f*flutter*sinf(3*a);
        float dy=y-eye.y;
        float visibility=Clamp((dx*dx+dy*dy+dz*dz-.09f)*2,0,1);
        float size=(.019f+.016f*frac(i*.31713f))*visibility*Clamp(16*fminf(age,1-age),0,1);
        if(size<.002f)continue;
        m_push();m_move(x,y,z);m_ry(.68f*a+phase);
        m_rx(flutter*(.4f+1.04f*sinf(a*1.7f)));m_rz(.86f*flutter*cosf(a*2.38f));
        m_scale(size*(.81f+.42f*k),size,size);
        for(int j=0;j<8;j++)tri(V(0,0,0),rim[j],rim[(j+1)%8],pink[i%5]);
        m_pop();
    }
}
// Both the blocking and the lens rotate around the conversation anchor.
static const float dialogueAngle=.213f;
static void build_actors(int showHero){
    begin_group();memset(feet,0,sizeof feet);feetCount=0;fadePartner=0;
    float x=pose[0],z=pose[1],floorY=ground_y(x,z)+view.rise;
    int hero=(int)view.hero;
    if(view.inspect>.5f){
        figure(hero,0,.035f,0,PI+view.angle,0,0,0,0,0,0,0);
        upload_group(&actors3,1);
        return;
    }
    if(talk>=0){
        if(view.partner<.5f||talk>0){
            for(int i=0;i<2;i++){
                if(talk==0 && hero==1-i)continue;
                float speech=talk==i+1?.55f+.42f*sinf(t*24):0;
                float px=spot[i][0],pz=spot[i][1],facing=PI+(i?-1:1)*.25f;
                if(talk>0){
                    float along=i?.246f:-.308f;
                    px=cosf(dialogueAngle)*along;
                    pz+=sinf(dialogueAngle)*along;
                    facing=PI+dialogueAngle+(i?.063f:-.074f);
                    if(talk==3){
                        // East-facing view across the rail, between two lantern piers.
                        px=1.0f;pz=-1.005f+along;
                        facing=PI*1.5f+(i?.067f:-.098f);
                    }
                }
                figure(1-i,px,.035f,pz,facing,0,0,0,0,0,0,speech);
            }
        }else if(view.climb<=0&&view.rise<.1f){
            // The companion's anchor is independent of the orbit angle.
            float u=x+.835f,v=z+(view.partner>1.5f?-.3f:.22f);
            if(!roam_can(u,v,flags)|| (view.partner>1.5f&&u>1.61f))u=x-.835f;
            if(!roam_can(u,v,flags)){u=x;v=z+1.18f;}
            if(roam_can(u,v,flags)){
                if(showHero){
                    float ax=eye.x-x,az=eye.z-z;
                    float along=Clamp(((u-x)*ax+(v-z)*az)/(ax*ax+az*az+.0001f),0,1);
                    float clearance=hypotf(x+along*ax-u,z+along*az-v);
                    fadePartner=Clamp((.68f-clearance)*3.4f,0,1);
                }
                figure(1-hero,u,ground_y(u,v),v,view.facing,view.step+PI,view.speed,0,view.burst,0,0,0);
            }
        }
        if(showHero)figure(hero,x,floorY,z,view.facing,view.step,view.speed,view.low,
            fmaxf(view.strike,view.burst),view.climb,view.air,0);
        for(int i=0;i<6;i++){
            Guard g=view.npc[i];
            if(g.hp<=0||hypotf(g.x-eye.x,g.z-eye.z)>23+quality[5]*6)continue;
            float wind=Clamp(g.wind/.54f,0,1);
            figure(2,g.x,ground_y(g.x,g.z),g.z,g.facing,g.stride,
                g.moving,Clamp(g.hit*1.3f,0,.35f),wind,0,0,0);
        }
    }
    for(int i=2;i<=4;i++)if(!(flags&(1<<(i-2)))){
        m_push();m_move(spot[i][0],1.16f+.074f*sinf(t*2.3f+i),spot[i][1]+(i==4?.72f:0));
        m_ry(t*1.5f);m_rz(PI*.25f);
        mat(METAL);box(V(0,0,0),V(.32f,.32f,.072f),0xf5b53e);
        mat(EMIT);box(V(0,0,0),V(.246f,.246f,.081f),0xff4b81);
        box(V(0,0,0),V(.087f,.087f,.087f),0xffdec3);m_pop();
    }
    if(!(flags&16))scroll3(0,.681f,-24);
    if(view.roll<.5f)scroll3(12.5f,4.31f,-21);
    falling_petals();
    upload_group(&actors3,1);
}
static int wall3(Vector3 p){
    float a=fabsf(p.x),b=fabsf(p.z);
    if(a>29.16f||b>31.14f)return 1;
    if(fabsf(p.z+8.f)<.27f&&((fabsf(a-2.08f)<.26f&&p.y<3.96f)||
       (a<3.52f&&p.y>2.91f&&p.y<4.58f)))return 1;
    if(p.y<4.36f){
        if(p.x>8.9f&&p.x<16.21f&&p.z< -17.78f&&p.z> -23.24f)return 1;
        if((a<9.17f&&fabsf(p.z+18)<.24f&&(!(flags&8)||a>1.22f))||
           (a<9.17f&&fabsf(p.z+28)<.24f)||(fabsf(a-9)<.24f&&fabsf(p.z+23)<5.18f))return 1;
        if(p.y<3.54f&&(solid3(p.x,p.z,.254f)||(fabsf(a-2.53f)<.31f&&fabsf(p.z-24)<.31f)))return 1;
        if(p.y>3.26f&&((fabsf(a-20)<3.97f&&fabsf(p.z+12)<3.97f)||mansion(p.x,p.z)))return 1;
    }
    return p.y<1.18f&&fabsf(a-2.08f)<.18f&&b<8.29f;
}
static int orbit3(int fov){
    float yaw=pose[2],pitch=pose[3],distance=view.distance;
    float x=pose[0],z=pose[1],sn=sinf(yaw),cs=cosf(yaw);
    if(view.inspect>.5f){
        // The studio uses the live actor and its animation, with no garden pass.
        float size=view.hero>.5f?.923f:1.f;
        float q=Clamp(view.zoom,0,1);
        float height=.035f+size*(.932f+.739f*q);
        float span=size*(2.145f-1.665f*q);
        float lens=29.f-12.f*q;
        float radius=.5f*span/tanf(lens*DEG2RAD*.5f);
        eye=V(0,height+.165f*(1-q),radius);
        viewCamera=(Camera3D){eye,V(0,height,0),V(0,1,0),lens,CAMERA_PERSPECTIVE};
        return 1;
    }
    if(talk==3){
        float full=1.f-Clamp(view.zoom,0,1);
        // Orbit a fixed pair. A little extra elevation near the end-on
        // angles separates the nearer shoulder from the second face.
        float a=view.angle,side=sinf(a);
        eye=V(1.f-2.75f*cosf(a),1.479f+.375f*side*side,-1.005f+2.75f*side);
        viewCamera=(Camera3D){eye,V(1,1.355f-.424f*full,-1.005f),
                V(0,1,0),24.99f+18.4f*full,CAMERA_PERSPECTIVE};
        return 0;
    }
    if(talk>0){
        float z0=spot[0][1];
        eye=V(-3.84f*sinf(dialogueAngle),1.479f,z0+3.84f*cosf(dialogueAngle));
        viewCamera=(Camera3D){eye,V(0,1.355f,z0),V(0,1,0),18.08f,CAMERA_PERSPECTIVE};
        return 0;
    }
    float close=Clamp((2.38f-distance)/1.36f,0,1);
    // Preserve the combat sight line and keep the full standing body in frame
    // when the third-person boom extends to its default length.
    float wide=Clamp((distance-2.38f)/.65f,0,1)*Clamp((fov-44.f)/11.f,0,1);
    wide*=wide*(3-2*wide);
    if(view.aim>.5f||view.climb>0)wide=0;
    float base=pose[4]+view.rise-view.hero*(.07f+.062f*close);
    if(distance>0){
        pitch=Clamp(pitch-.106f+.076f*close+.061f*wide,-1.24f,.96f);
        if(view.climb>0)pitch=.038f;
        base+=-.51f+.529f*close+.118f*view.low+.037f*wide;
    }
    Vector3 aim=V(sn*cosf(pitch),sinf(pitch),-cs*cosf(pitch));
    Vector3 pivot=V(x,base,z);
    float shoulder=view.aim>.5f?.407f:(1-close)*.134f+.235f*wide;
    if(distance>0){
        Vector3 arm=Vector3Subtract(V(cs*shoulder,0,sn*shoulder),Vector3Scale(aim,distance));
        float ratio=1;
        for(float s=.04f;s<=distance+.04f;s+=.052f){
            Vector3 p=Vector3Add(pivot,Vector3Scale(arm,s/distance));
            if(wall3(p)){ratio=Clamp((s-.105f)/distance,0,1);break;}
        }
        eye=Vector3Add(pivot,Vector3Scale(arm,ratio));
        distance*=ratio;
        if(distance<.86f){
            // Lift a shortened boom above the shoulders instead of switching
            // to a hidden first-person body. Keep its horizontal projection
            // inside the already tested segment, even right against a wall.
            float k=Clamp(1-distance/.86f,0,1);
            k=k*k*(3-2*k);
            float rise=1.76f*k;
            for(float dy=.04f;dy<rise;dy+=.04f){
                if(wall3(Vector3Add(eye,V(0,dy,0)))){rise=dy-.04f;break;}
            }
            eye.y+=rise;
            Vector3 offset=Vector3Subtract(pivot,eye);
            // Preserve the camera heading even on a nearly vertical boom.
            if(hypotf(offset.x,offset.z)<.035f){offset.x=.035f*sn;offset.z=-.035f*cs;}
            aim=unit3(offset);
        }
        if(eye.y<.175f){
            eye.y=.175f;
            aim=unit3(Vector3Subtract(pivot,eye));
        }
    }else eye=pivot;
    viewCamera=(Camera3D){eye,Vector3Add(eye,aim),V(0,1,0),fov*(view.aim>.5f?.76f:1-.071f*close),CAMERA_PERSPECTIVE};
    return view.distance>0;
}
static Matrix shadow_pass(void){
    unsigned current=rlGetActiveFramebuffer();
    Vector3 focus=V(roundf(pose[0]),1,roundf(pose[1]));
    Vector3 from=Vector3Add(focus,Vector3Lerp(V(-24,42,19),V(-9.5f,26,-43.5f),sunset));
    Matrix projection=MatrixOrtho(-18,18,-18,18,.1,110);
    Matrix light=MatrixMultiply(MatrixLookAt(from,focus,V(0,1,0)),projection);
    if(!lightSize)return light;
    rlEnableFramebuffer(shadowFbo);rlViewport(0,0,lightSize,lightSize);rlClearScreenBuffers();
    rlEnableShader(depthShader.id);
    rlSetUniformMatrix(depthShader.locs[SHADER_LOC_MATRIX_MVP],light);
    // The canopy must move by the same amount in all three passes.
    int slot=CHERRY_ART;
    rlActiveTextureSlot(slot);rlEnableTexture(art[slot].id);
    rlSetUniform(depthCherry,&slot,RL_SHADER_UNIFORM_INT,1);
    vec4(depthTime,0,0,0,t);
    vec4(depthDetail,quality[5],quality[6],quality[7],sunset);
    if(view.inspect<.5f)draw_group(world);
    draw_group(actors3);
    rlDisableShader();
    rlEnableFramebuffer(current);rlViewport(0,0,(int)w,(int)h);
    return light;
}
// Test the two exposed halves independently. Dropping the middle strip keeps
// inspection and dialogue shots that only see the deck on a single pass.
static int pond_visible(Matrix camera){
    for(int side=-1;side<=1;side+=2){
        int outside=63;
        for(int i=0;i<4;i++){
            Vector4 p={side*((i&1)?2.14f:13.2f),waterY,(i&2)?8.17f:-8.17f,1};
            Vector4 q=QuaternionTransform(p,camera);
            outside&=(q.x< -q.w)|((q.x>q.w)<<1)|((q.y< -q.w)<<2)|
                     ((q.y>q.w)<<3)|((q.z< -q.w)<<4)|((q.z>q.w)<<5);
        }
        if(!outside)return 1;
    }
    return 0;
}
static int pond_pass(Matrix camera,int level){
    if(level<1){setup_pond(0,0);return 0;}
    if(!pond_visible(camera))return 0;
    // Reflected detail is band-limited by the ripples. Bound the cost at 4K
    // and use the same projection even when the target size rounds to pixels.
    float limit=level==1?448:level==2?720:1024;
    float scale=fminf(level==1?.29f:level==2?.45f:.6f,limit/fmaxf(w,h));
    setup_pond((int)fmaxf(1,roundf(w*scale)),(int)fmaxf(1,roundf(h*scale)));
    if(!pond.id)return 0;
    unsigned current=rlGetActiveFramebuffer();
    rlEnableFramebuffer(pond.id);rlViewport(0,0,pondWidth,pondHeight);
    rlClearScreenBuffers();
    // Mirror world geometry about y = waterY before applying the *actual*
    // view and projection. Points on the water retain their screen UVs.
    Matrix flip=MatrixScale(1,-1,1);flip.m13=2*waterY;
    rlSetUniformMatrix(ink.locs[SHADER_LOC_MATRIX_MVP],MatrixMultiply(flip,camera));
    vec4(uPondInfo,0,0,waterY,-1);
    vec4(uEye,eye.x,2*waterY-eye.y,eye.z,t);
    draw_group(world);draw_group(actors3);draw_group(skybox);
    rlEnableFramebuffer(current);rlViewport(0,0,(int)w,(int)h);
    return 1;
}
int roam_draw(float time,float aspect,const int *p){
    if(!active||!ready)return 0;
    (void)aspect;
    quality=p;t=p[8]?time:0;
    int off=rlGetActiveFramebuffer()!=0;
    w=(float)(off?rlGetFramebufferWidth():GetScreenWidth());
    h=(float)(off?rlGetFramebufferHeight():GetScreenHeight());
    int key=(flags&8)+quality[6];
    if(cacheKey!=key){
        begin_group();garden3(quality[6]);estate(flags&8);upload_group(&world,0);
        if(!world.count)return 0;
        cacheKey=key;
    }
    build_actors(orbit3(p[0]));
    BeginMode3D(viewCamera);
    rlDrawRenderBatchActive();rlDisableBackfaceCulling();
    setup_shadow(p[2]<0?0:(trace?3072:p[2]<1?768:p[2]<2?1024:p[2]>=3?2560:2048));
    Matrix light=shadow_pass();
    Matrix camera=MatrixMultiply(rlGetMatrixModelview(),rlGetMatrixProjection());
    rlEnableShader(ink.id);
    rlSetUniformMatrix(uLight,light);
    vec4(uQuality,p[1],p[2],p[3],p[4]);vec4(uDetail,p[5],p[6],p[7],sunset);
    float close= talk==3?Clamp((view.zoom-.59f)/.41f,0,1):0;
    // Only the original lens and heading match the painted landscape.
    float front=Clamp((cosf(view.angle)-.925f)/.075f,0,1);
    close=close*close*(3-2*close)*front*front*(3-2*front);
    vec4(uScenery,0,0,0,0);
    int painted=close>=1.f&&w/h<=16.f/9.f;
    // The reflection pass also samples the cutout before writing depth.
    int cherry=CHERRY_ART;
    rlActiveTextureSlot(cherry);rlEnableTexture(art[cherry].id);
    rlSetUniform(uMaps[cherry],&cherry,RL_SHADER_UNIFORM_INT,1);
    int reflected=view.inspect>.5f||painted?0:pond_pass(camera,p[3]);
    rlSetUniformMatrix(ink.locs[SHADER_LOC_MATRIX_MVP],camera);
    vec4(uPondInfo,1/w,1/h,waterY,(float)reflected);
    vec4(uEye,eye.x,eye.y,eye.z,t);vec4(uShadow,(float)lightSize,fadePartner,view.inspect,talk==3?1.f:0.f);
    rlSetUniform(uFeet,feet,RL_SHADER_UNIFORM_VEC4,10);
    for(int i=0;i<ART_COUNT;i++){
        rlActiveTextureSlot(i);rlEnableTexture(i==2?depthTex:art[i].id);
        rlSetUniform(uMaps[i],&i,RL_SHADER_UNIFORM_INT,1);
    }
    int slot=ART_COUNT;
    rlActiveTextureSlot(slot);rlEnableTexture(reflected?pond.texture.id:0);
    rlSetUniform(uPond,&slot,RL_SHADER_UNIFORM_INT,1);
    draw_group(actors3);
    // Apply the clean landscape to scenery only, after drawing the cast,
    // so the full 3D figures and falling petals retain depth and motion.
    vec4(uScenery,close,w/h,view.zoom,talk==3?1.f:0.f);
    if(view.inspect<.5f&&!painted)draw_group(world);
    draw_group(skybox);
    for(int i=ART_COUNT;i>=0;i--){rlActiveTextureSlot(i);rlDisableTexture();}
    rlDisableShader();rlEnableBackfaceCulling();EndMode3D();
    if(view.inspect<.5f)effects();
    return 1;
}
