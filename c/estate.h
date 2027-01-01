// The garden's buildings are local, metre-scale assemblies. Both faces of
// the shoji screens share their frames and the roof shells have soffits.
#ifndef YOZAKURA_ESTATE_H
#define YOZAKURA_ESTATE_H

enum {
    ES_LACQUER=0xc0253c, ES_RED=0x861d37, ES_GILT=0xe0a251, ES_COPPER=0x975246,
    ES_BEAM=0x482339, ES_WOOD=0x77384b, ES_EBONY=0x321930, ES_RIM=0x252238,
    ES_SLATE=0x464561, ES_EDGE=0x707091, ES_BASE=0x64607b, ES_ROCK=0x928a9c
};

// The anchor of a timber is the centre of its bottom face.
static void es_block(int material,unsigned col,float x,float y,float z,float sx,float sy,float sz) {
    mat(material);
    box(V(x,y+sy*.5f,z),V(sx,sy,sz),col);
}
static void es_set(float x,float y,float z,float angle) {
    m_push(); m_move(x,y,z); m_ry(angle);
}
static void es_ring(float y,float a,float b,float height,int sides,int material,unsigned col) {
    mat(material); tube(V(0,y,0),V(0,y+height,0),a,b,sides,col);
}

// A narrow rectangular cross section follows the segment, including its
// slope. Used for the folded shide, balustrade lattice and eave braces.
static void es_link(Vector3 a,Vector3 b,float size,float depth,int material,unsigned col) {
    float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
    float flat=sqrtf(dx*dx+dz*dz);
    es_set((a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f,atan2f(-dz,dx));
    m_rz(atan2f(dy,flat));
    es_block(material,col,0,-.5f*size,0,sqrtf(flat*flat+dy*dy),size,depth);
    m_pop();
}

// The hipped roof is a set of shrinking rings. A quadratic pitch makes the
// tiles shallow near the gutter; the last two courses curl up at the hips.
static Vector3 es_corner(float bx,float bz,float ridge,float top,float rise,float lift,
                         int side,float u,float v) {
    float xx=bx+(ridge-bx)*v, zz=bz+(top-bz)*v;
    float f=u*u;
    float corner=f*f;
    float yy=rise*v*(.28f+.72f*v)+lift*corner*(1-v)*(1-v);
    if(side==0)return V(xx*u,yy,zz);
    if(side==1)return V(xx,yy,-zz*u);
    if(side==2)return V(-xx*u,yy,-zz);
    return V(-xx,yy,zz*u);
}
static void es_roof(float x,float y,float z,float bx,float bz,float ridge,float top,
                    float rise,float lift,int detailed) {
    es_set(x,y,z,0);
    int bands=detailed?5:3;
    for(int side=0;side<4;side++) {
        int n=detailed?(int)((side%2?bz:bx)*3.2f)+4:8;
        if(n%2)n++;
        for(int i=0;i<n;i++){
            float u=2.f*i/n-1, un=2.f*(i+1)/n-1;
            Vector3 a=es_corner(bx,bz,ridge,top,rise,lift,side,u,0);
            Vector3 b=es_corner(bx,bz,ridge,top,rise,lift,side,un,0);
            Vector3 ai=V(a.x*.965f,a.y-.16f,a.z*.965f);
            Vector3 bi=V(b.x*.965f,b.y-.16f,b.z*.965f);
            mat(TILES);
            quad3(ai,bi,b,a,ES_EDGE);
            if(detailed){
                Vector3 ac=V(a.x*.956f,a.y-.225f,a.z*.956f);
                Vector3 bc=V(b.x*.956f,b.y-.225f,b.z*.956f);
                mat(WOODEN);
                quad3(ac,bc,bi,ai,ES_LACQUER);
                quad3(ac,V(a.x*.71f,-.16f,a.z*.71f),V(b.x*.71f,-.16f,b.z*.71f),bc,ES_BEAM);
                if((i&1)==0)
                    es_link(V(a.x*.765f,-.16f,a.z*.765f),ac,.105f,.103f,WOODEN,ES_WOOD);
            }
            for(int j=1;j<=bands;j++) {
                float v=(float)j/bands;
                Vector3 c=es_corner(bx,bz,ridge,top,rise,lift,side,un,v);
                Vector3 d=es_corner(bx,bz,ridge,top,rise,lift,side,u,v);
                mat(TILES);
                quad3(a,b,c,d,((i+side*3)%5==0)?0x4b4d67:ES_SLATE);
                if(i==0) {
                    // Raised diagonal hip tiles cast a distinct silhouette.
                    tube(a,d,.112f,.105f,6,ES_EDGE);
                } else if(detailed && !(i%2)){
                    Vector3 na=V(a.x,a.y+.035f,a.z), nd=V(d.x,d.y+.035f,d.z);
                    Vector3 aa=Vector3Lerp(a,b,.13f), dd=Vector3Lerp(d,c,.13f);
                    quad3(a,na,nd,d,ES_RIM);
                    quad3(na,aa,dd,nd,ES_EDGE);
                }
                a=d;b=c;
            }
        }
    }
    if(top>.2f) es_block(TILES,ES_SLATE,0,rise-.15f,0,ridge*2,.15f,top*2);
    else {
        es_block(TILES,ES_RIM,0,rise-.13f,0,ridge*2+.43f,.34f,.39f);
        es_block(TILES,ES_EDGE,0,rise+.21f,0,ridge*2+.57f,.087f,.46f);
        for(int k=-1;k<=1;k+=2) {
            es_set(k*ridge,rise+.28f,0,0);
            es_ring(0,.19f,.155f,.17f,8,METAL,ES_COPPER);
            es_ring(.168f,.155f,.016f,.34f,8,METAL,ES_GILT);
            m_pop();
        }
    }
    m_pop();
}

// A paper lantern, with different diameters for its curved ribs. The
// suspension point and the lower tassel stay attached when scaled.
static void es_hanging(float x,float y,float z,float scale) {
    es_set(x,y,z,0); m_scale(scale,scale,scale);
    es_block(WOODEN,ES_EBONY,0,-.26f,0,.024f,.27f,.024f);
    es_ring(-.332f,.133f,.122f,.083f,8,METAL,ES_RIM);
    es_ring(-.48f,.219f,.126f,.15f,10,EMIT,0xf35a32);
    es_ring(-.73f,.215f,.22f,.255f,10,EMIT,0xff9e54);
    es_ring(-.86f,.114f,.216f,.133f,10,EMIT,0xe64f35);
    es_ring(-.926f,.126f,.126f,.071f,8,METAL,ES_RIM);
    es_ring(-1.076f,.042f,.017f,.155f,5,CLOTH,ES_LACQUER);
    for(int j=0;j<3;j++) es_ring(-.725f+.12f*j,.222f,.222f,.012f,10,WOODEN,ES_COPPER);
    m_pop();
}

// A five-petalled mon, woven into the entrance curtains. Each lobe has a notch between its two tips.
static void es_mon(float x,float y,float z,float radius,int material,unsigned tint){
    mat(material);
    Vector3 centre=V(x,y,z);
    for(int j=0;j<5;j++){
        float a=2*PI*j/5;
        Vector3 shaft=V(sinf(a)*radius,cosf(a)*radius,0);
        Vector3 side=V(shaft.y,-shaft.x,0);
        Vector3 tip=Vector3Add(centre,shaft);
        Vector3 notch=Vector3Lerp(centre,tip,.8f);
        for(int k=-1;k<=1;k+=2){
            Vector3 p=Vector3Add(tip,Vector3Scale(side,.19f*k));
            Vector3 q=Vector3Add(Vector3Lerp(centre,tip,.61f),Vector3Scale(side,.33f*k));
            tri(centre,q,notch,tint);
            tri(notch,q,p,tint);
        }
    }
}

// A lacquered frame holds the four layers of washi. Each pane's central
// section transmits more light; top and bottom courses hold the amber rim.
static void es_light(float x,float y,float z,float size,int pedestal) {
    es_set(x,y,z,0); m_scale(size,size,size);
    if(pedestal) {
        es_block(STONE,ES_BASE,0,-.13f,0,.612f,.258f,.612f);
        es_block(STONE,ES_ROCK,0,.122f,0,.512f,.093f,.512f);
        es_ring(.21f,.228f,.139f,.144f,8,STONE,ES_BASE);
        es_ring(.35f,.137f,.119f,.471f,8,STONE,ES_ROCK);
        es_ring(.819f,.12f,.245f,.152f,8,STONE,ES_BASE);
        m_move(0,.965f,0);
    }
    es_block(WOODEN,ES_EBONY,0,0,0,.566f,.088f,.566f);
    es_block(METAL,ES_COPPER,0,.088f,0,.514f,.032f,.514f);
    for(int i=0;i<4;i++) {
        es_set(0,0,0,i*PI*.5f);
        es_block(WOODEN,ES_BEAM,.214f,.12f,.214f,.037f,.46f,.037f);
        // The paper face glows as one uninterrupted panel, with a hotter
        // centre and a copper-coloured falloff against the recessed frame.
        mat(EMIT);
        static const float heights[]={.12f,.143f,.171f,.21f,.26f,.418f,.48f,.521f,.55f,.57f};
        static const unsigned amber[]={0xd64b2a,0xf56935,0xff8940,0xffa154,0xffbc71,
                                       0xffa154,0xff8940,0xf56935,0xd64b2a};
        for(int k=0;k<9;k++){
            float l=heights[k],h=heights[k+1];
            quad3(V(-.213f,l,.211f),V(.213f,l,.211f),V(.213f,h,.211f),V(-.213f,h,.211f),amber[k]);
        }
        if(pedestal)es_block(WOODEN,ES_BEAM,0,.12f,.223f,.017f,.46f,.018f);
        for(int k=-1;k<=1;k+=2){
            es_block(METAL,ES_COPPER,.189f*k,.121f,.218f,.01f,.446f,.012f);
            es_block(WOODEN,ES_EBONY,0,.34f+k*.211f,.221f,.43f,.019f,.022f);
        }
        // Rolled eave with upturned tips and a narrow warm metal lip.
        mat(TILES);
        for(int k=-4;k<4;k++){
            float u=.25f*k,v=.25f*(k+1);
            Vector3 a=V(.398f*u,.635f+.071f*u*u*u*u,.398f);
            Vector3 b=V(.398f*v,.635f+.071f*v*v*v*v,.398f);
            Vector3 sub=V(0,.023f,0);
            quad3(a,Vector3Subtract(a,sub),Vector3Subtract(b,sub),b,ES_COPPER);
            // Shallow at the gutter, steep beside the crown. The four raised
            // hip seams have a shared endpoint at the corners of the roof.
            for(int band=1;band<=4;band++){
                float t=.25f*band,w=.398f-.325f*t;
                float h=.635f+.214f*t*t,lift=.071f*(1-t)*(1-t);
                Vector3 c=V(w*v,h+lift*v*v*v*v,w),d=V(w*u,h+lift*u*u*u*u,w);
                mat(TILES);
                quad3(a,b,c,d,k%3?ES_SLATE:0x56526e);
                if(k==-4)tube(a,d,.014f,.011f,5,ES_EDGE);
                a=d;b=c;
            }
        }
        m_pop();
    }
    es_block(WOODEN,ES_BEAM,0,.563f,0,.502f,.073f,.502f);
    es_block(TILES,ES_RIM,0,.623f,0,.588f,.024f,.588f);
    es_ring(.843f,.115f,.048f,.074f,12,METAL,ES_COPPER);
    es_ring(.91f,.064f,.009f,.095f,12,METAL,ES_GILT);
    m_pop();
}

// Continuous moulded handrail. The elliptical profile catches a long
// narrow reflection at the crown rather than a solid stripe on a flat box.
static void es_rail(float height,float rx,float ry,unsigned lacquer){
    es_set(0,height,0,0);
    m_scale(rx,ry,1);
    mat(WOODEN);
    tube(V(0,0,-8.218f),V(0,0,8.218f),1,1,16,lacquer);
    m_pop();
}

static void es_bridge(void) {
    es_block(WOODEN,ES_EBONY,0,-.153f,0,4.19f,.171f,16.403f);
    // Keep the walking plane at y=.035. A slight chamfer catches grazing
    // highlights on individual planks without raising the soles off it.
    static const unsigned planks[]={0x764051,0x6b3849,0x824657,0x7a4052,
                                     0x66394c,0x793e54,0x734054};
    for(int i=0;i<48;i++) {
        float z=(i-23.5f)*.342f;
        unsigned tone=planks[(i*3+i/8)%7];
        es_block(WOODEN,tone,0,-.15f,z,4.28f,.185f,.325f);
        for(int k=-1;k<=1;k+=2){
            mat(WOODEN);
            float edge=z+k*.1625f,foot=z+k*.169f;
            quad3(V(-2.14f,.035f,edge),V(2.14f,.035f,edge),
                  V(2.14f,.027f,foot),V(-2.14f,.027f,foot),k>0?0x563046:0x995567);
            if(i%2){
                float x=k*1.808f;
                mat(METAL);
                tube(V(x,.034f,z),V(x,.039f,z),.025f,.021f,6,0x825c5b);
            }
        }
    }
    for(int k=-1;k<=1;k+=2){
        es_set(k*2.08f,0,0,0);
        es_block(WOODEN,ES_RED,0,-.34f,0,.235f,.512f,16.48f);
        es_block(WOODEN,ES_RED,0,.176f,0,.105f,.073f,16.36f);
        es_rail(.249f,.061f,.019f,0xc22f39);
        es_block(WOODEN,0xae1732,0,.573f,0,.098f,.076f,16.36f);
        es_rail(.653f,.057f,.019f,0xf44740);
        es_block(WOODEN,0xb6172d,0,.877f,0,.155f,.095f,16.42f);
        es_block(WOODEN,0x691732,0,.855f,0,.167f,.022f,16.44f);
        es_rail(.976f,.104f,.056f,0xe52d35);
        for(int j=-16;j<=16;j++){
            float z=.5f*j;
            if(j%4){
                mat(WOODEN);
                tube(V(0,.197f,z),V(0,.88f,z),.034f,.026f,8,ES_LACQUER);
                if(j%2==0){
                    // Paired gently flared sleeves support the middle rail.
                    mat(METAL);
                    tube(V(0,.518f,z),V(0,.571f,z),.03f,.052f,8,ES_COPPER);
                    tube(V(0,.667f,z),V(0,.698f,z),.045f,.027f,8,ES_COPPER);
                }
            }else{
                es_set(0,0,z,0);
                es_ring(-.74f,.132f,.099f,1.824f,12,WOODEN,0xba2333);
                es_ring(.043f,.152f,.115f,.126f,12,METAL,ES_RIM);
                es_ring(.163f,.122f,.122f,.031f,12,METAL,ES_COPPER);
                es_ring(.774f,.104f,.129f,.066f,12,WOODEN,ES_RED);
                es_ring(.831f,.133f,.133f,.027f,12,METAL,ES_COPPER);
                es_ring(1.01f,.118f,.153f,.062f,12,METAL,ES_RIM);
                es_ring(1.072f,.153f,.151f,.021f,12,METAL,ES_COPPER);
                m_pop();
                if(j%8==0){
                    // The far lantern shares the torii post, on a shelf
                    // facing towards the deck rather than inside its column.
                    float depth=j==-16?.445f:0;
                    if(depth)es_block(WOODEN,ES_BEAM,0,.986f,z+.267f,.375f,.101f,.841f);
                    es_light(0,1.088f,z+depth,.662f,0);
                }else {
                    es_set(0,1.091f,z,0);
                    es_ring(0,.143f,.097f,.077f,8,METAL,ES_COPPER);
                    es_ring(.076f,.084f,.115f,.055f,8,METAL,ES_RIM);
                    es_ring(.131f,.115f,.042f,.12f,8,METAL,ES_RIM);
                    es_ring(.25f,.04f,.009f,.066f,8,METAL,ES_GILT);
                    m_pop();
                }
            }
        }
        m_pop();
    }
}

static void es_gate(float x,float z,float scale) {
    es_set(x,0,z,0); m_scale(scale,scale,scale);
    for(int k=-1;k<=1;k+=2){
        es_set(k*2.53f,0,0,0);
        es_ring(-.12f,.37f,.34f,.41f,10,STONE,ES_BASE);
        es_ring(.288f,.272f,.199f,4.286f,12,WOODEN,ES_LACQUER);
        es_ring(.29f,.285f,.274f,.473f,12,METAL,ES_RIM);
        es_ring(.76f,.279f,.276f,.053f,12,METAL,ES_GILT);
        es_ring(4.24f,.238f,.37f,.224f,12,METAL,ES_RIM);
        m_pop();
        es_hanging(k*1.85f,3.665f,.035f,1.04f);
        es_block(METAL,ES_COPPER,k*3.34f,3.609f,0,.135f,.269f,.238f);
    }
    es_block(WOODEN,ES_LACQUER,0,3.58f,0,6.55f,.315f,.195f);
    es_block(WOODEN,ES_RED,0,4.439f,0,6.91f,.203f,.38f);
    es_block(METAL,ES_GILT,0,3.495f,0,.718f,1.135f,.285f);
    es_block(WOODEN,ES_EBONY,0,3.552f,0,.604f,1.032f,.309f);
    for(int i=-12;i<12;i++) {
        float a=i/12.f,b=(i+1)/12.f;
        Vector3 p=V(a*4.26f,4.746f+.51f*a*a*a*a,0);
        Vector3 q=V(b*4.26f,4.746f+.51f*b*b*b*b,0);
        es_link(p,q,.345f,.535f,WOODEN,ES_LACQUER);
        p.y+=.262f;q.y+=.262f;
        es_link(p,q,.223f,.757f,TILES,ES_RIM);
        p=V(a*2.53f,3.171f+.274f*a*a,.131f);
        q=V(b*2.53f,3.171f+.274f*b*b,.131f);
        mat(METAL);tube(p,q,.035f,.035f,6,ES_GILT);
        if(!(i%3)&&abs(i)<10)for(int j=0;j<3;j++){
            q=V(p.x+(j%2?.071f:-.071f),p.y-.113f,p.z);
            es_link(p,q,.093f,.012f,CLOTH,0xffeecb);
            p=q;
        }
    }
    for(int i=0;i<4;i++){
        float a=i*PI*.5f;
        es_link(V(.214f*cosf(a),4+.361f*sinf(a),0),
                V(-.214f*sinf(a),4+.361f*cosf(a),0),.039f,.326f,METAL,ES_GILT);
    }
    m_pop();
}

// A single local wall, with panels in bays between structural posts.
static void es_shoji(float x,float y,float z,float angle,float span,int bays,int upper){
    es_set(x,y,z,angle);
    float width=span/bays;
    es_block(WOODEN,ES_BEAM,0,0,0,span,.62f,.167f);
    es_block(STONE,ES_BASE,0,-.14f,0,span,.33f,.251f);
    es_block(WOODEN,ES_RED,0,2.804f,0,span,.73f,.193f);
    for(int i=0;i<=bays;i++) {
        float px=i*width-span*.5f;
        es_block(WOODEN,ES_BEAM,px,0,0,.166f,3.423f,.238f);
        es_block(WOODEN,ES_LACQUER,px,3.038f,0,.416f,.179f,.42f);
        es_block(WOODEN,ES_WOOD,px,3.219f,0,.693f,.156f,.725f);
        if(i==bays)break;
        int shade=upper ? i==0 || i==bays-1 || i%3==2 : i%4==0;
        // A paper screen shows a pool of candlelight through the middle
        // courses. Place colour changes behind actual horizontal battens.
        for(int row=0;row<6;row++){
            static const unsigned candle[]={0x702848,0xb4483b,0xed7a49,0xee813f,0xa94337,0x65243d};
            static const unsigned ember[]={0x49263e,0x72344b,0xa9443b,0xc4543e,0x8a3644,0x50293e};
            unsigned col=shade?0x60547b:upper||i%3==2?ember[row]:candle[row];
            es_block(shade?WOODEN:EMIT,col,px+width*.5f,.577f+row*.374f,0,
                     width-.152f,.374f,.049f);
        }
        for(int j=1;j<6;j++)
            es_block(WOODEN,ES_EBONY,px+width*j/6,.59f,0,j==3?.081f:.031f,2.25f,.094f);
        if(!upper)es_block(METAL,ES_COPPER,px,.29f,0,.194f,.115f,.251f);
    }
    for(int i=0;i<=6;i++)
        es_block(WOODEN,ES_BEAM,0,.56f+.374f*i,0,span,i%3?.034f:.102f,i%3?.085f:.176f);
    es_block(WOODEN,ES_BEAM,0,3.372f,0,span+.2f,.181f,.432f);
    m_pop();
}

static void es_hall(int open) {
    es_set(0,0,-23,0);
    es_shoji(0,0,-5,PI,18,8,0);
    es_shoji(0,4.22f,3.21f,0,12.6f,6,1);
    es_shoji(0,4.22f,-3.21f,PI,12.6f,6,1);
    for(int k=-1;k<=1;k+=2){
        es_shoji(k*9,0,0,k*PI*.5f,10,5,0);
        es_shoji(k*6.3f,4.22f,0,k*PI*.5f,6.42f,3,1);
        // The upper gallery extends just past the first course of tiles.
        es_block(WOODEN,ES_BEAM,0,4.534f,k*3.708f,13.554f,.176f,1.19f);
        es_block(WOODEN,ES_LACQUER,0,5.291f,k*4.194f,13.511f,.096f,.126f);
        es_block(WOODEN,ES_RED,0,4.932f,k*4.194f,13.343f,.071f,.101f);
        for(int j=-14;j<=14;j++) {
            float wide=j%7?.063f:.133f;
            es_block(WOODEN,ES_RED,j*.473f,4.677f,k*4.194f,wide,.634f,wide);
            if(!(j%7))es_block(METAL,ES_GILT,j*.473f,5.383f,k*4.194f,.173f,.071f,.173f);
        }
        es_shoji(k*5.28f,0,5,0,7.44f,4,0);
        // Two crested split curtains flank the sliding panels. They sit
        // beyond the full travel of each door, clear of the entrance.
        es_set(k*3.415f,3.337f,5.372f,0);
        es_block(WOODEN,ES_EBONY,0,-.041f,0,.913f,.07f,.074f);
        for(int j=-1;j<=1;j+=2){
            float u=.331f*j,v=.013f*j;
            mat(CLOTH);
            quad3(V(v,0,0),V(u,0,0),V(u,-1.38f,.029f),V(v,-1.44f,.029f),0x672344);
            mat(METAL);
            quad3(V(v,-1.32f,.04f),V(u,-1.26f,.04f),
                  V(u,-1.28f,.04f),V(v,-1.34f,.04f),ES_GILT);
        }
        es_mon(0,-.66f,.034f,.257f,METAL,ES_GILT);
        m_pop();
        for(int i=0;i<4;i++)es_hanging(k*(2.47f+i*1.86f),3.53f,5.58f,1.12f);
        for(int i=0;i<2;i++)es_hanging(k*2.92f,3.421f,i*5-2.5f,1.06f);
        es_set(k*(open?2.32f:.77f),0,5.179f,0);
        es_block(WOODEN,ES_EBONY,0,0,0,1.54f,3.131f,.122f);
        for(int i=-3;i<=3;i++)es_block(WOODEN,ES_RED,.195f*i,.13f,0,.182f,2.876f,.156f);
        for(int i=0;i<4;i++) {
            es_block(WOODEN,ES_BEAM,0,.184f+i*.87f,0,1.531f,.13f,.189f);
            for(int j=-2;j<=2;j++)es_block(METAL,ES_GILT,j*.291f,.225f+i*.87f,0,.042f,.042f,.224f);
        }
        es_block(METAL,ES_GILT,-k*.59f,1.25f,0,.109f,.393f,.251f);
        m_pop();
    }
    es_block(WOODEN,ES_RED,0,3.063f,5,3.361f,.532f,.587f);
    es_block(WOODEN,ES_BEAM,0,3.511f,0,18.24f,.184f,10.318f);
    for(int i=-4;i<=4;i++) es_block(WOODEN,ES_WOOD,2.f*i,3.29f,0,.179f,.25f,9.92f);
    for(int i=-2;i<=2;i++) es_block(WOODEN,ES_BEAM,0,3.246f,2.f*i,17.975f,.178f,.214f);
    es_block(WOODEN,ES_EBONY,0,-.125f,0,18,.137f,10);
    for(int i=-4;i<=4;i++)for(int j=-2;j<=2;j++) {
        es_block(WOODEN,abs(i)?0xbe935e:0x942f39,i*1.982f,.009f,j*1.98f,1.953f,.014f,1.949f);
    }
    for(int k=-1;k<=1;k+=2) {
        es_block(METAL,ES_GILT,k*.87f,.022f,0,.025f,.005f,9.872f);
        es_block(WOODEN,ES_RED,k*.388f,0,-1,.109f,.619f,.67f);
    }
    es_block(WOODEN,ES_BEAM,0,.555f,-1,1.057f,.124f,.837f);
    es_block(METAL,ES_COPPER,0,.641f,-1,1.068f,.025f,.845f);
    // Lacquered shrine and gilded sunburst behind the writing stand.
    es_block(WOODEN,ES_BEAM,0,.19f,-4.833f,3.675f,3.178f,.125f);
    es_block(CLOTH,0x76253c,0,.331f,-4.754f,3.41f,2.876f,.05f);
    mat(METAL);tube(V(0,1.763f,-4.72f),V(0,1.763f,-4.693f),.568f,.568f,24,ES_GILT);
    for(int i=0;i<16;i++){
        float a=i*PI/8;
        es_link(V(.71f*cosf(a),1.763f+.71f*sinf(a),-4.72f),
                V(1.104f*cosf(a),1.763f+1.104f*sinf(a),-4.72f),.043f,.057f,METAL,ES_GILT);
    }
    es_roof(0,3.69f,0,10.34f,6.304f,6.04f,3.016f,.922f,.361f,1);
    es_roof(0,7.819f,0,7.651f,4.57f,3.475f,.084f,2.53f,.652f,1);
    es_roof(0,3.732f,5.58f,3.44f,1.81f,1.49f,.093f,1.058f,.29f,1);
    m_pop();
}

static void es_pavilion(float x) {
    es_set(x,0,-12,0);
    es_block(STONE,ES_BASE,0,-.165f,0,6.54f,.17f,6.54f);
    for(int i=-8;i<=8;i++)
        es_block(WOODEN,i%3?ES_WOOD:0x945540,0,.002f,.38f*i,6.46f,.02f,.373f);
    for(int i=0;i<4;i++){
        es_set(0,0,0,i*PI*.5f);
        es_block(STONE,ES_BASE,2.9f,.02f,2.9f,.512f,.271f,.512f);
        es_block(WOODEN,ES_RED,2.9f,.289f,2.9f,.239f,3.09f,.239f);
        es_block(METAL,ES_GILT,2.9f,.29f,2.9f,.265f,.073f,.265f);
        es_block(WOODEN,ES_LACQUER,2.9f,2.991f,2.9f,.482f,.224f,.482f);
        es_block(WOODEN,ES_RED,0,3.191f,2.9f,6.683f,.221f,.288f);
        es_block(WOODEN,ES_BEAM,0,3.405f,2.9f,7.042f,.149f,.382f);
        for(int k=-1;k<=1;k+=2){
            es_link(V(k*2.9f,2.534f,2.9f),V(k*2.17f,3.21f,2.9f),.164f,.131f,WOODEN,ES_WOOD);
            if(i%2==0)es_hanging(k*1.983f,3.21f,2.909f,.961f);
        }
        m_pop();
    }
    es_block(WOODEN,ES_BEAM,0,3.512f,0,6.318f,.183f,6.318f);
    es_roof(0,3.703f,0,4.18f,4.18f,.26f,.114f,2.101f,.516f,1);
    es_block(WOODEN,ES_RED,0,.019f,0,.703f,.693f,.62f);
    es_block(METAL,ES_GILT,0,.588f,0,.74f,.05f,.663f);
    es_block(WOODEN,ES_BEAM,0,.691f,0,.916f,.123f,.751f);
    m_pop();
}

static void es_terrace(void) {
    // Stone courses leave a clear climbing lip on the south face. The
    // east wing is capped at exactly the 4.30 m walkable roof elevation.
    es_set(12.5f,0,-20.5f,0);
    es_block(STONE,ES_RIM,0,-.16f,0,6.898f,4.391f,4.884f);
    for(int i=0;i<3;i++){
        es_set(0,0,0,i*PI*.5f);
        float length=i==1?5:7, radius=i==1?3.5f:2.5f;
        for(int row=0;row<9;row++){
            for(int j=0;j<(int)length+(row%2);j++){
                float a=fmaxf(0,j-(row%2)*.5f),b=fminf(length,j+1-(row%2)*.5f);
                float depth=(j+2*row)%3*.018f;
                unsigned color=(j+row*3)%4==0?0x84778b:(j+row)%3?0x70677e:0x615c76;
                es_block(STONE,color,(a+b-length)*.5f,row*.462f-.032f,radius-.043f,
                         b-a-.023f,.441f,.125f+depth);
            }
        }
        es_block(WOODEN,ES_RED,0,3.956f,radius,length,.142f,.187f);
        es_block(METAL,ES_COPPER,0,4.092f,radius,length,.037f,.201f);
        if(i>0){
            for(int k=-2;k<=2;k++){
                es_block(WOODEN,ES_RED,k*(length-.16f)*.25f,4.26f,radius-.041f,.123f,.913f,.123f);
                es_block(METAL,ES_COPPER,k*(length-.16f)*.25f,5.164f,radius-.041f,.15f,.076f,.15f);
            }
            for(int j=0;j<2;j++)es_block(WOODEN,ES_LACQUER,0,4.51f+j*.47f,radius-.041f,length,.092f,.09f);
        }
        m_pop();
    }
    es_block(PAVER,ES_BASE,0,4.113f,0,7.15f,.187f,5.146f);
    for(int k=-1;k<=1;k+=2)es_light(k*3.367f,4.3f,2.368f,.624f,0);
    m_pop();
}

static void es_bench(float x,float z) {
    es_set(x,0,z,x<0?PI:0);
    for(int i=-2;i<=2;i++)es_block(WOODEN,ES_WOOD,0,.456f,.123f*i,2.39f,.057f,.112f);
    for(int k=-1;k<=1;k+=2){
        for(int j=-1;j<=1;j+=2)es_block(WOODEN,ES_RED,k*1.014f,-.074f,j*.227f,.119f,.542f,.128f);
        es_block(WOODEN,ES_BEAM,k*1.014f,.503f,-.225f,.094f,.641f,.102f);
        es_block(METAL,ES_COPPER,k*1.014f,1.137f,-.225f,.115f,.06f,.121f);
        es_block(WOODEN,ES_BEAM,k*1.014f,.49f,.222f,.089f,.246f,.089f);
        es_block(WOODEN,ES_WOOD,k*1.014f,.712f,0,.117f,.068f,.623f);
    }
    es_block(WOODEN,ES_WOOD,0,1.025f,-.225f,2.17f,.096f,.077f);
    es_block(WOODEN,ES_WOOD,0,.592f,-.225f,2.09f,.066f,.069f);
    for(int i=-3;i<=3;i++)for(int k=-1;k<=1;k+=2)
        es_link(V(.274f*i-.136f,.836f-.17f*k,-.225f),V(.274f*i+.136f,.835f+.17f*k,-.225f),
                .036f,.044f,WOODEN,ES_WOOD);
    m_pop();
}

static void es_wall(float z,float extent,float angle) {
    es_set(0,0,0,angle);
    es_block(STONE,ES_BASE,0,-.19f,z,extent,.672f,.571f);
    es_block(STONE,0xbdb2b1,0,.471f,z,extent,1.486f,.363f);
    es_block(WOODEN,ES_BEAM,0,1.904f,z,extent,.122f,.453f);
    for(int i=-8;i<=8;i++) {
        float x=i*(extent-.428f)/16;
        es_block(WOODEN,ES_WOOD,x,.457f,z,.165f,1.582f,.475f);
        es_block(STONE,ES_ROCK,x,-.15f,z,.436f,.721f,.696f);
    }
    for(int k=-1;k<=1;k+=2) {
        es_set(0,2.131f,z+k*.185f,0);
        m_rx(k*.471f);
        es_block(TILES,ES_SLATE,0,-.062f,0,extent+.19f,.124f,.461f);
        m_pop();
    }
    es_block(TILES,ES_RIM,0,2.193f,z,extent+.29f,.118f,.21f);
    m_pop();
}

static void es_distant(float x,float z,int tiers,float width,float depth){
    es_set(x,0,z,0);
    for(int level=0;level<tiers;level++){
        float base=3.42f*level;
        es_block(WOODEN,ES_BEAM,0,base,0,width,3.56f,depth);
        for(int i=0;i<4;i++) {
            es_set(0,base,0,i*PI*.5f);
            float wide=i%2?depth:width,front=(i%2?width:depth)*.5f;
            es_block(EMIT,level%2?0x894444:0xca573e,0,.967f,front,wide-.752f,1.495f,.044f);
            for(int j=-3;j<=3;j++)es_block(WOODEN,ES_RED,(wide-.718f)*j/6,.756f,front,.181f,2.457f,.22f);
            es_block(WOODEN,ES_RED,0,.814f,front,wide,.203f,.431f);
            m_pop();
        }
        es_roof(0,base+3.198f,0,width*.5f+1.492f,depth*.5f+1.411f,
                level+1==tiers?width*.141f:width*.36f,
                level+1==tiers?.081f:depth*.35f,level+1==tiers?2.642f:1.12f,.683f,0);
        width*=.87f;depth*=.87f;
    }
    if(tiers>3)es_ring(tiers*3.42f+2.43f,.214f,.009f,3.113f,8,METAL,ES_GILT);
    m_pop();
}

// The upper east wing is beyond the back wall, clear of the playable
// rooftop. From the bridge its lit gallery is framed by the two boughs.
static void es_east_wing(void){
    es_set(15.22f,0,-37.54f,-.18f);
    for(int floor=0;floor<3;floor++){
        float y=floor*3.88f,w=15.2f-2.6f*floor,d=8.66f-1.15f*floor;
        es_block(WOODEN,ES_EBONY,0,y,0,w-.27f,3.84f,d-.27f);
        es_shoji(0,y,d*.5f,0,w,8-floor,0);
        for(int k=-1;k<=1;k+=2){
            es_shoji(k*w*.5f,y,0,k*PI*.5f,d,4,1);
            es_hanging(k*(w*.5f-.64f),y+3.51f,d*.5f+.48f,1.39f);
        }
        es_block(WOODEN,ES_BEAM,0,y+.39f,d*.5f+.34f,w+.92f,.213f,1.35f);
        es_block(WOODEN,ES_LACQUER,0,y+1.11f,d*.5f+.94f,w+.83f,.084f,.143f);
        for(int j=-12;j<=12;j++)
            es_block(WOODEN,ES_RED,j*(w+.71f)/24,y+.53f,d*.5f+.94f,.085f,.59f,.085f);
        es_roof(0,y+3.71f,0,w*.5f+2.07f,d*.5f+1.97f,
                floor==2?w*.23f:w*.46f,floor==2?.09f:d*.46f,
                floor==2?2.47f:1.24f,.86f,1);
    }
    m_pop();
}

static void estate(int open) {
    m_push();
    es_bridge(); es_hall(open); es_terrace();
    // The gate rests on the north bridge piers, clear of the player lane.
    es_gate(0,-8,2.08f/2.53f);
    es_gate(0,24,1);
    es_gate(20,-7,.842f);
    es_pavilion(-20); es_pavilion(20);
    es_bench(-17,18); es_bench(23,6);
    es_light(-8,0,9,1.03f,1);
    for(int k=-1;k<=1;k+=2) {
        for(int j=-1;j<=1;j+=2) {
            es_light(k*2.48f,0,j*14.7f,j>0?.871f:1.158f,1);
            for(int i=1;i<=3;i++)es_light(k*6.f*i,0,j*9.65f,.931f,1);
            es_light(k*16,0,j*5,.893f,1);
        }
        es_light(k*3.60f,0,20.05f,.86f,1);
        es_light(k*2.55f,0,28,1.058f,1);
        es_wall(k*31.7f,59.44f,0);
        es_wall(k*29.5f,63.587f,PI*.5f);
        es_distant(k*37.5f,11.f*k,2,10,12);
        es_distant(k*16.7f,39.1f,2,13,8);
    }
    // The spire sits to the west of the roof, not on the moon axis.
    es_distant(-9.75f,-38.6f,5,8.89f,8.89f);
    es_east_wing();
    m_pop();
}
#endif
