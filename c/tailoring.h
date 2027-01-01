#ifndef YOZAKURA_TAILORING_H
#define YOZAKURA_TAILORING_H

// Portrait-space registration in metres relative to the hip joint. A vertex
// always carries the UV of its rest position, even when its ribbon is moving.
static float b_ppm(int blue){return blue?548.f:604.f;}
static float b_row(int blue,float y){return (blue?255.f:182.f)+((blue?.6775f:.6673f)-y)*b_ppm(blue);}

static void b_sew(Vector2 a,Vector2 b,Vector2 c){
    if(failed3)return;
    buffer3[points3-3].uv=a;
    buffer3[points3-2].uv=b;
    buffer3[points3-1].uv=c;
}

static void b_fitting(const BSection *cut,int count,int blue){
    enum {panels=40};
    Vector3 old[panels],oldN[panels],p[panels],n[panels];
    Vector2 last[panels],uv[panels];
    unsigned wool=b_tunic(blue);
    mat(TAILORED);
    for(int i=0;i<count;i++){
        BSection a=cut[i?i-1:i],b=cut[i],c=cut[i+1<count?i+1:i];
        for(int j=0;j<panels;j++){
            float t=2*PI*j/panels,x=sinf(t),z=cosf(t);
            float y=b.y,v=b_row(blue,y),u=x*b.rx*b_ppm(blue);
            // Rolled V edge, turning into the back flap over the shoulders.
            float lip=blue?401.f-.0098f*u*u:329.f-3.56f*fabsf(u);
            float seam=b_sat(1.f-fabsf(v-lip)/(blue?11.f:8.f));
            float pad=(blue?.006f:.0038f)*seam*b_sat(4*z);
            float throat=blue?.54f:.59f;
            float scoop=b_sat((y-throat+.048f)/.048f)*b_sat(z*2.f);
            y-=scoop*(blue?.031f:.01f);
            p[j]=V(b.rx*x,y,b.z+b.rz*z+pad);
            Vector3 tangent=V(b.rx*z,0,-b.rz*x);
            Vector3 along=V((c.rx-a.rx)*x,c.y-a.y,c.z-a.z+(c.rz-a.rz)*z);
            n[j]=unit3(Vector3CrossProduct(tangent,along));
            // Extend the UV a little beyond the inked silhouette over the
            // side seam; do not repeat the front artwork around the back.
            float side=b_sat(1.f-2.8f*z);
            u=b_mix(u,x<0?-117.f:117.f,side);
            uv[j]=(Vector2){((blue?763.5f:256.5f)+u)/1024.f,(b_row(blue,y)+.5f)/1024.f};
        }
        if(i)for(int j=0;j<panels;j++){
            int k=(j+1)%panels;
            // The rear half uses a transparent texel; assign it per
            // triangle so it cannot interpolate across the front seam.
            Vector2 blank={.5f,.92f};
            int back=j>=panels/4 && j<3*panels/4;
            smooth3(old[j],old[k],p[k],oldN[j],oldN[k],n[k],wool);
            if(back)b_sew(blank,blank,blank);else b_sew(last[j],last[k],uv[k]);
            smooth3(old[j],p[k],p[j],oldN[j],n[k],n[j],wool);
            if(back)b_sew(blank,blank,blank);else b_sew(last[j],uv[k],uv[j]);
        }
        if(i==0||i==count-1){
            mat(CLOTH);
            for(int j=0;j<panels;j++){
                int k=(j+1)%panels;
                tri(V(0,b.y,b.z),p[i?j:k],p[i?k:j],i?0x222037:0x15122b);
            }
            mat(TAILORED);
        }
        memcpy(old,p,sizeof p);
        memcpy(oldN,n,sizeof n);
        memcpy(last,uv,sizeof uv);
    }
    mat(CLOTH);
}

// Two loose folded silk tails, following the artwork's unequal tips. Each
// cross section is a lens with front and reverse faces joined at the edges.
static void b_ribbon(const BSection *cut,int count,float time,float motion,int side){
    static const float rows[]={417,422,430,439,450,462,475,484,490,496,502,505};
    static const float outer[]={9,11,15,21,24,25,24,22,21,20,19,18};
    static const float inner[]={0,0,0,0,0,0,0,1,4,8,14,18};
    Vector3 previous[12],prevN[12],p[12],n[12];
    Vector2 last[12],uv[12];
    mat(TAILORED);
    for(int j=0;j<12;j++){
        float v=rows[j],fall=(v-417)/88;
        float y=.6775f-(v-255)/548.f;
        float gap=inner[j]+(side>0?fall*2.2f:0);
        float width=fmaxf(.2f,outer[j]+(side>0?fall*3.f:0)-gap);
        float wave=fall*fall*sinf(3.6f*time+side*.67f+fall)*(.003f+.012f*motion);
        float panel=b_surface(cut,count,y,0,.006f).z;
        for(int i=0;i<12;i++){
            float a=i*(2*PI/12),across=.5f+.5f*side*sinf(a);
            float u=side*(gap+width*across);
            float ridge=cosf(a)*(.003f+.002f*fall);
            float x=(u+5.f)/548.f+wave;
            float z=panel+.004f+ridge+.0025f*sinf(6*across)*fall+fall*fall*(.004f+.028f*motion);
            p[i]=V(x,y+wave*.22f,z);
            n[i]=unit3(V(.28f*sinf(a),-.08f,cosf(a)));
            uv[i]=(Vector2){(768.5f+u)/1024.f,(790.5f+v-410)/1024.f};
        }
        if(j)for(int i=0;i<12;i++){
            int k=(i+1)%12;
            smooth3(p[i],p[k],previous[k],n[i],n[k],prevN[k],0x9e3050);
            b_sew(uv[i],uv[k],last[k]);
            smooth3(p[i],previous[k],previous[i],n[i],prevN[k],prevN[i],0x9e3050);
            b_sew(uv[i],last[k],last[i]);
        }
        memcpy(previous,p,sizeof p);memcpy(prevN,n,sizeof n);memcpy(last,uv,sizeof uv);
    }
    mat(CLOTH);
}

static void b_school_coat(void){
    static const BSection coat[]={
        {-.090f,.154f,.115f,-.005f},{-.081f,.158f,.118f,-.005f},
        {-.024f,.156f,.113f,-.004f},{.043f,.15f,.106f,0},
        {.099f,.144f,.099f,0},{.127f,.136f,.095f,0},
        {.178f,.131f,.094f,0},{.25f,.136f,.101f,.002f},
        {.323f,.145f,.106f,.004f},{.381f,.154f,.108f,.005f},
        {.419f,.159f,.102f,.003f},{.455f,.163f,.088f,0},
        {.483f,.165f,.078f,0},{.497f,.15f,.074f,0},
        {.508f,.124f,.070f,0},{.523f,.080f,.063f,0},
        {.535f,.069f,.062f,0},{.546f,.068f,.062f,0},
        {.581f,.069f,.063f,0},{.59f,.068f,.061f,0}};
    int count=sizeof coat/sizeof *coat;
    b_fitting(coat,count,0);
    for(int s=-1;s<=1;s+=2){
        b_dart(coat,count,.355f,1.89f*s,.28f,2.6f*s,.052f*s,.13f*s,0x121125,0x232440);
        b_dart(coat,count,.194f,1.89f*s,.132f,2.9f*s,.058f*s,.14f*s,0x101128,0x212239);
        b_dart(coat,count,.108f,1.87f*s,-.069f,2.34f*s,.08f*s,-.13f*s,0x0c0d20,0x21223c);
        b_dart(coat,count,.157f,1.33f*s,.087f,.69f*s,.03f*s,-.09f*s,0x101124,0x232341);
        for(int i=1;i<13;i++)
            b_stitch(b_surface(coat,count,coat[i-1].y,1.58f*s,.0004f),
                     b_surface(coat,count,coat[i].y,1.58f*s,.0004f),.0011f,0x0e0e1e);
    }
    for(int i=1;i<17;i++){
        BSection a=coat[i-1],b=coat[i];
        b_stitch(V(0,a.y,a.z-a.rz),V(0,b.y,b.z-b.rz),.0012f,0x0e0f25);
    }
    // Three gold buttons visible in the portrait, centred at 349/425/501.
    mat(METAL);
    for(int i=0;i<3;i++){
        float y=.6673f-(349+76*i-182)/604.f;
        float z=b_surface(coat,count,y,0,.0015f).z;
        ball(V(0,y,z),V(.0095f,.0098f,.003f),14,6,0x765039);
        ball(V(0,y,z+.002f),V(.008f,.0083f,.003f),14,6,0xbf9269);
        ball(V(-.0024f,y+.0025f,z+.0047f),V(.0028f,.0022f,.0004f),7,4,0xffdfae);
    }
}

static void b_sailor(float time,float motion){
    static const BSection shirt[]={
        {.092f,.123f,.096f,0},{.116f,.126f,.098f,0},
        {.122f,.131f,.102f,0},{.132f,.137f,.106f,0},
        {.147f,.136f,.103f,0},{.179f,.128f,.097f,-.002f},
        {.20f,.124f,.098f,0},{.247f,.124f,.103f,.002f},
        {.278f,.131f,.111f,.005f},{.318f,.14f,.117f,.008f},
        {.347f,.142f,.117f,.009f},{.369f,.146f,.112f,.007f},
        {.389f,.15f,.106f,.005f},{.409f,.152f,.096f,.003f},
        {.438f,.154f,.087f,0},{.46f,.149f,.079f,0},
        {.476f,.132f,.069f,0},{.49f,.112f,.062f,0},
        {.51f,.076f,.054f,0},{.537f,.05f,.049f,0}};
    int count=sizeof shirt/sizeof *shirt;
    b_fitting(shirt,count,1);
    for(int s=-1;s<=1;s+=2){
        b_dart(shirt,count,.278f,1.86f*s,.15f,2.58f*s,.091f*s,.125f*s,0x978aa8,0xe1d8e8);
        b_dart(shirt,count,.155f,1.75f*s,.136f,2.89f*s,.065f*s,.034f*s,0x8e809b,0xe7d9ed);
        b_dart(shirt,count,.266f,1.20f*s,.142f,.82f*s,.041f*s,-.111f*s,0x9485a6,0xe9dbea);
        // Sailor flap over the back, with a bound edge and inset braid.
        for(int j=0;j<9;j++){
            float a=s*(PI-1.09f*j/9),b=s*(PI-1.09f*(j+1)/9);
            float dy=.039f*j/9.f,dy1=.039f*(j+1)/9.f;
            for(int k=0;k<8;k++){
                float f=k/8.f,g=(k+1)/8.f;
                float y0=.318f+dy,y1=.318f+dy1;
                float y2=.531f-dy*1.52f,y3=.531f-dy1*1.52f;
                quad3(b_surface(shirt,count,b_mix(y0,y2,f),a,.005f),
                      b_surface(shirt,count,b_mix(y1,y3,f),b,.005f),
                      b_surface(shirt,count,b_mix(y1,y3,g),b,.005f),
                      b_surface(shirt,count,b_mix(y0,y2,g),a,.005f),0x292947);
            }
            b_stitch(b_surface(shirt,count,.334f+dy,a,.006f),
                     b_surface(shirt,count,.334f+dy1,b,.006f),.003f,0xc4b8d0);
        }
        b_ribbon(shirt,count,time,motion,s);
    }
    b_band(.088f,.137f,.139f,.109f,0x24223c);
}
#endif
