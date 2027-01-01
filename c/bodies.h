#ifndef YOZAKURA_BODIES_H
#define YOZAKURA_BODIES_H
// Articulated uniforms, in metres; +Z is the actor's forward direction.
// Each section is a continuous ring, with normals across the circumference.
// Profiles run from low to high Y. Rigid details follow their parent bone.
typedef struct { float y, rx, rz, z; } BSection;

static float b_sat(float v) { return fminf(1.f,fmaxf(0.f,v)); }
static float b_mix(float a,float b,float f) { return a+(b-a)*f; }

static void b_loft(const BSection *rows, int count, int n, unsigned color) {
    enum { maxSides=24 };
    if(n<3||n>maxSides)return;
    Vector3 prev[maxSides],normal[maxSides],row[maxSides],norm[maxSides];
    float sx[maxSides],cz[maxSides];
    for(int j=0;j<n;j++){
        float theta=(2.f*PI/n)*j;
        sx[j]=sinf(theta); cz[j]=cosf(theta);
    }
    for(int k=0;k<count;k++){
        BSection r=rows[k], below=rows[k?k-1:k], above=rows[k+1<count?k+1:k];
        float dy=above.y-below.y;
        for(int j=0;j<n;j++){
            row[j]=V(r.rx*sx[j],r.y,r.rz*cz[j]+r.z);
            float nx=r.rz*sx[j],nz=r.rx*cz[j];
            float ny=-(nx*sx[j]*(above.rx-below.rx)+nz*(cz[j]*(above.rz-below.rz)+above.z-below.z))/dy;
            norm[j]=Vector3Normalize(V(nx,ny,nz));
        }
        for(int j=0;j<n;j++){
            int l=(j+1)%n;
            if(k==0)tri(V(0,r.y,r.z),row[l],row[j],color);
            else {
                smooth3(prev[j],prev[l],row[l],normal[j],normal[l],norm[l],color);
                smooth3(prev[j],row[l],row[j],normal[j],norm[l],norm[j],color);
                if(k==count-1)tri(V(0,r.y,r.z),row[j],row[l],color);
            }
        }
        memcpy(prev,row,n*sizeof *row);
        memcpy(normal,norm,n*sizeof *norm);
    }
}

#define B_PROFILE(rows, sides, color) b_loft(rows,(int)(sizeof(rows)/sizeof((rows)[0])),sides,color)

// A sleeve or trouser leg is cut as a single panel from its root to the
// cuff. The fold ahead of a joint compresses as its outside stretches.
// Normals follow the deformed rings; UVs remain fixed to the fabric.
typedef struct {
    float y,rx,rz,z,fold,slant;
} BPanel;
// Keep the same number of cuts above and below the elbow/knee. A change
// here must not change either the cloth UV scale or the placement of seams.
enum {B_SIDES=24, B_ROWS=24};

static unsigned b_blend(unsigned a,unsigned b,float w){
    w=b_sat(w);
    unsigned r=(unsigned)b_mix(a>>16,b>>16,w);
    unsigned g=(unsigned)b_mix((a>>8)&255,(b>>8)&255,w);
    unsigned v=(unsigned)b_mix(a&255,b&255,w);
    return (r<<16)|(g<<8)|v;
}

static void b_tint(int vertex,unsigned dye){
    MeshPoint *p=&buffer3[vertex];
    p->rgba[0]=(unsigned char)(dye>>16);
    p->rgba[1]=(unsigned char)(dye>>8);
    p->rgba[2]=(unsigned char)dye;
}


static void b_panel(const BPanel *r,int count,float hinge,float bend,float side,int kind,
                    unsigned dye,unsigned dark,unsigned light){
    Vector3 p[B_ROWS][B_SIDES],n[B_ROWS][B_SIDES];
    float sx[B_SIDES],cz[B_SIDES];
    if(count>B_ROWS)return;
    for(int j=0;j<B_SIDES;j++){
        float theta=(2*PI/B_SIDES)*j;
        sx[j]=sinf(theta);cz[j]=cosf(theta);
    }
    for(int k=0;k<count;k++){
        float d=r[k].y-hinge;
        float u=b_sat(.5f-d/.224f);
        float a=bend*u*u*(3-2*u);
        float ca=cosf(a),sa=sinf(a);
        // Section centres interpolate the two bones. The ring itself rotates
        // gradually, keeping the outer contour round even on a raised fist.
        float t=b_sat(.5f-d/.174f);
        float cy=d*b_mix(1,cosf(bend),t),cz0=d*sinf(bend)*t;
        for(int j=0;j<B_SIDES;j++){
            float x=sx[j],z=cz[j];
            float bias=x*side*.68f+z*.32f;
            // A pressed front seam on each trouser and a softer dart
            // at the inside elbow. Cloth does not crease all the way around.
            float ridge=fmaxf(0.f,1.f-3.9f*fabsf(x-.053f*side));
            float edge=hinge<-.4f?.051f:.014f;
            float wave=1.f+r[k].fold*(.47f+.55f*bias)+edge*ridge;
            float depth=r[k].rz*z*wave+r[k].z;
            float y=r[k].slant*bias;
            // The sailor blouse fits close at the shoulder and opens
            // back out below the elbow, leaving the wrist joint fixed.
            float fit=1.f;
            if(kind==1){
                float above=b_sat((r[k].y+.393f)/.19f);
                float shoulder=b_sat((r[k].y+.255f)/.164f);
                fit-=above*(side<0?.377f:.31f)+shoulder*(side<0?.044f:.078f);
                float cuff=b_sat((-r[k].y-.306f)/.162f);
                fit+=cuff*(side<0?.37f:-.115f);
            }
            p[k][j]=V(r[k].rx*x*wave*fit,hinge+cy+y*ca-depth*sa,cz0+y*sa+depth*ca);
        }
    }
    for(int k=0;k<count;k++)for(int j=0;j<B_SIDES;j++){
        Vector3 along=Vector3Subtract(p[k+1<count?k+1:k][j],p[k?k-1:k][j]);
        Vector3 across=Vector3Subtract(p[k][(j+1)%B_SIDES],p[k][(j+B_SIDES-1)%B_SIDES]);
        n[k][j]=unit3(Vector3CrossProduct(across,along));
    }
    if(kind>=0)mat(TAILORED);
    for(int k=1;k<count;k++)for(int j=0;j<B_SIDES;j++){
        int l=(j+1)%B_SIDES;
        // Shade creases at their peaks instead of colouring full rings:
        // the latter looks like individual blocks stacked along the limb.
        unsigned paint=dye;
        int start=points3;
        smooth3(p[k-1][j],p[k-1][l],p[k][l],n[k-1][j],n[k-1][l],n[k][l],paint);
        smooth3(p[k-1][j],p[k][l],p[k][j],n[k-1][j],n[k][l],n[k][j],paint);
        if(failed3)return;
        float v0=r[k-1].y,v1=r[k].y,u0=j*(.43f/B_SIDES),u1=(j+1)*(.43f/B_SIDES);
        const Vector2 uv[]={{u0,v0},{u1,v0},{u1,v1},{u0,v0},{u1,v1},{u0,v1}};
        const int cols[]={j,l,l,j,l,j};
        const int rows[]={k-1,k-1,k,k-1,k,k};
        for(int i=0;i<6;i++){
            int id=cols[i],r0=rows[i];
            float outside=.5f+.5f*side*sx[id];
            float crease=r[r0].fold*(2.f+6.f*outside);
            float pressed=(hinge<-.4f&&id==0)?.24f:0.f;
            unsigned tint=b_blend(dye,dark,.37f*(1-outside)*(1-outside)-crease);
            tint=b_blend(tint,light,crease+pressed);
            if(kind<0)buffer3[start+i].uv=uv[i];
            else{
                // The cut stays fixed to the bent sleeve, independent of
                // the elbow angle. Signed angles put the seam under the arm.
                float angle=(j>=B_SIDES/2 && id>0?id-B_SIDES:id)*(2*PI/B_SIDES);
                float u=Clamp(angle*24.f,-53.f,53.f);
                float delta=r[r0].y-hinge;
                float v=240.f-delta*(delta>0?240.f/.334f:207.f/.267f);
                buffer3[start+i].uv=(Vector2){(256.5f+512.f*kind+192.f*side+u)/1024.f,
                                             (v+.5f)/1024.f};
            }
            b_tint(start+i,tint);
        }
    }
    mat(CLOTH);
    for(int j=1;j<B_SIDES-1;j++){
        tri(p[0][0],p[0][j+1],p[0][j],dark);
        tri(p[count-1][0],p[count-1][j],p[count-1][j+1],dye);
    }
}

static unsigned b_skin(int kind) { return kind==1?0xffe2d6:0xffd4c4; }
static unsigned b_tunic(int kind) { return kind==1?0xcec3d3:kind==2?0x26253b:0x1c1d32; }

static void b_band(float y0,float y1,float rx,float rz,unsigned color) {
    BSection pair[]={{y0,rx,rz,0},{y1,rx,rz,0}};
    B_PROFILE(pair,18,color);
}

static void b_stitch(Vector3 a,Vector3 b,float radius,unsigned color) {
    tube(a,b,radius,radius,5,color);
}

// Sample the cut of the shirt in polar coordinates so each dart follows
// the body from front to back, including where it crosses a ring boundary.
static Vector3 b_surface(const BSection *cloth,int count,float y,float angle,float raise){
    int i=0;
    y=Clamp(y,cloth[0].y,cloth[count-1].y);
    while(i<count-2&&y>cloth[i+1].y)i++;
    BSection a=cloth[i],b=cloth[i+1];
    float t=(y-a.y)/(b.y-a.y);
    float rx=b_mix(a.rx,b.rx,t),rz=b_mix(a.rz,b.rz,t);
    return V((rx+raise)*sinf(angle),y,b_mix(a.z,b.z,t)+(rz+raise)*cosf(angle));
}

static void b_dart(const BSection *cloth,int count,float y0,float a0,float y1,float a1,
                   float width,float bend,unsigned shadow,unsigned highlight){
    Vector3 last[3];
    for(int j=0;j<=7;j++){
        float t=j/7.f,u=4*t*(1-t),angle=b_mix(a0,a1,t)+bend*u,y=b_mix(y0,y1,t);
        float arc=width*(u+.026f),offset=.005f*u*(y0>y1?1:-1);
        Vector3 p[]={b_surface(cloth,count,y,angle-arc,.001f),
                     b_surface(cloth,count,y+offset,angle,.0015f+.0045f*u),
                     b_surface(cloth,count,y,angle+arc,.001f)};
        if(j){
            quad3(last[0],p[0],p[1],last[1],shadow);
            quad3(last[1],p[1],p[2],last[2],highlight);
        }
        memcpy(last,p,sizeof p);
    }
}

#include "tailoring.h"

static void b_guard_coat(void) {
    const BSection coat[]={
        {-.086f,.166f,.121f,-.008f},{-.079f,.168f,.122f,-.008f},
        {.013f,.153f,.113f,-.004f},{.095f,.145f,.102f,0},
        {.166f,.155f,.109f,.001f},{.287f,.179f,.119f,.006f},
        {.355f,.188f,.109f,.005f},{.393f,.192f,.089f,0},
        {.425f,.153f,.076f,0},{.453f,.078f,.062f,0}};
    unsigned wool=b_tunic(2);
    mat(CLOTH); B_PROFILE(coat,20,wool);
    b_band(.399f,.49f,.094f,.084f,0x171725);
    b_band(.482f,.492f,.095f,.085f,0x8f394e);
    b_band(.462f,.469f,.096f,.086f,0x45364a);
    for(int i=1;i<10;i++){
        BSection a=coat[i-1], b=coat[i];
        b_stitch(V(.004f,a.y,a.z+a.rz),V(.004f,b.y,b.z+b.rz),.0022f,0x04030c);
        b_stitch(V(0,a.y,a.z-a.rz),V(0,b.y,b.z-b.rz),i<=2?.003f:.0018f,0x070512);
    }
    mat(LEATHER);
    b_band(.022f,.092f,.159f,.123f,0x111323);
    b_band(.076f,.083f,.1595f,.1235f,0x913442);
    b_band(.16f,.33f,.189f,.139f,0x35384c);
    for(int s=-1;s<=1;s+=2){
        b_stitch(V(.118f*s,.427f,.055f),V(.133f*s,.307f,.113f),.027f,0x131528);
        b_stitch(V(.118f*s,.427f,-.055f),V(.134f*s,.29f,-.114f),.027f,0x141729);
        box(V(.115f*s,.049f,.097f),V(.083f,.093f,.05f),0x282a41);
        box(V(.115f*s,.064f,.124f),V(.087f,.035f,.012f),0x414054);
        box(V(.114f*s,.059f,-.100f),V(.08f,.082f,.052f),0x292b41);
        for(int i=0;i<3;i++)
            box(V(.07f*s,.188f+i*.046f,.136f),V(.118f,.037f,.023f),0x48475c);
    }
    mat(METAL);
    box(V(0,.057f,.122f),V(.081f,.053f,.012f),0x9393a8);
    box(V(0,.057f,.13f),V(.055f,.029f,.012f),0x252338);
    for(int s=-1;s<=1;s+=2)
        b_stitch(V(.13f*s,.308f,-.113f),V(-.13f*s,.174f,-.112f),.012f,0x8f4058);
}

// A folded fan is suspended from a cord at the left front of the waistband.
// Its hinge is independent of the chest and follows the skirt through a turn.
static void b_fan(float time,float motion){
    m_push();m_move(.104f,.107f,.09f);
    m_ry(.65f);m_rx(-.34f-.08f*motion);m_rz(-.21f+.06f*sinf(time*2.6f)*motion);
    mat(CLOTH);
    for(int s=-1;s<=1;s+=2){
        quad3(V(0,-.04f,.003f),V(s*.009f,-.04f,0),
              V(s*.027f,-.2f,.003f),V(0,-.2f,.009f),s>0?0xbf3056:0x872049);
        b_stitch(V(s*.006f,-.121f,.007f),V(s*.011f,-.197f,.009f),.002f,0xe98393);
    }
    mat(LEATHER);
    for(int s=-1;s<=1;s+=2)
        tube(V(0,.004f,0),V(s*.027f,-.204f,.005f),.004f,.005f,6,0x3c243d);
    mat(METAL);
    tube(V(0,0,-.004f),V(0,0,.01f),.009f,.009f,8,0xd8ac68);
    b_stitch(V(-.026f,-.191f,.008f),V(.026f,-.191f,.008f),.003f,0xf9cd86);
    b_stitch(V(-.014f,-.088f,.007f),V(.014f,-.088f,.007f),.003f,0xf4c772);
    m_pop();
}

// Alternating folded panels. Lift the front over the forward thigh and
// lag the hem behind the running body, rather than rotating a rigid cone.
// The hem must clear the actual leg pose, including the knee raised by the
// IK solver during a sprint. Project the fold onto each thigh's outer plane.
// The broad falloff across X spreads tension to the neighbouring folds.
static Vector3 b_clear_thighs(Vector3 p,float angleZ,const Vector2 thighs[2],float clearance){
    float dy=0,dz=0,most=0;
    float front=angleZ<0?-1.f:1.f;
    float u=b_sat(fabsf(angleZ)*1.74f);
    float wrap=u*u*(3-2*u);
    for(int i=0;i<2;i++){
        float dx=(p.x-(i?.078f:-.078f))/.143f;
        float weight=b_sat((1-dx*dx)*1.45f);
        float distance=front*(p.y*thighs[i].x+p.z*thighs[i].y);
        float push=(clearance-distance)*weight*wrap;
        if(push>most){
            dy=front*thighs[i].x*push;
            dz=front*thighs[i].y*push;
            most=push;
        }
    }
    return V(p.x,p.y+dy,p.z+dz);
}

static void b_pleats(float time,float step,float motion,float crouch,float air,const Vector2 thighs[2]){
    mat(CLOTH);
    // Knife pleats: narrow returns point inward, with one broad lit face
    // per panel. The change in pitch from waist to hem prevents a rigid fan.
    static const float groove[]={-.010f,.008f,.011f,.006f};
    static const float intervals[]={0,.043f,.101f,.309f};
    static const unsigned blue[]={0x24233d,0x171628,0x30304b,0x27263f};
    Vector3 last[7],row[7];
    for(int j=0;j<=64;j++){
        int cut=j%4;
        float a=2*PI*(j/4)/16.f+intervals[cut];
        float x=sinf(a),z=cosf(a),gap=groove[cut];
        float travel=motion*cosf(step)*x;
        float ripple=(.005f+.012f*motion)*sinf(2.f*a+time*3.f);
        float lift=(air*.122f+crouch*.167f+fabsf(travel)*.051f)*fmaxf(0,z);
        float sway=.011f*sinf(time*2.06f)+.032f*motion*sinf(step-.45f);
        float turn=a+.029f*sinf(a*3.f+.76f)+.018f+.07f*sway+.059f*motion*sinf(step+.33f);
        float hem=-.342f+ripple+lift+.0026f*sinf(a*3.f-.45f);
        row[0]=V(x*.125f,.129f,z*.098f);
        row[1]=V(x*(.17f+gap*.18f),.045f,z*(.129f+gap*.23f));
        row[2]=V(x*(.192f+gap*.49f)+sway*.10f,-.038f,
                 z*(.148f+gap*.41f)+.02f*travel+.07f*lift);
        row[3]=V(sinf((a+turn)*.5f)*(.207f+gap*.71f+.014f*motion)+sway*.48f,
                 -.154f+.31f*lift,cosf((a+turn)*.5f)*(.171f+gap*.76f+.023f*motion)
                 -.012f*motion+travel*.061f+z*lift*.39f);
        row[5]=V(sinf(turn)*(.227f+gap+.033f*motion)+sway,hem,
                 cosf(turn)*(.204f+gap+.049f*motion)-motion*.014f+travel*.091f+z*lift*.62f);
        row[2]=b_clear_thighs(row[2],z,thighs,.119f);
        row[3]=b_clear_thighs(row[3],z,thighs,.116f);
        row[5]=b_clear_thighs(row[5],z,thighs,.097f);
        row[4]=Vector3Lerp(row[3],row[5],.944f);
        row[6]=Vector3Add(row[5],V(-.004f*x,.004f,-.004f*z));
        if(j)for(int k=0;k<6;k++){
            unsigned dye=k==5?0x080615:k==4?0x110f23:blue[cut];
            quad3(last[k+1],row[k+1],row[k],last[k],dye);
        }
        memcpy(last,row,sizeof row);
    }
}

// The ring follows the first phalanx of the left ring finger. Its raised
// blossom sits on the back of the hand, away from the palm during a fist.
static void b_ring(void){
    mat(METAL);
    b_band(-.015f,-.008f,.0117f,.0117f,0xffda8e);
    m_push();m_move(.011f,-.0115f,0);
    for(int i=0;i<5;i++){
        m_rx(.4f*PI);
        ball(V(0,.004f,0),V(.0022f,.0039f,.0028f),5,3,0xff8ba5);
    }
    ball(V(.001f,0,0),V(.003f,.003f,.003f),6,3,0xffe19f);
    m_pop();
}

static void b_hand(int kind,float side,float grip){
    unsigned skin=kind==2?0x181829:(kind==1?0xf0cfc7:0xe4b4ac);
    int surface=kind==2?LEATHER:SKIN;
    mat(surface);
    const BSection palm[]={
        {-.079f,.013f,.029f,0},{-.070f,.018f,.039f,-.001f},
        {-.049f,.021f,.041f,0},{-.029f,.024f,.036f,.002f},
        {-.006f,.024f,.029f,.001f},{.012f,.025f,.027f,0}
    };
    B_PROFILE(palm,16,skin);
    const float lengths[4]={.069f,.076f,.071f,.055f};
    for(int j=0;j<4;j++){
        float z=.028f-.0185f*j;
        float len=lengths[j],r=.0097f-.0017f*(j==3);
        m_push();m_move(.001f,-.066f+.004f*(j==3),z);
        m_rx((j-1.5f)*.065f*(1-grip));
        m_rz(-.072f-.056f*j-grip*1.14f);
        mat(surface);
        tube(V(0,.004f,0),V(0,-len*.44f,0),r*1.09f,r,7,skin);
        if(kind==0&&j==2&&side>0)b_ring();
        mat(surface);
        m_move(0,-len*.44f,0);m_rz(-.19f-grip*1.22f);
        tube(V(0,.004f,0),V(0,-len*.33f,0),r,r*.86f,7,skin);
        m_move(0,-len*.33f,0);m_rz(-.18f-.77f*grip);
        tube(V(0,.003f,0),V(0,-len*.19f,0),r*.86f,r*.74f,7,skin);
        ball(V(0,-len*.19f,0),V(r*.74f,r*.77f,r*.74f),6,4,skin);
        m_pop();
    }
    m_push();m_move(-.009f,-.022f,.018f);
    m_ry(-.40f*grip);
    tube(V(0,0,0),V(-.020f,-.028f,.023f),.0175f,.013f,8,skin);
    Vector3 tip=V(-.032f-.004f*grip,-.056f,.024f-.035f*grip);
    tube(V(-.018f,-.024f,.023f),tip,.013f,.010f,8,skin);
    ball(tip,V(.010f,.010f,.010f),7,4,skin);
    m_pop();
}

static void b_sleeve(int kind,float side,float elbow){
    // Broad shoulder cap, gathered elbow with two offset creases, slim wrist.
    static const BPanel sleeve[]={
        {-.553f,.047f,.047f,0,0,0},{-.506f,.052f,.055f,0,0,0},
        {-.491f,.054f,.056f,0,-.09f,-.004f},
        {-.474f,.055f,.055f,0,.077f,-.007f},
        {-.442f,.054f,.059f,0,0,-.008f},{-.39f,.056f,.061f,0,.02f,.006f},
        {-.359f,.058f,.062f,0,-.03f,.008f},{-.336f,.059f,.064f,0,.10f,.012f},
        {-.322f,.059f,.062f,0,-.093f,.007f},{-.304f,.06f,.062f,0,.042f,.004f},
        {-.287f,.06f,.061f,0,-.06f,-.001f},{-.271f,.061f,.061f,0,.063f,-.007f},
        {-.25f,.06f,.06f,0,-.047f,-.013f},{-.208f,.063f,.064f,0,.04f,-.01f},
        {-.133f,.068f,.069f,0,0,-.004f},{-.074f,.072f,.072f,0,0,0},
        {-.022f,.073f,.071f,0,0,0},{.011f,.068f,.066f,0,0,-.004f},
        {.027f,.059f,.057f,0,0,-.013f},{.039f,.043f,.042f,0,0,-.012f},
        {.046f,.025f,.026f,0,0,-.007f},{.048f,.009f,.015f,0,0,0}};
    b_panel(sleeve,sizeof sleeve/sizeof *sleeve,-.286f,-elbow,side,kind,b_tunic(kind),
           kind==1?0x9991b5:0x050412,kind==1?0xf7eaf1:0x1d1d34);
}

static void b_arm(int kind,float side,float swing,float elbow,float spread,float turn,
                  float grip,float twist,float rest){
    unsigned dye=b_tunic(kind);
    m_push();
    m_move(side*(kind==1?.13f:kind==0?.152f:.201f),kind==2?.36f:kind==1?.442f:.455f,0);
    if(kind!=2)m_scale(kind==1?.722f:.798f,kind==1?.993f:1.006f,.886f);
    m_ry(turn); m_rz(side*spread); m_rx(-swing);
    mat(CLOTH);
    if(kind==2){
        const BSection upper[]={{-.314f,.053f,.054f,0},{-.286f,.064f,.061f,0},
           {-.258f,.060f,.058f,0},{-.219f,.063f,.065f,0},{-.085f,.075f,.08f,0},
           {-.014f,.076f,.081f,0},{.03f,.064f,.070f,0},{.059f,.038f,.04f,0},{.065f,.012f,.013f,0}};
        B_PROFILE(upper,11,dye);
        mat(LEATHER);
        b_band(-.143f,-.088f,.078f,.082f,0x91293e);
        ball(V(side*.045f,-.026f,0),V(.044f,.086f,.094f),9,6,0x45485e);
    }else b_sleeve(kind,side,elbow);
    m_move(0,-.286f,0); m_rx(-elbow);
    mat(CLOTH);
    if(kind==2){
        const BSection lower[]={{-.278f,.045f,.047f,0},{-.244f,.055f,.053f,0},
            {-.178f,.056f,.057f,0},{-.103f,.065f,.066f,0},{-.064f,.063f,.059f,0},
            {-.031f,.069f,.067f,0},{.023f,.06f,.061f,0},{.046f,.028f,.034f,0}};
        B_PROFILE(lower,12,dye);
        mat(LEATHER); b_band(-.269f,-.104f,.067f,.067f,0x1a1a2e);
        mat(METAL);
        box(V(side*.061f,-.184f,0),V(.023f,.135f,.078f),0x515167);
    }else{
        b_band(-.277f,-.218f,.056f,.056f,kind==1?0x1d1730:0x0d0c18);
        b_band(-.279f,-.272f,.053f,.053f,0xefe8ec);
        if(kind==1)b_band(-.239f,-.232f,.057f,.057f,0xdfdaef);
        mat(METAL);
        for(int k=0;k<2;k++)ball(V(.055f*side,-.255f+k*.02f,0),V(.004f,.007f,.007f),6,4,0xf4c974);
    }
    m_move(0,-.273f,0); m_ry(twist*side);
    if(kind==0&&side<0){
        // Let the knuckles follow the slant of the pocket at rest.
        m_rz(-.445f*rest);m_ry(.98f*rest);
        m_scale(1.f-.18f*rest,1.f-.10f*rest,1.f-.23f*rest);
    }
    if(kind!=2)m_scale(1.14f,1.10f,1.015f);
    m_scale(side,1,1);
    b_hand(kind,side,grip); m_pop();
}

// Cobalt canvas, separate heel panel, toe guard and layered rubber sole.
// The tongue and crossed laces follow the incline of the instep.
static void b_sneaker(void){
    const BSection sole[]={
        {-.093f,.064f,.128f,.061f},{-.089f,.072f,.14f,.061f},
        {-.082f,.073f,.142f,.061f}};
    const BSection edge[]={
        {-.082f,.073f,.142f,.061f},{-.065f,.074f,.143f,.061f},
        {-.058f,.072f,.139f,.060f}};
    const BSection upper[]={
        {-.059f,.071f,.137f,.059f},{-.038f,.071f,.13f,.057f},
        {-.022f,.066f,.12f,.048f},{-.009f,.064f,.096f,.029f},
        {.024f,.06f,.079f,.008f},{.045f,.058f,.067f,-.001f}};
    mat(LEATHER);
    B_PROFILE(sole,20,0x10152e);
    B_PROFILE(edge,20,0xb7c7e1);
    mat(CLOTH);B_PROFILE(upper,20,0x1f3d84);
    mat(LEATHER);
    for(int s=-1;s<=1;s+=2){
        Vector3 heel=V(0,-.058f,-.081f), rear=V(0,.029f,-.071f);
        Vector3 foot=V(s*.061f,-.057f,-.018f), tab=V(s*.055f,.018f,-.03f);
        quad3(heel,foot,tab,rear,0x17347b);
        quad3(foot,V(s*.073f,-.055f,.058f),V(s*.057f,.002f,.056f),tab,0x204398);
        quad3(V(s*.068f,-.051f,.004f),V(s*.074f,-.044f,.061f),
              V(s*.067f,-.023f,.094f),V(s*.062f,-.03f,.039f),0x6493d5);
        Vector3 a=V(0,-.035f,.188f), b=V(s*.049f,-.043f,.153f);
        tri(a,b,V(0,-.021f,.168f),0x2f57aa);
        b_stitch(V(0,-.027f,.18f),V(s*.043f,-.036f,.156f),.003f,0x1b367c);
    }
    // Heel loop and tongue patch remain visible below the trouser cuff.
    const BSection loop[]={{-.025f,.010f,.003f,0},{-.019f,.015f,.004f,0},
        {.023f,.015f,.004f,.005f},{.032f,.012f,.005f,.007f},{.037f,.005f,.004f,.008f}};
    m_push();m_move(0,0,-.077f);
    B_PROFILE(loop,12,0x365b9e);
    b_stitch(V(-.011f,.004f,-.003f),V(.011f,.004f,-.003f),.003f,0xb1c9e4);m_pop();
    quad3(V(-.033f,.033f,.082f),V(.033f,.033f,.082f),
          V(.035f,-.015f,.147f),V(-.035f,-.015f,.147f),0x122f73);
    for(int i=0;i<3;i++){
        float y=.026f-.013f*i,z=.091f+.018f*i;
        b_stitch(V(-.037f,y,z),V(.037f,y-.011f,z+.015f),.0038f,0xeef3ff);
        b_stitch(V(.037f,y+.002f,z),V(-.037f,y-.009f,z+.015f),.0038f,0xbbd5ff);
    }
}

static void b_shoe(int kind){
    if(kind==0){b_sneaker();return;}
    mat(LEATHER);
    unsigned shoe=kind==1?0x40212d:0x222131;
    const BSection sole[]={{-.093f,.065f,.126f,.059f},{-.081f,.072f,.137f,.060f},
       {-.064f,.071f,.136f,.060f}};
    const BSection vamp[]={{-.065f,.068f,.132f,.059f},{-.044f,.069f,.13f,.057f},
        {-.021f,.064f,.122f,.050f},{-.008f,.06f,.105f,.036f},
        {.013f,.056f,.08f,.016f},{.036f,.055f,.062f,.002f}};
    B_PROFILE(sole,20,0x0d0a18); B_PROFILE(vamp,20,shoe);
    if(kind==1){
        // Leather penny strap conforms to the arch of the shoe.
        for(int i=-5;i<5;i++){
            float x=.0114f*i,u=.0114f*(i+1);
            float y=.019f-10.f*x*x,v=.019f-10.f*u*u;
            quad3(V(x,y,.066f),V(u,v,.066f),V(u,v-.016f,.106f),V(x,y-.016f,.106f),
                  0x74414b);
        }
        mat(METAL);
        b_stitch(V(-.018f,.014f,.087f),V(.018f,.014f,.087f),.0036f,0xc48f55);
    }else{
        for(int k=0;k<3;k++){
            float y=.023f-.013f*k,z=.056f+.023f*k;
            b_stitch(V(-.039f,y-.008f,z),V(.039f,y+.002f,z-.014f),.004f,0x696678);
            b_stitch(V(.039f,y-.008f,z+.002f),V(-.039f,y+.002f,z-.012f),.004f,0x474251);
        }
    }
}

// A crisp front crease and a softer back fold run over the knee, with
// shallow compression folds above the ankle. The cuff rests on the shoe.
static void b_slacks(float side,float knee){
    static const BPanel leg[]={
        {-.846f,.065f,.067f,.001f,0,-.002f},
        {-.83f,.068f,.070f,0,0,.002f},
        {-.799f,.069f,.070f,.001f,-.068f,.01f},
        {-.783f,.07f,.071f,0,.074f,.012f},
        {-.759f,.068f,.07f,0,-.073f,.008f},
        {-.705f,.067f,.071f,-.003f,0,.003f},
        {-.611f,.068f,.073f,-.006f,0,0},
        {-.534f,.067f,.071f,-.003f,0,0},
        {-.491f,.066f,.07f,-.002f,-.037f,-.003f},
        {-.472f,.066f,.071f,-.002f,.06f,-.009f},
        {-.449f,.066f,.071f,0,-.075f,-.008f},
        {-.43f,.067f,.071f,.004f,.064f,-.001f},
        {-.404f,.068f,.073f,.005f,-.052f,.004f},
        {-.379f,.068f,.074f,.004f,.057f,.008f},
        {-.323f,.069f,.076f,.002f,0,.004f},
        {-.239f,.073f,.081f,0,0,0},
        {-.187f,.076f,.085f,-.002f,0,0},
        {-.136f,.079f,.090f,-.003f,0,0},
        {-.089f,.083f,.096f,-.006f,0,0},
        {-.029f,.086f,.104f,-.008f,0,0},
        {.035f,.082f,.097f,-.008f,0,0}};
    mat(CLOTH);
    b_panel(leg,sizeof leg/sizeof *leg,-.435f,knee,side,-1,0x19192f,0x04030d,0x212032);
}

static void b_thigh(int kind){
    const BSection leg[]={{-.479f,.045f,.05f,0},{-.451f,.06f,.065f,.003f},
        {-.402f,.061f,.066f,.005f},{-.35f,.064f,.069f,0},
        {-.239f,.078f,.083f,0},{-.135f,.085f,.096f,-.004f},
        {-.04f,.09f,.105f,-.012f},{.036f,.082f,.095f,-.01f}};
    mat(kind==1?SKIN:CLOTH);
    B_PROFILE(leg,18,kind==1?b_skin(1):0x24263a);
    if(kind==1){
        mat(CLOTH);
        const BSection shorts[]={{-.203f,.085f,.094f,-.002f},{-.13f,.092f,.104f,-.005f},
            {-.02f,.093f,.112f,-.008f},{.045f,.083f,.099f,-.005f}};
        B_PROFILE(shorts,10,0x22213e);
    }else{
        mat(LEATHER); b_band(-.282f,-.245f,.085f,.091f,0x161728);
        b_band(-.182f,-.154f,.092f,.105f,0x18172c);
    }
}

static void b_shin(int kind){
    if(kind==1){
        const BSection sock[]={{-.436f,.041f,.042f,0},{-.376f,.038f,.043f,0},
            {-.304f,.042f,.052f,-.007f},{-.18f,.058f,.068f,-.012f},
            {-.123f,.061f,.068f,-.011f},{-.072f,.059f,.06f,-.004f},
            {-.046f,.059f,.061f,0}};
        const BSection knee[]={{-.073f,.056f,.056f,0},{-.036f,.059f,.06f,.002f},
            {-.009f,.060f,.065f,.004f},{.021f,.059f,.064f,.003f},{.042f,.053f,.054f,0}};
        mat(SKIN); B_PROFILE(knee,18,b_skin(1));
        mat(CLOTH);
        B_PROFILE(sock,18,0x191528);
        b_band(-.08f,-.043f,.062f,.065f,0x0e0d1c);
        b_band(-.062f,-.057f,.063f,.066f,0x2c2847);
    }else{
        const BSection trouser[]={{-.437f,.065f,.068f,.001f},{-.409f,.075f,.078f,0},
            {-.383f,.069f,.073f,0},{-.311f,.067f,.072f,-.003f},
            {-.155f,.072f,.078f,-.007f},{-.079f,.069f,.072f,-.007f},
            {-.046f,.065f,.069f,0},{-.019f,.071f,.072f,0},
            {.025f,.063f,.066f,0},{.047f,.039f,.041f,0}};
        mat(CLOTH); B_PROFILE(trouser,11,0x25273e);
        mat(LEATHER); b_band(-.417f,-.203f,.078f,.084f,0x17182b);
        b_band(-.255f,-.209f,.080f,.085f,0x454359);
        ball(V(0,-.005f,.057f),V(.075f,.088f,.034f),9,5,0x3e3e55);
    }
}

// Solve a two-link leg from a foot target in the sagittal plane. Stance
// feet keep the sole at ground level even as the pelvis drops in stealth.
static Vector2 b_leg(int kind,float side,float hip,float step,float moving,float run,
                  float crouch,float jump,float climbing,float attack){
    const float thigh=.435f, shin=.430f;
    float reach=side*cosf(step), sweep=fmaxf(0,-side*sinf(step));
    float lift=sweep*sweep*moving;
    float forward=(.307f+.068f*run-.094f*crouch)*moving*reach;
    float rest=(kind!=2)*(1-moving)*(1-crouch)*(1-jump)*(1-climbing)*(1-attack);
    forward+=side*(.026f+.075f*crouch-.18f*attack);
    forward+=rest*(side>0?.031f:-.012f);
    float ankle=.093f+lift*(.147f+.149f*run);
    float toe=lift*(.47f+.46f*run);
    if(jump>0){
        ankle=b_mix(ankle,side>0?.354f:.224f,jump);
        forward=b_mix(forward,side>0?.141f:-.325f,jump);
        toe=b_mix(toe,side>0?.38f:.91f,jump);
    }
    if(climbing>0){
        float liftCycle=.5f+.5f*reach;
        ankle=b_mix(ankle,.148f+.388f*liftCycle,climbing);
        forward=b_mix(forward,.198f-.048f*sweep,climbing);
        toe=b_mix(toe,.146f,climbing);
    }
    // Spread in the frontal plane is distinct from foot yaw. Unwind that
    // spread at the ankle so neither shoe balances on its outside edge.
    float relaxed=kind==1?(side>0?-.009f:.002f):(side>0?.048f:-.001f);
    float splay=side*(.025f+.117f*crouch+.038f*attack+relaxed*rest);
    float down=(hip-ankle)/cosf(splay);
    float dist=fminf(thigh+shin-.0001f,sqrtf(down*down+forward*forward));
    float thighRot=atan2f(forward,down)+acosf(Clamp((dist*dist+thigh*thigh-shin*shin)/(2.f*thigh*dist),-1,1));
    float knee=acosf(Clamp((dist*dist-thigh*thigh-shin*shin)/(2.f*thigh*shin),-1,1));
    m_push();
    m_move((kind==1?.069f:kind==0?.074f:.079f)*side,0,0);
    m_rz(splay); m_rx(-thighRot);
    m_push();
    if(kind!=2)m_scale(kind==1?.888f:.938f,1,.941f);
    if(kind==0)b_slacks(side,knee);
    else b_thigh(kind);
    m_pop();
    m_move(0,-thigh,0); m_rx(knee);
    if(kind!=0){
        m_push();
        if(kind==1)m_scale(.888f,1,.941f);
        b_shin(kind);
        m_pop();
    }
    m_move(0,-shin,0); m_rx(thighRot-knee);
    m_rz(-splay);m_rx(toe);
    m_ry(.112f*side*(1-.8f*moving)+rest*(kind==1?-.09f*side:side>0?.13f:.049f));
    if(kind!=2)m_scale(kind==1?.79f:.88f,1,.932f);
    b_shoe(kind);
    m_pop();
    return (Vector2){sinf(thighRot),cosf(thighRot)};
}

// One rig for all three characters. Motion is continuous from rest through
// walk (1) to sprint (1.5). Strike runs from 1 to 0; climb is the opposite.
// Elevation in the world, including the jump arc, is applied by the caller.
static void anime_body(int kind,float time,float step,float motion,float crouch,
                       float strike,float climb,float air,float speak,float guarding){
    float moving=b_sat(motion),run=b_sat(2.f*(motion-1.f));
    float jumping=b_sat(air*4.6f);
    float climbing=b_sat(fminf(climb,1.f-climb)*11.f);
    float attack=sinf(PI*b_sat(strike));
    float extension=attack*(.5f+.5f*cosf((strike-.45f)*PI*2.f));
    float windup=attack*2.f*(strike-.5f);
    float breath=sinf(time*2.14f+kind*.62f);
    // Blend out defence during traversal and when committing to a strike.
    float block=b_sat(guarding)*(1-climbing)*(1-jumping)*(1-attack);
    float speaking=b_sat(speak)*(1-block);
    crouch=b_sat(crouch+.21f*block);
    if(climb>0)step=climb*8.f*PI;
    float stride=cosf(step), shift=sinf(step);
    moving*=1.f-climbing;
    float hip=.952f-.267f*crouch-.057f*attack
              -moving*(.013f+(.051f+.036f*run)*stride*stride);
    float lean=.014f+.007f*breath+.113f*moving+.155f*run+.503f*crouch
               +.181f*attack+.115f*jumping+.094f*climbing;
    float twist=.136f*stride*moving+.391f*extension-.66f*windup-.116f*climbing*stride-.23f*block;
    m_push();
    m_move(.025f*moving*shift,hip,0);
    Vector2 thighs[2];
    for(int i=0;i<2;i++)
        thighs[i]=b_leg(kind,i?1.f:-1.f,hip,step,moving,run,crouch,jumping,climbing,attack);
    if(kind==1){
        b_pleats(time,step,moving,crouch,jumping,thighs);
        b_fan(time,moving);
    }
    // Offset hips, shoulders and gaze in opposite directions at rest.
    // Fade this out before a strike, jump or block.
    float relaxed=(kind!=2)*(1-moving)*(1-attack)*(1-crouch)*(1-climbing)*(1-jumping)*(1-block);
    twist+=relaxed*((kind==1?.06f:-.041f)+.011f*breath);
    float offset=relaxed*(kind==1?-.018f:-.012f);
    m_rx(lean); m_ry(twist); m_rz(.025f*shift*moving-.039f*attack+offset);
    m_move(0,.004f*breath,0);
    m_push();
    if(kind==1)b_sailor(time,moving);
    else if(kind==0)b_school_coat();
    else b_guard_coat();
    m_pop();
    mat(kind==2?CLOTH:THROAT);
    const BSection neck[]={{.397f,.075f,.067f,-.004f},{.471f,.058f,.054f,-.006f},
        {.513f,.044f,.046f,-.006f},{.56f,.042f,.044f,-.006f},
        {.602f,.047f,.05f,-.005f},{.642f,.057f,.056f,-.005f}};
    m_push();
    if(kind==2)B_PROFILE(neck,16,0x171626);
    else {
        const BSection throat[]={{.458f,.061f,.049f,-.009f},{.502f,.049f,.045f,-.007f},
            {.53f,.035f,.041f,-.006f},{.557f,.031f,.039f,-.005f},
            {.589f,.030f,.037f,-.006f},{.612f,.038f,.04f,-.008f},
            {.643f,.049f,.046f,-.011f}};
        if(kind==0)m_scale(.94f,1,1);
        B_PROFILE(throat,24,kind==1?0xe5cfd2:0xe4bbb2);
    }
    m_pop();

    for(int s=-1;s<=1;s+=2){
        float side=(float)s;
        float swing=-.134f-(.424f+.275f*run)*stride*moving*side
                    -.31f*run+.025f*breath*side;
        float elbow=.235f+.026f*breath+.273f*moving+.671f*run;
        float spread=(kind==1?.247f:.173f)+.021f*moving+.05f*crouch;
        float turn=0, grip=.14f+.43f*moving;
        swing+=relaxed*(kind==1?.089f:.05f)*side;
        elbow+=relaxed*(kind==1?.091f:.072f)*(1-side);
        spread=b_mix(spread,(kind==1?.117f-.021f*side:.092f)+.008f*breath,relaxed);
        turn-=relaxed*side*(kind==1?.099f:.093f);
        if(kind==1){
            // At rest the far wrist trails the hip behind the outer pleat.
            spread+=relaxed*.016f;
            if(side>0) swing-=relaxed*.298f;
            else {
                swing+=relaxed*.205f;
                spread+=relaxed*.004f;
            }
            elbow-=relaxed*(side<0?.077f:.044f);
        }
        // In the standing reference his right elbow flares out and the
        // hand rests by the belt. Turn the hinge so the wrist comes in.
        if(kind==0&&s<0){
            swing=b_mix(swing,-.658f+.016f*breath,relaxed);
            elbow=b_mix(elbow,1.503f,relaxed);
            turn=b_mix(turn,.694f,relaxed);
            spread=b_mix(spread,.173f,relaxed);
            grip=b_mix(grip,.22f,relaxed);
        }
        if(kind==2){
            swing+=.23f; elbow+=.47f; spread+=.04f; grip=.84f;
            turn=-side*.16f;
        }else if(s>0){
            elbow+=.56f*speaking;
            swing+=.121f*speaking;
            turn-=.51f*speaking;
        }
        // One fist leads, the other shields the cheek. The elbows stay
        // below the eyes so a close over-shoulder camera still sees ahead.
        swing=b_mix(swing,s>0?.91f:.72f,block);
        elbow=b_mix(elbow,s>0?1.64f:2.10f,block);
        turn=b_mix(turn,-side*(s>0?.34f:.31f),block);
        grip=b_mix(grip,.94f,block);
        spread=b_mix(spread,.112f,block);
        swing=b_mix(swing,side>0?-.812f:.899f,jumping);
        elbow=b_mix(elbow,side>0?.39f:.74f,jumping);
        spread+=jumping*.317f;
        if(strike>0){
            // Retract before rotating the shoulder into the lunge; the
            // off-hand closes in to protect the face during recovery.
            swing=b_mix(swing,s<0?.23f:-.62f,attack);
            elbow=b_mix(elbow,s<0?1.67f:1.901f,attack);
            swing=b_mix(swing,s<0?1.75f:-.845f,extension);
            elbow=b_mix(elbow,s<0?.121f:1.392f,extension);
            grip=b_mix(grip,1.f,b_sat(attack*2.7f));
            spread+=attack*(s<0?.126f:.208f);
            turn+=s<0?-.189f*extension:-.415f*attack;
        }
        if(climb>0){
            float lift=.5f-.5f*stride*side;
            swing=b_mix(swing,.881f+1.66f*lift,climbing);
            elbow=b_mix(elbow,1.11f-.76f*lift,climbing);
            grip=b_mix(grip,.35f,climbing);
            turn=b_mix(turn,0,climbing);
        }
        b_arm(kind,side,swing,elbow,spread,turn,grip,.22f+.483f*grip,relaxed);
    }
    // A small amount of counter-rotation keeps the gaze level. The neck,
    // face, hair and accessories remain attached to the shoulder frame.
    m_move(0,.66f,0);
    m_ry(-.76f*twist+.053f*sinf(.91f*time+kind)*(1.f-moving));
    m_rx((kind==1?-.28f:-.64f)*lean-.19f*climbing+
         .013f*sinf(2.82f*time)+.04f*speaking);
    m_rz(-.77f*offset-.021f*shift*moving+.019f*sinf(time*1.82f+kind));
    anime_head(kind,time,speaking,moving);
    m_pop();
}
#undef B_PROFILE
#endif
