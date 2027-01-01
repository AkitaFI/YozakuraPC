// Static joinery and stonework for the walkable garden. Coordinates are in
// metres. The larger pieces fit inside existing blockers or beyond the fence.
#ifndef YOZAKURA_ROAM_DETAIL_H
#define YOZAKURA_ROAM_DETAIL_H

// A closed beam with a rectangular cross-section. Passing the same width
// vector to successive sections keeps the joins flush along a curved rail.
static void gd_beam(int m, P a, P b, P half, P rise, Color col) {
    P l=Vector3Subtract(a,half), r=Vector3Add(a,half);
    P L=Vector3Subtract(b,half), R=Vector3Add(b,half);
    P lu=Vector3Add(l,rise),ru=Vector3Add(r,rise);
    P Lu=Vector3Add(L,rise),Ru=Vector3Add(R,rise);
    float u=Vector3Distance(a,b)*.65f,v=Vector3Length(rise)*.65f,w=Vector3Length(half)*1.3f;
    quad(m,lu,Lu,Ru,ru,u,w,col);
    quad(m,l,L,Lu,lu,u,v,tint(col,.86f));
    quad(m,r,R,Ru,ru,u,v,tint(col,.78f));
    quad(m,l,L,R,r,u,w,tint(col,.48f));
    quad(m,l,r,ru,lu,w,v,tint(col,.72f));
    quad(m,L,R,Ru,Lu,w,v,tint(col,.72f));
}

// Turned metal, lacquer and stone profiles. Each new segment shares its
// neighbouring ring; the ends are embedded in a pedestal or close to a tip.
static void gd_band(int m,P p,float r,float end,float h,int n,Color color) {
    for(int i=0;i<n;i++) {
        float a=2*PI*i/n,b=2*PI*(i+1)/n;
        P lo=offset(p,r*cosf(a),0,r*sinf(a)),hi=offset(p,end*cosf(a),h,end*sinf(a));
        P l=offset(p,r*cosf(b),0,r*sinf(b)),u=offset(p,end*cosf(b),h,end*sinf(b));
        float f=.76f+.15f*cosf(a+.6f)+.085f*cosf(a*3.f);
        quad(m,hi,u,l,lo,.65f*(r+end)*PI/n,h*.65f,tint(color,f));
    }
}

static void gd_finial(P p,float scale) {
    static const float r[]={.151f,.15f,.081f,.124f,.128f,.098f,.046f,0};
    static const float y[]={0,.031f,.062f,.11f,.164f,.221f,.255f,.341f};
    for(int i=0;i<7;i++)
        gd_band(i==0||i==2||i==5?BRASS:ROOF,offset(p,0,scale*y[i],0),
                scale*r[i],scale*r[i+1],scale*(y[i+1]-y[i]),8,WHITE);
}

static void gd_bridge(void) {
    // Continuous arched balustrades, dark capping rails and edge inlays.
    for(int k=-1;k<=1;k+=2) {
        float x=2.10f*k;
        for(int i=-16;i<16;i++) {
            float z=.5f*i;
            P a=V(x,bridge(z),z),b=V(x,bridge(z+.5f),z+.5f);
            gd_beam(VERMILION,offset(a,0,-.34f,0),offset(b,0,-.34f,0),V(.139f,0,0),V(0,.46f,0),WHITE);
            gd_beam(WOOD,offset(a,0,-.36f,0),offset(b,0,-.36f,0),V(.148f,0,0),V(0,.071f,0),WHITE);
            gd_beam(VERMILION,offset(a,0,.408f,0),offset(b,0,.408f,0),V(.071f,0,0),V(0,.103f,0),WHITE);
            gd_beam(VERMILION,offset(a,0,.84f,0),offset(b,0,.84f,0),V(.105f,0,0),V(0,.146f,0),WHITE);
            gd_beam(ROOF,offset(a,0,.982f,0),offset(b,0,.982f,0),V(.119f,0,0),V(0,.052f,0),WHITE);
            gd_beam(VERMILION,offset(a,0,1.03f,0),offset(b,0,1.03f,0),V(.092f,0,0),V(0,.027f,0),WHITE);
            // Copper straps pin intermediate spindles into the lower rail.
            if(i%4) {
                box(VERMILION,offset(a,0,.095f,0),.082f,.77f,.082f,WHITE);
                box(BRASS,offset(a,0,.35f,0),.093f,.065f,.093f,C(202,176,169));
                box(WOOD,offset(a,0,.531f,0),.104f,.043f,.104f,WHITE);
            }
            // Recessed plank seams with a narrow lit edge cut across the deck.
            if(k==1) {
                gd_beam(WOOD,offset(a,-2.1f,.003f,0),offset(a,-2.1f,.003f,.016f),
                        V(2.04f,0,0),V(0,.003f,0),C(102,92,115));
            }
        }
        for(int i=-4;i<=4;i++) {
            float z=2.f*i;
            P a=V(x,bridge(z),z);
            if(i==4) { // Closing post at the near end of cross_pond().
                box(VERMILION,offset(a,0,-.59f,0),.24f,1.7f,.24f,WHITE);
                box(BRASS,offset(a,0,1.11f,0),.28f,.10f,.28f,WHITE);
            }
            box(WOOD,offset(a,0,.105f,0),.34f,.106f,.34f,WHITE);
            box(BRASS,offset(a,0,.207f,0),.29f,.034f,.29f,WHITE);
            box(ROOF,offset(a,0,1.062f,0),.302f,.057f,.302f,WHITE);
            box(ROOF,offset(a,0,1.193f,0),.31f,.043f,.31f,WHITE);
            gd_finial(offset(a,0,1.232f,0),1.04f);
            if(i%2==0 && abs(i)<4) {
                box(WOOD,V(x,-.7f,z),.34f,a.y+.53f,.36f,WHITE);
                box(STONE,V(x,-.67f,z),.53f,.58f,.57f,WHITE);
                if(k==1)box(WOOD,offset(a,-x,-.39f,0),4.96f,.22f,.26f,WHITE);
            }
        }
    }
}

// A small hipped roof above each existing stone lantern. The four diagonal
// seams catch the sky light; the open frame reveals the patterned shoji.
static void gd_lamp(P p) {
    box(STONE,offset(p,0,.187f,0),.46f,.094f,.46f,WHITE);
    box(ROOF,offset(p,0,.276f,0),.286f,.116f,.286f,WHITE);
    box(BRASS,offset(p,0,.39f,0),.251f,.032f,.251f,WHITE);
    box(WOOD,offset(p,0,.863f,0),.334f,.106f,.334f,WHITE);
    box(BRASS,offset(p,0,1.032f,0),.557f,.027f,.557f,WHITE);
    box(ROOF,offset(p,0,1.59f,0),.485f,.052f,.485f,WHITE);
    for(int i=0;i<4;i++) {
        int a=i<2?1:-1,b=i==0||i==3?1:-1;
        P lo=offset(p,a*.206f,1.078f,b*.206f);
        box(WOOD,lo,.042f,.53f,.042f,WHITE);
        P u=offset(p,a*.376f,1.703f,b*.376f),v=offset(p,b*.376f,1.703f,-a*.376f);
        P m=offset(p,a*.086f,1.877f,b*.086f),n=offset(p,b*.086f,1.877f,-a*.086f);
        quad(ROOF,u,v,n,m,.31f,.192f,tint(WHITE,.72f+.078f*i));
        gd_beam(ROOF,u,m,V(.014f*b,0,-.014f*a),V(0,.026f,0),WHITE);
    }
    gd_finial(offset(p,0,1.871f,0),.73f);
    shade(offset(p,0,.017f,0),1.11f,1.11f);
}

// Chochin: hanging cord, ribs, paper body, lacquered caps and a tassel.
// Sample a light patch of the paper texture, not an entire sliding window.
static void gd_chochin(P top,float drop,float s) {
    P center=offset(top,0,-drop-.336f*s,0);
    box(WOOD,offset(top,0,-drop-.045f,0),.021f,drop+.047f,.021f,WHITE);
    static const float y[]={-.29f,-.245f,-.14f,0,.14f,.245f,.29f};
    static const float r[]={.115f,.177f,.21f,.221f,.21f,.177f,.115f};
    for(int i=0;i<12;i++) {
        float a=PI*i/6,b=PI*(i+1)/6;
        float f=.91f+.084f*cosf(a);
        for(int j=0;j<6;j++) {
            float u=s*r[j],v=s*r[j+1],l=s*y[j],h=s*y[j+1];
            P A=offset(center,u*cosf(a),l,u*sinf(a)),B=offset(center,u*cosf(b),l,u*sinf(b));
            P D=offset(center,v*cosf(a),h,v*sinf(a)),E=offset(center,v*cosf(b),h,v*sinf(b));
            Color col=tint(C(255,177,137),f*(.99f-.088f*fabsf(j-2.5f)));
            int count=geom[PAPER].count;
            quad(PAPER,A,B,E,D,.16f,.084f,col);
            for(int n=count;n<count+6;n++){
                geom[PAPER].data[n].uv.x+=.044f;
                geom[PAPER].data[n].uv.y+=.041f;
            }
            if(j>0) {
                // Project the bamboo rib outside the expanding lower paper
                // panels as well as the upper, tapering half of the lantern.
                P q=offset(A,.006f*s*cosf(a),0,.006f*s*sinf(a));
                P t=offset(B,.006f*s*cosf(b),0,.006f*s*sinf(b));
                quad(WOOD,q,t,offset(t,0,.009f*s,0),offset(q,0,.009f*s,0),.1f,.03f,C(229,177,144));
            }
        }
    }
    for(int k=-1;k<=1;k+=2) {
        P p=offset(center,0,k*.283f*s,0);
        gd_band(ROOF,p,.131f*s,.131f*s,.062f*s*k,10,WHITE);
        gd_band(BRASS,offset(p,0,.062f*s*k,0),.13f*s,0,.019f*s*k,10,C(197,177,161));
    }
    gd_band(VERMILION,offset(center,0,-.36f*s,0),.015f*s,.05f*s,-.15f*s,6,WHITE);
    card(GLOW,center,1.45f*s,1.65f*s,WHITE);
}

static void gd_torii(float x,float z,float s) {
    P p=V(x,0,z);
    for(int k=-1;k<=1;k+=2) {
        P post=offset(p,2.31f*k*s,0,0);
        box(ROOF,offset(post,0,.382f*s,0),.502f*s,.379f*s,.502f*s,WHITE);
        box(STONE,offset(post,0,.322f*s,0),.623f*s,.118f*s,.623f*s,WHITE);
        box(BRASS,offset(post,0,3.434f*s,0),.478f*s,.078f*s,.478f*s,WHITE);
        box(WOOD,offset(post,0,4.296f*s,0),.632f*s,.174f*s,.632f*s,WHITE);
        box(VERMILION,offset(post,0,4.459f*s,0),.915f*s,.143f*s,.695f*s,WHITE);
        for(int i=0;i<5;i++) {
            float a=i*.2f,b=a+.2f;
            P l=offset(p,(2.42f+1.55f*a)*s*k,(4.892f+a*a*.328f)*s,0);
            P h=offset(p,(2.42f+1.55f*b)*s*k,(4.892f+b*b*.328f)*s,0);
            gd_beam(ROOF,l,h,V(0,0,.361f*s),V(0,.242f*s,0),WHITE);
            gd_beam(VERMILION,offset(l,0,-.113f*s,0),offset(h,0,-.113f*s,0),
                    V(0,0,.297f*s),V(0,.116f*s,0),WHITE);
        }
        gd_chochin(offset(p,k*1.72f*s,3.56f*s,0),.19f*s,.93f*s);
        // Shrine plaque with inset panel and raised lozenge, visible both ways.
        box(ROOF,offset(p,0,3.839f*s,.194f*s*k),.432f*s,.825f*s,.027f*s,WHITE);
        for(int j=-1;j<=1;j+=2) {
            P l=offset(p,.149f*j*s,4.25f*s,.216f*s*k);
            for(int n=-1;n<=1;n+=2)
                gd_beam(BRASS,l,offset(l,-.149f*j*s,.235f*n*s,0),
                        V(.021f*s,0,0),V(0,0,.042f*s*k),WHITE);
        }
    }
    // A gently sagging braided rope and folded shide above head height.
    for(int i=-12;i<12;i++) {
        float a=i/12.f,b=(i+1)/12.f;
        P l=offset(p,a*2.31f*s,(3.23f+.248f*a*a)*s,.054f*s);
        P h=offset(p,b*2.31f*s,(3.23f+.248f*b*b)*s,.054f*s);
        gd_beam(WOOD,l,h,V(0,0,.027f*s),V(0,.055f*s,0),WHITE);
        if(abs(i)>6||i%3)continue;
        for(int j=0;j<3;j++){
            P end=offset(l,(j%2?-.089f:.089f)*s,-.102f*s,.014f*s);
            gd_beam(STONE,l,end,V(.049f*s,0,0),V(0,0,.01f*s),WHITE);
            l=end;
        }
    }
}

static void gd_rock(float x,float z,float w,float d,float h) {
    P lower[7],edge[7],top[7];
    float a=range(0,6.28f);
    Color col=tint(C(208,220,242),range(.62f,1.f));
    for(int i=0;i<7;i++) {
        float t=a+(i+range(0,.27f))*2*PI/7;
        float u=cosf(t)*w,v=sinf(t)*d;
        lower[i]=V(x+u*.84f,-.41f,z+v*.84f);
        edge[i]=V(x+u,h*range(.01f,.5f)-.081f,z+v);
        top[i]=V(x+u*.54f,h*range(.68f,1.f),z+v*.54f);
    }
    for(int i=0;i<7;i++) {
        int j=(i+1)%7;
        quad(STONE,lower[i],lower[j],edge[j],edge[i],.33f,.42f,tint(col,.51f));
        quad(STONE,edge[i],edge[j],top[j],top[i],.38f,.31f,tint(col,range(.66f,.92f)));
        vertex(STONE,top[i],0,0,col);vertex(STONE,top[j],.34f,0,col);
        vertex(STONE,V(x,h,z),.18f,.27f,col);
    }
}

static void gd_bench(P p) {
    float k=p.x<0?1.f:-1.f;
    for(int i=0;i<5;i++)
        box(WOOD,offset(p,0,.474f,.126f*(i-2)),2.45f,.047f,.117f,tint(WHITE,.82f+i*.041f));
    for(int i=-1;i<=1;i+=2) {
        P leg=offset(p,i*1.04f,0,0);
        box(ROOF,leg,.156f,.094f,.654f,WHITE);
        box(VERMILION,offset(leg,0,.091f,0),.133f,.346f,.634f,WHITE);
        box(WOOD,offset(leg,0,.449f,k*.261f),.098f,.613f,.093f,WHITE);
        box(BRASS,offset(leg,0,1.038f,k*.261f),.113f,.047f,.112f,WHITE);
        gd_finial(offset(leg,0,1.079f,k*.261f),.39f);
        box(WOOD,offset(leg,0,.511f,-k*.185f),.089f,.173f,.089f,WHITE);
        box(WOOD,offset(leg,0,.676f,0),.123f,.073f,.573f,WHITE);
    }
    box(VERMILION,offset(p,0,.619f,k*.261f),2.08f,.058f,.067f,WHITE);
    box(WOOD,offset(p,0,.901f,k*.261f),2.16f,.104f,.087f,WHITE);
    for(int i=-4;i<=4;i++) {
        float x=.214f*i;
        for(int j=-1;j<=1;j+=2)for(int n=-1;n<=1;n+=2) {
            P a=offset(p,x,.766f+.138f*j,k*.261f);
            gd_beam(WOOD,a,offset(a,.1f*n,-.138f*j,0),V(.018f,0,0),V(0,0,.031f),WHITE);
        }
    }
    shade(p,2.98f,1.29f);
}

// Raised eave supports and barge boards under the existing roof meshes.
static void gd_eaves(P p,float w,float d,int count) {
    for(int k=-1;k<=1;k+=2) {
        box(VERMILION,offset(p,0,-.474f,k*(d*.5f-.77f)),w-1.13f,.184f,.208f,WHITE);
        box(WOOD,offset(p,k*(w*.5f-.77f),-.474f,0),.208f,.184f,d-1.13f,WHITE);
        for(int j=0;j<=count;j++) {
            float u=(float)j/count-.5f;
            P a=offset(p,u*(w-1.59f),-.451f,k*(d*.5f-.698f));
            P b=offset(p,k*(w*.5f-.698f),-.45f,u*(d-1.59f));
            box(WOOD,a,.126f,.193f,1.16f,WHITE);
            box(WOOD,b,1.16f,.193f,.126f,WHITE);
            if(j%2==0) {
                box(VERMILION,offset(a,0,-.142f,-k*.251f),.33f,.151f,.647f,WHITE);
                box(VERMILION,offset(b,-k*.251f,-.142f,0),.647f,.151f,.33f,WHITE);
            }
        }
    }
}

static void gd_villa(P p,float w,float d,int floors) {
    box(STONE,p,w+.38f,.97f,d+.38f,WHITE);
    for(int floor=0;floor<floors;floor++) {
        float y=p.y+.86f+floor*3.26f;
        box(WOOD,V(p.x,y,p.z),w,3.18f,d,WHITE);
        for(int k=-1;k<=1;k+=2) {
            float a=p.x+k*w*.5f,b=p.z+k*d*.5f;
            box(PAPER,V(p.x,y+.74f,b),w-.22f,1.82f,.061f,C(229,193,183));
            box(PAPER,V(a,y+.74f,p.z),.061f,1.82f,d-.22f,C(214,172,156));
            for(int i=-2;i<=2;i++) {
                box(VERMILION,V(p.x+i*.247f*w,y,b),.154f,3.03f,.185f,WHITE);
                if(abs(i)<2)box(VERMILION,V(a,y,p.z+i*.247f*d),.185f,3.03f,.154f,WHITE);
            }
            box(VERMILION,V(p.x,y+.592f,b),w+.39f,.152f,.29f,WHITE);
            box(VERMILION,V(a,y+.592f,p.z),.291f,.152f,d+.39f,WHITE);
        }
        roof(p.x,y+3.18f,p.z,w+2.21f,d+2.21f,floor==floors-1?2.76f:1.24f);
        w-=1.22f;d-=1.22f;
    }
}

static void gd_estate(void) {
    gd_eaves(V(0,3.93f,-23),21.1f,13,24);
    gd_eaves(V(0,7.45f,-23),14.7f,9,16);
    for(int k=-1;k<=1;k+=2) {
        gd_eaves(V(k*20,3.72f,-12),8.76f,8.76f,10);
        gd_finial(V(5.281f*k,6.256f,-23),1.56f);
        gd_finial(V(3.674f*k,10.527f,-23),1.81f);
        for(int j=-1;j<=1;j+=2) {
            gd_chochin(V(k*20+2.16f*j,3.44f,-8.813f),.27f,1.08f);
            gd_chochin(V(k*20+2.17f*j,3.44f,-14.976f),.193f,.89f);
            gd_finial(V(k*20+2.142f*j,6.42f,-12),1.28f);
            for(int i=-1;i<=1;i+=2) {
                P p=V(k*20+3.1f*j,0,-12+i*3.1f);
                box(ROOF,offset(p,0,.12f,0),.42f,.326f,.42f,WHITE);
                box(BRASS,offset(p,0,2.71f,0),.324f,.084f,.324f,WHITE);
                box(VERMILION,offset(p,0,2.947f,0),.55f,.162f,.55f,WHITE);
                box(WOOD,offset(p,0,3.1f,0),.81f,.153f,.81f,WHITE);
            }
        }
        for(int i=0;i<4;i++)
            gd_chochin(V(k*(2.423f+i*1.872f),3.617f,-17.397f),.242f,1.13f);
        // Continuous sill, head and kick rails over the actual wall extents.
        for(int i=0;i<3;i++) {
            float y=i==0?.2f:i==1?.673f:3.003f;
            box(WOOD,V(k*5.28f,y,-18),7.51f,.128f,.316f,WHITE);
            box(WOOD,V(k*9,y,-23),.316f,.128f,10.1f,WHITE);
            if(k==1)box(WOOD,V(0,y,-28),18.11f,.128f,.316f,WHITE);
        }
        box(VERMILION,V(k*1.547f,.142f,-18),.204f,3.34f,.312f,WHITE);
        box(BRASS,V(k*1.547f,.278f,-18),.232f,.123f,.331f,WHITE);
        box(BRASS,V(k*1.547f,3.103f,-18),.232f,.118f,.331f,WHITE);
        box(WOOD,V(k*5.36f,.407f,-18),7.26f,.069f,.269f,WHITE);
        // Ceiling rafters and tatami borders leave the centre aisle open.
        for(int j=0;j<6;j++) {
            float z=-18.68f-1.648f*j;
            box(WOOD,V(k*4.5f,3.32f,z),9,.292f,.197f,WHITE);
            box(ROOF,V(k*5.204f,.142f,z),7.41f,.004f,.034f,C(138,124,151));
        }
        box(BRASS,V(1.379f*k,.155f,-21.546f),.024f,.004f,6.87f,C(193,161,157));
        box(ROOF,V(1.467f*k,.141f,-22.99f),.09f,.007f,9.69f,WHITE);
        gd_chochin(V(k*2.93f,3.52f,-20.33f),.23f,.94f);
        gd_chochin(V(k*2.93f,3.52f,-25.27f),.23f,.94f);
        for(int i=0;i<3;i++) {
            // The rows of existing desks get shallow framed drawers,
            // brass pulls, paper lantern frames and stacked bound volumes.
            P p=V(k*6.4f,.14f,-25.1f+i*3.f);
            box(WOOD,offset(p,0,.61f,0),3.56f,.078f,.96f,WHITE);
            box(ROOF,offset(p,0,.063f,0),3.48f,.081f,.89f,WHITE);
            for(int j=-1;j<=1;j+=2) {
                for(int n=-1;n<=1;n++) {
                    P face=offset(p,n*1.106f,.199f,j*.431f);
                    box(VERMILION,face,1.043f,.343f,.023f,C(179,175,188));
                    box(WOOD,offset(face,0,.027f,j*.016f),.979f,.285f,.025f,WHITE);
                    box(BRASS,offset(face,0,.151f,j*.043f),.18f,.038f,.043f,WHITE);
                }
                for(int n=-1;n<=1;n+=2)
                    box(WOOD,offset(p,.159f*j,.689f,.159f*n),.026f,.367f,.026f,WHITE);
                for(int n=0;n<3+i;n++) {
                    float x=j*(1.07f+.038f*(n%2));
                    box(n%2?VERMILION:ROOF,offset(p,x,.691f+n*.06f,0),.545f,.057f,.343f,WHITE);
                    box(STONE,offset(p,x,.701f+n*.06f,0),.523f,.035f,.354f,C(235,216,179));
                }
            }
            box(ROOF,offset(p,0,1.046f,0),.393f,.044f,.393f,WHITE);
            gd_finial(offset(p,0,1.084f,0),.481f);
        }
    }
}

static void garden_details(void) {
    unsigned saved=rng;
    rng=1567049;
    gd_bridge();
    gd_torii(0,24,1.22f);
    gd_torii(20,-7,.72f);
    gd_estate();
    for(int k=-1;k<=1;k+=2) {
        for(int n=-1;n<=1;n+=2) {
            gd_lamp(V(k*2.68f,0,n*8.68f));
            gd_lamp(V(k*14.5f,0,n*9.7f));
            gd_lamp(V(k*21.6f,0,n*3.9f));
            gd_lamp(V(k*3.28f,0,n*14.34f));
            for(int i=0;i<15;i++) {
                float x=k*(2.73f+i*.71f+range(-.1f,.1f)),z=n*range(7.71f,7.99f);
                float w=range(.36f,.63f),d=range(.26f,.52f),h=range(.072f,.34f);
                gd_rock(x,z,w,d,h);
            }
        }
        gd_lamp(V(k*2.85f,0,20.48f));
        gd_lamp(V(k*11,0,23));
        gd_lamp(V(k*2.32f,0,-16.68f));
        for(int i=-11;i<=11;i++) {
            float x=k*range(12.69f,12.981f),z=.66f*i;
            float w=range(.24f,.47f),d=range(.36f,.59f),h=range(.13f,.45f);
            gd_rock(x,z,w,d,h);
        }
        gd_villa(V(k*37.3f,0,-17.f+k*3.8f),8.6f,10.7f,2);
        gd_villa(V(k*37.2f,0,14.f+k*2.6f),8.7f,12.52f,k==1?3:2);
        gd_villa(V(k*15.7f,0,38.44f),11.8f,7.3f,2);
    }
    gd_lamp(V(objects[14],ground(objects[14],objects[15]),objects[15]));
    for(int i=8;i<10;i++) {
        float x=objects[2*i],z=objects[2*i+1];
        gd_bench(V(x,ground(x,z),z));
    }
    rng=saved;
}
#endif
