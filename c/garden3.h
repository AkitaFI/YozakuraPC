// Seeded garden plantings. Trunks and branches have collision-free crowns;
// the seed never depends on the camera or on animation time.
static const float orchard[][3]={
    {13.45f,21.6f,1.24f},{-5.9f,18,.96f},{5.7f,18.6f,1.04f},{-6,26,1.14f},{6,26,1.09f},
    {-11,15.6f,1.08f},{11.5f,15.8f,.96f},{-18,23,1.3f},{24,18,1.19f},
    {-24,2,1.4f},{25,-2,1.31f},{-15.1f,3,.92f},{15.1f,-3,1.01f},
    {-24,-21,1.22f},{23,-21,1.1f},{-13,-20,1.07f},{-11,-26,1.27f},
    {-6,-9.05f,.84f},{9.21f,-9.05f,.82f},{-25,26,1.32f},{24,26,1.28f},
    {-27,-9,1.4f},{27,-12,1.36f},{-16,-28,1.24f},{16,-27,1.31f}
};
static unsigned seed3;
static float rnd3(void){
    seed3=1664525u*seed3+1013904223u;
    return (seed3>>8)*(1.f/16777216.f);
}
static Vector3 polar3(float a,float d,float y){return V(sinf(a)*d,y,cosf(a)*d);}
// Small folded blossoms on the ends of the nearest sprays. Each flower
// faces outwards from its branch, independent of the camera.
static void blossom3(Vector3 p,float a,float radius,unsigned tint){
    Vector3 u=polar3(a+PI*.5f,radius,0);
    Vector3 v=polar3(a,radius*.48f,radius*.88f);
    Vector3 bowl=polar3(a,.19f*radius,-.1f*radius);
    Vector3 centre=Vector3Add(p,bowl);
    for(int j=0;j<5;j++){
        float t=1.256637f*j+a;
        Vector3 axis=Vector3Add(Vector3Scale(u,cosf(t)),Vector3Scale(v,sinf(t)));
        Vector3 side=Vector3Add(Vector3Scale(v,.43f*cosf(t)),Vector3Scale(u,-.43f*sinf(t)));
        Vector3 mid=Vector3Add(centre,Vector3Scale(axis,.64f));
        Vector3 l=Vector3Subtract(mid,side),r=Vector3Add(mid,side);
        tri(p,l,r,tint);
        tri(l,Vector3Add(centre,axis),r,j%2?tint:0xffd9ef);
    }
}

// A scalloped skirt of blossom wraps the shadow core. Alternating shoulder
// heights and overhanging edges avoid a stack of faceted horizontal cones.
static void spray3(Vector3 centre,float radius,float sway,int detail,int closeup) {
    static const unsigned shade[]={0x753566,0x86396e,0x934c7e,0x693967};
    static const unsigned mids[]={0xcc68a4,0xb85795,0xd07ba9,0xde82b5};
    static const unsigned tips[]={0xff92c7,0xffafd4,0xffd3eb,0xef83bf};
    int tone=(int)(4*rnd3());
    Vector3 peak=Vector3Add(centre,polar3(sway,.17f*radius,.44f*radius));
    Vector3 base=Vector3Add(centre,polar3(sway+PI,.07f*radius,-.29f*radius));
    int count=closeup?10:7;
    Vector3 lo[10],hi[10],normal[10];
    for(int j=0;j<count;j++){
        float a=sway+2*PI*j/count;
        float d=radius*(.63f+.27f*rnd3()),h=(.29f*rnd3()-.14f)*radius;
        Vector3 radial=polar3(a,d,h);
        radial.z*=.84f;
        lo[j]=Vector3Add(centre,radial);
        normal[j]=unit3(radial);
        hi[j]=Vector3Add(centre,Vector3Scale(radial,.74f));
        hi[j].y+=.252f*radius;
    }
    Vector3 up=V(0,1,0),down=V(0,-1,0);
    for(int j=0;j<count;j++){
        int k=(j+1)%count;
        Vector3 nj=unit3(Vector3Add(normal[j],up)),nk=unit3(Vector3Add(normal[k],up));
        smooth3(peak,hi[j],hi[k],up,nj,nk,mids[tone]);
        smooth3(hi[j],lo[j],lo[k],nj,normal[j],normal[k],mids[tone]);
        smooth3(hi[j],lo[k],hi[k],nj,normal[k],nk,mids[tone]);
        smooth3(base,lo[k],lo[j],down,normal[k],normal[j],shade[tone]);
        if(!closeup&&j%2)continue;
        float a=sway+2*PI*j/count;
        Vector3 lip=Vector3Add(lo[j],polar3(a,.17f*radius,-.08f*radius));
        Vector3 link=Vector3Lerp(lo[j],lo[k],.48f);
        Vector3 bud=Vector3Add(link,polar3(a,.19f*radius,.05f*radius));
        Vector3 side=polar3(a+PI*.5f,.16f*radius,.04f*radius);
        tri(hi[j],Vector3Subtract(lip,side),lip,mids[tone]);
        tri(hi[j],lip,bud,j%2?mids[tone]:tips[tone]);
        tri(hi[j],bud,hi[k],mids[tone]);
        tri(bud,Vector3Add(lip,side),lo[k],shade[tone]);
        if(closeup&&j%3==0){
            // Fine twigs pin the outer blossoms to the core. Density changes
            // add detail but do not shift any of the existing flowers.
            Vector3 end=Vector3Add(lip,polar3(a,.12f*radius,-.11f*radius));
            tri(lo[j],Vector3Lerp(lo[j],link,.13f),end,0x713a62);
            blossom3(end,a,radius*.105f,tips[j%4]);
            if(detail>=1)blossom3(bud,a+.7f,radius*.092f,tips[(j+1)%4]);
            if(detail>=2)blossom3(Vector3Add(lip,side),a-.43f,radius*.077f,tips[tone]);
        }
    }
}
static void blooms3(Vector3 tip,float size,int detail,int closeup){
    mat(LEAF);
    float sway=rnd3()*2*PI;
    for(int i=0;i<7;i++){
        float angle=sway+i*2.4f,rad=sqrtf(i/6.f);
        Vector3 v=Vector3Add(tip,polar3(angle,size*rad*1.09f,
            size*(.53f-.69f*rad+(rnd3()-.5f)*.39f)));
        spray3(v,size*(.55f+.32f*rnd3()),angle,detail,closeup);
    }
}
static void cherry3(float x,float z,float scale,int detail){
    int closeup=fabsf(x)<7 && z<19;
    m_push();m_move(x,-.08f,z);m_scale(scale,scale,scale);m_ry(2*PI*rnd3());
    mat(BARK);
    float lean=.13f+.25f*rnd3();
    Vector3 foot=V(0,0,0),knee=V(lean,1.58f,0),fork=V(-.18f,2.59f+.34f*rnd3(),.22f);
    tube(foot,knee,.39f,.265f,10,0x483046);
    tube(knee,fork,.275f,.216f,9,0x533049);
    for(int i=0;i<7;i++){
        mat(BARK);
        float angle=i*2.4f+.29f*rnd3();
        tube(V(.06f,.49f,0),polar3(angle,.94f,.022f),.18f,.02f,5,0x422d42);
        float d=i<5?2.08f+rnd3()*1.27f:rnd3()*1.53f;
        Vector3 start=i==0?knee:fork,end=polar3(angle,d,4.16f+1.75f*rnd3()+(i>=5?1.25f:0));
        Vector3 mid=Vector3Lerp(start,end,.57f);mid.y-=.28f;mid.z+=.36f;
        tube(start,mid,.155f,.085f,6,0x503045);tube(mid,end,.09f,.034f,5,0x583348);
        for(int j=-1;j<=1;j+=2){
            Vector3 twig=Vector3Add(end,polar3(angle+j*1.5f,1.02f,.21f));
            tube(mid,twig,.057f,.009f,4,0x663956);
        }
        blooms3(end,.91f+.41f*rnd3(),detail,closeup);
    }
    m_pop();
}

// The long boughs closest to the bridge carry smaller, trailing racemes.
// Only these two trees need full folded flowers at the silhouette.
static void raceme3(Vector3 start,int detail){
    static const unsigned petal[]={0xffc6e8,0xf58ac1,0xffe2eb,0xffa8d6};
    mat(LEAF);
    Vector3 cursor=start;
    float angle=2.f*PI*rnd3();
    for(int j=0;j<5+detail*2;j++){
        float a=angle+j*2.4f;
        Vector3 next=Vector3Add(cursor,polar3(angle,.012f,-.046f));
        Vector3 side=polar3(a,.011f,0);
        tri(Vector3Add(cursor,side),Vector3Subtract(cursor,side),next,0x815070);
        Vector3 c=Vector3Add(next,polar3(a,.043f,.015f));
        float r=.043f+.034f*rnd3();
        Vector3 right=polar3(a,r,.21f*r), up=V(0,r,.23f*r);
        unsigned col=petal[(int)(rnd3()*4)];
        for(int i=0;i<5;i++){
            float t=i*2*PI/5+.25f*j;
            Vector3 stem=Vector3Add(Vector3Scale(right,cosf(t)),Vector3Scale(up,sinf(t)));
            Vector3 wing=Vector3Add(Vector3Scale(right,-sinf(t)),Vector3Scale(up,cosf(t)));
            Vector3 tip=Vector3Add(c,stem);
            Vector3 l=Vector3Add(tip,Vector3Scale(wing,.32f));
            Vector3 q=Vector3Subtract(tip,Vector3Scale(wing,.32f));
            tip.z+=.21f*r;
            tri(c,l,tip,col);
            tri(c,tip,q,petal[(i+j)%4]);
        }
        cursor=next;
    }
}

// The painted branch starts at (0, .59). A gently folded surface attaches
// it to the wood, with a real depth offset between the hanging sprays.
static void bough3(Vector3 base,Vector3 reach,float height,float sweep){
    m_push();mat(BOUGH);
    Vector3 perp=unit3(V(-reach.z,0,reach.x));
    Vector3 row[7]={0};
    for(int y=0;y<=4;++y){
        float v=y*.25f;
        Vector3 prev=base,above=base;
        for(int x=0;x<=6;++x){
            float u=x/6.f;
            Vector3 p=Vector3Add(base,Vector3Scale(reach,u));
            p.y+=(.59f-v)*height;
            p=Vector3Add(p,Vector3Scale(perp,sweep*u*(sinf(PI*u)+.63f*(v-.59f))));
            if(x&&y){
                int first=points3;
                quad3(above,row[x],p,prev,0xffffff);
                if(failed3){m_pop();return;}
                const float l=(x-1)/6.f,h=v-.25f;
                Vector2 coords[]={{l,h},{u,h},{u,v},{u,v},{l,v},{l,h}};
                for(int j=0;j<6;++j)buffer3[first+j].uv=coords[j];
            }
            above=row[x];prev=p;row[x]=p;
        }
    }
    m_pop();
}

// Two old, leaning trees on stone shoals put silhouette and reflected
// blossom either side of the bridge. Local +X points towards the channel.
static void pond_cherry3(int side,int detail){
    float x=side<0?-6.65f:7.65f, z=side<0?-2.55f:-3.45f;
    m_push();m_move(x,0,z);m_scale(-side,1,1);
    mat(STONE);
    for(int i=0;i<10;i++){
        float a=2.4f*i,r=.41f+rnd3()*.43f;
        Vector3 p=polar3(a,1.f+.48f*rnd3(),-.15f);
        ball(p,V(r,.68f*r,.93f*r),7,3,i%2?0x656181:0x80819b);
    }
    ball(V(0,-.09f,0),V(1.73f,.54f,1.26f),10,4,0x4b5965);
    mat(GRASSMAT);ball(V(.07f,.29f,0),V(1.26f,.21f,.99f),9,3,0x517665);
    mat(BARK);
    Vector3 root=V(0,.26f,0),bend=V(-.38f,1.53f,-.12f);
    Vector3 fork=V(.29f,2.69f,.23f),split=V(.43f,3.36f,.13f);
    tube(root,bend,.57f,.4f,11,0x432c44);
    tube(bend,fork,.407f,.317f,10,0x442943);
    tube(fork,split,.32f,.21f,9,0x482b46);
    for(int i=0;i<9;i++){
        Vector3 p=polar3(2.4f*i,1.18f,.31f);
        tube(V(-.14f,.83f,.02f),p,.18f,.026f,6,0x442d41);
    }
    // The two skyline profiles and their inward-reaching boughs differ.
    static const float limbs[][4]={
        {2.12f,4.13f,1.14f,.97f},{2.47f,4.74f,-.87f,.89f},
        {1.13f,5.27f,.28f,1.19f},{.32f,5.88f,-1.87f,1.15f},
        {-1.77f,4.68f,-1.22f,1.31f},{-2.67f,3.96f,.59f,1.05f},
        {-.91f,5.65f,1.67f,1.24f},{.53f,4.63f,2.81f,.96f},
        {-.92f,3.59f,-2.53f,.84f},{-2.39f,3.46f,2.22f,.94f}
    };
    for(int i=0;i<10;i++){
        mat(BARK);
        const float *b=limbs[i];
        Vector3 origin=i==9?bend:(i%3?split:fork);
        Vector3 tip=V(b[0]+(side>0?-.52f:0),b[1]+(side>0?.72f:-.13f),b[2]);
        if(i==0){
            // The lamp hangs from the first limb, not the animated foliage.
            tip=V(fabsf(x)-5.f,3.53f,-2.f-z);
            es_hanging(tip.x,tip.y,tip.z,1.19f);
        }
        Vector3 mid=Vector3Lerp(origin,tip,.58f);
        mid.y-=.29f;
        mid.z+=.34f*sinf(i*2.4f);
        tube(origin,mid,.156f,.079f,7,0x492b49);
        tube(mid,tip,.083f,.031f,6,0x543054);
        for(int k=-1;k<=1;k+=2){
            Vector3 twig=Vector3Add(tip,polar3(2.4f*i+k*1.67f,.9f,.31f));
            tube(mid,twig,.044f,.008f,5,0x6b4060);
        }
        if(i<3 || i==5 || i==9){
            float s=i<3?1.f:-1.f;
            bough3(mid,V(s*(2.45f+.13f*i),.05f,1.13f*cosf(i*1.57f)),2.01f,.56f);
        }
        blooms3(Vector3Add(tip,V(0,i==0?.72f:.07f,0)),b[3]*(side>0&&i<2?.72f:1),detail,1);
    }
    // The uppermost branch leans towards the bridge, preserving an
    // opening above the far gate. Place it before the variable flower pass.
    Vector3 high=V(side<0?2.47f:1.95f,side<0?4.61f:5.46f,-.87f);
    Vector3 end=V(side<0?3.58f:3.4f,side<0?4.67f:5.69f,side<0?1.41f:1.95f);
    mat(BARK);tube(high,end,.064f,.016f,5,0x583451);
    blooms3(end,side<0?.78f:.64f,detail,1);
    unsigned state=seed3;
    if(side>0){
        // Low overhanging limbs frame the water from the bridge. Keep the
        // flower clusters off the player lane and leave a gap in the middle.
        static const float bow[][3]={{2.4f,2.64f,-.48f},{1.62f,2.2f,-.07f},
                {1.04f,2.33f,.29f},{1.81f,2.93f,.45f},{2.58f,2.39f,4.33f},
                {1.94f,2.84f,4.97f},{1.64f,2.06f,5.55f},{.54f,2.14f,5.18f}};
        for(int j=0;j<8;j++){
            Vector3 tip=V(bow[j][0],bow[j][1],bow[j][2]);
            Vector3 elbow=j<4?V(.94f,2.64f,-.24f):V(.42f,2.72f,3.05f);
            mat(BARK);
            if(!(j%4))tube(fork,elbow,.169f,.085f,7,0x472440);
            tube(elbow,tip,.079f,.018f,6,0x542c53);
            blooms3(tip,.64f+.18f*(j%3),detail,1);
            for(int k=0;k<5;k++)raceme3(Vector3Add(tip,polar3(k*2.4f,.56f,-.09f)),detail);
        }
        seed3=state;
    }
    for(int j=0;j<10+detail*4;j++){
        float angle=j*2.4f;
        Vector3 p=Vector3Add(end,polar3(angle,.46f+.46f*rnd3(),-.12f-.31f*rnd3()));
        raceme3(p,detail);
    }
    seed3=state;
    m_pop();
}

// A folded petal has a spine and a tiny cleft. Place them in short
// windrows along the threshold and rail where wind is interrupted.
static void litter3(float x,float y,float z,float a,float size,unsigned col){
    Vector3 p=V(x,y,z),u=polar3(a,size,0),v=polar3(a+PI*.5f,size*.54f,0);
    Vector3 end=Vector3Add(p,u);
    Vector3 crease=Vector3Lerp(p,end,.81f); crease.y+=.0024f;
    Vector3 l=Vector3Add(end,v),r=Vector3Subtract(end,v);
    Vector3 left=Vector3Lerp(l,p,.55f),right=Vector3Lerp(r,p,.55f);
    left=Vector3Add(left,Vector3Scale(v,.32f));
    right=Vector3Subtract(right,Vector3Scale(v,.32f));
    tri(p,left,crease,col);tri(left,l,crease,col);
    tri(p,crease,right,col);tri(right,crease,r,col);
}
static void garden3(int detail){
    seed3=130567;
    mat(GRASSMAT);box(V(0,-.43f,0),V(110,.72f,110),0x548163);
    mat(PAVER);
    box(V(0,-.095f,19.6f),V(6.5f,.19f,23),0xaca5b2);
    box(V(0,-.095f,-13),V(7,.19f,10),0xb7abba);
    for(int s=-1;s<=1;s+=2){
        box(V(0,-.095f,12*s),V(46,.198f,4),0xaaa1b0);
        box(V(s*19,-.095f,4),V(4,.194f,35),0xaba1b4);
    }
    box(V(10,-.095f,21.6f),V(20,.202f,3),0xada6b5);
    box(V(0,-.095f,-14.4f),V(33,.206f,7.2f),0xb6adb7);
    mat(WATER);quad3(V(-13.2f,-.048f,-8.17f),V(-13.2f,-.048f,8.17f),V(13.2f,-.048f,8.17f),V(13.2f,-.048f,-8.17f),0x337396);
    for(int i=0;i<(int)(sizeof(orchard)/sizeof(orchard[0]));i++)
        cherry3(orchard[i][0],orchard[i][1],orchard[i][2],detail);
    // Arching crowns over the approach to the bridge. Roots stay
    // outside the walkable path; only the sprays cross the path edge.
    unsigned restoreSeed=seed3;
    for(int bank=-1;bank<=1;bank+=2){
        for(int row=0;row<3;row++){
            float startZ=18.1f-4.45f*row,sign=(float)bank;
            Vector3 start=V(sign*(row==0?5.8f:6.f),2.61f,startZ);
            if(row>0){
                mat(BARK);
                tube(V(sign*6.f,-.14f,startZ),start,.235f,.129f,8,0x492a3c);
            }
            // Let the western sky show between two staggered sprays.
            float opening=bank<0 && row==1?.87f:0;
            Vector3 bend=V(sign*(3.86f+opening*.45f),3.49f+opening*.38f,startZ-.56f);
            Vector3 tip=V(sign*(1.78f+.66f*row+opening),3.88f+.37f*row+opening*.65f,startZ-.86f);
            mat(BARK);
            tube(start,bend,.119f,.078f,7,0x45263c);
            tube(bend,tip,.089f,.014f,6,0x623144);
            bough3(start,V(-sign*(3.80f+.23f*row-opening),.52f+opening*.6f,-.39f),2.54f,.89f*sign);
            bough3(bend,V(-sign*(2.55f-.28f*row-opening*.5f),.01f+opening*.52f,.56f),2.13f,-.62f*sign);
            if(detail>0)bough3(Vector3Lerp(start,bend,.6f),
                V(-sign*1.56f,.21f,-2.81f),1.9f,.82f);
            for(int k=0;k<4;k++){
                Vector3 q=Vector3Lerp(bend,tip,.26f*k+.19f);
                Vector3 leaf=Vector3Add(q,V(.15f*sign,.27f+rnd3()*.43f,k%2?.73f:-.59f));
                mat(BARK);tube(q,leaf,.042f,.011f,5,0x5b2f4a);
                blooms3(leaf,.65f+.22f*rnd3(),detail,1);
                if(detail>0)raceme3(Vector3Add(leaf,V(-.39f*sign,-.18f,0)),detail);
            }
        }
    }
    seed3=restoreSeed;
    pond_cherry3(-1,detail);
    pond_cherry3(1,detail);
    seed3=19871;
    for(int j=0;j<32;j++){
        float a=j*2.4f;
        Vector3 p=polar3(a,61+rnd3()*19,-12);
        // A broken mountain ridge avoids the repeated round silhouettes
        // of individual domes. The two slopes share a displaced crest.
        mat(STONE);
        float ridge=15.f+rnd3()*13.f;
        Vector3 peak=Vector3Add(p,polar3(a+1.57f,4.f,ridge));
        Vector3 root=Vector3Add(p,polar3(0,20,-.7f));
        Vector3 slope=Vector3Lerp(root,peak,.38f);
        for(int k=1;k<=12;k++){
            Vector3 next=Vector3Add(p,polar3(2*PI*k/12,20,-.7f));
            Vector3 high=Vector3Lerp(next,peak,.38f);
            if(k<12)high.y+=(rnd3()-.47f)*6.f;
            quad3(root,next,high,slope,0x3f4769);
            tri(slope,high,peak,k%3?0x465375:0x535a80);
            root=next;slope=high;
        }
    }
    for(int i=0;i<340+detail*110;i++){
        float x=rnd3()*55-27.5f,z=rnd3()*56-28;
        if(fabsf(x)<3.62f || (fabsf(x)<14&&fabsf(z)<8.35f) ||
           (fabsf(z+12)<4.2f||fabsf(z-12)<2.22f) || fabsf(fabsf(x)-19)<2.5f ||
           (z<-15 && x>-10 && x<16.6f) || (x>0&&x<20&&fabsf(z-21.6f)<1.95f))continue;
        mat(LEAF);
        float r=.2f+rnd3()*.58f;
        unsigned shade=i%2?0x436f60:0x497869;
        ball(V(x,-.05f,z),V(r,r*.75f,r*.86f),7,4,shade);
        for(int j=0;j<12;j++){
            float a=rnd3()*PI*2;
            Vector3 top=Vector3Add(V(x,0,z),polar3(a,r*.89f,r*(.36f+rnd3()*.41f)));
            tri(V(x,0,z),top,Vector3Add(top,polar3(a+1.6f,.18f,.112f)),j%2?0x66a278:0x4e8974);
            if(j%4==0)ball(top,V(.068f,.06f,.067f),4,2,j%8?0xffadc8:0xd9b3ff);
        }
    }
    seed3=95113;
    for(int i=0;i<112;i++){
        float a=i*2.4f,r=.2f+.31f*rnd3();
        Vector3 p=i%2?V((i%4==1?1:-1)*(2.53f+rnd3()*10.4f),-.12f,(i%8>4?1:-1)*7.98f):
            V((i%4==2?1:-1)*13.05f,-.11f,rnd3()*16-8);
        mat(STONE);ball(p,V(r,r*.76f,r*1.2f),7,4,0x777585);
        mat(LEAF);
        for(int j=0;j<6;j++){
            Vector3 v=Vector3Add(p,polar3(a+j,.3f,rnd3()*.15f));
            tri(v,Vector3Add(v,V(.065f,0,.035f)),Vector3Add(v,polar3(a+j,.13f,.43f+rnd3()*.38f)),0x80bd76);
        }
    }
    // Broken crescents of lily pads, with a gap down the reflected axis
    // and between the two shoals and the path to the eastern pavilion.
    seed3=7781;
    mat(LEAF);
    for(int i=0;i<19;i++){
        float cx=(i&1?1:-1)*(3.42f+rnd3()*8.91f);
        float cz=(i&2?1:-1)*(4.76f+rnd3()*2.51f);
        for(int j=0;j<6;j++){
            float a=j*2.4f+.56f*i,r=.091f+rnd3()*.116f;
            Vector3 c=Vector3Add(V(cx,-.034f+.002f*j,cz),polar3(a,sqrtf(j)*.31f,0));
            Vector3 last=Vector3Add(c,polar3(a,r,.005f));
            for(int k=1;k<=7;k++){
                Vector3 next=Vector3Add(c,polar3(a+.814f*k,r,.005f));
                tri(c,last,next,j%3?0x43786c:0x4c786e);
                last=next;
            }
            if(j==1)for(int k=0;k<7;k++){
                Vector3 tip=Vector3Add(c,polar3(k*.8976f,.094f,.083f));
                Vector3 wing=polar3(k*.8976f+1.57f,.038f,.001f);
                Vector3 mid=Vector3Lerp(c,tip,.66f);
                Vector3 l=Vector3Add(mid,wing),q=Vector3Subtract(mid,wing);
                tri(c,l,q,0xf084a5);tri(tip,q,l,0xffcfe7);
            }
        }
    }
    // Match the translucency of airborne petals once they settle.
    mat(17);
    seed3=32055;
    for(int j=0;j<590+detail*229;j++){
        float x=7*(rnd3()-.5f),z=37*rnd3()-11;
        if((j&3)==0){
            // Dense deposits around a few (not all) posts.
            int f=(j/4)%13;
            x=(f&1?1:-1)*(1.82f-.48f*rnd3());
            z=2.f*((f*3)%7-3)+(rnd3()-.5f)*1.75f;
        }
        int deck=fabsf(z)<8.2f;
        float y=deck?.0385f:.010f;
        if(deck&&fabsf(x)>1.99f)continue;
        float length=.027f+.032f*rnd3();
        litter3(x,y,z,2*PI*rnd3(),length,j%3?0xffc4d9:0xe381a7);
    }
}
