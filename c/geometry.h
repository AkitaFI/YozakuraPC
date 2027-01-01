// Geometry shared by the static garden and animated, articulated figures.
// Column basis: translate, rotate and scale relative to the parent joint.
enum {FLAT,SKIN,HAIR,CLOTH,LEATHER,METAL,WOODEN,STONE,TILES,EMIT,LEAF,GRASSMAT,PAVER,BARK,WATER,SKY,FACE,PETAL,COIFFURE,TAILORED,THROAT,BOUGH};
static inline Vector3 V(float x,float y,float z){return (Vector3){x,y,z};}
typedef struct {Vector3 o,x,y,z; int material;} Frame3;
typedef struct {Vector3 pos,n; unsigned char rgba[4]; Vector2 uv;} MeshPoint;
typedef struct {unsigned vao,vbo; int count,capacity;} Group3;
static Frame3 joint,parents[48];
static int depth3,points3,reserved3,failed3;
static MeshPoint *buffer3;
static void begin_group(void){
    joint=(Frame3){V(0,0,0),V(1,0,0),V(0,1,0),V(0,0,1),0};
    points3=depth3=failed3=0;
}
static void m_push(void){parents[depth3++]=joint;}
static void m_pop(void){joint=parents[--depth3];}
static void mat(int id){joint.material=id;}
static inline Vector3 transform3(Vector3 p){
    return Vector3Add(Vector3Add(Vector3Scale(joint.x,p.x),Vector3Scale(joint.y,p.y)),Vector3Scale(joint.z,p.z));
}
static void m_move(float x,float y,float z){joint.o=Vector3Add(joint.o,transform3(V(x,y,z)));}
static void rotate_pair(Vector3 *a,Vector3 *b,float angle){
    float co=cosf(angle),si=sinf(angle);Vector3 u=*a,v=*b;
    *a=Vector3Add(Vector3Scale(u,co),Vector3Scale(v,si));
    *b=Vector3Subtract(Vector3Scale(v,co),Vector3Scale(u,si));
}
static void m_rx(float a){rotate_pair(&joint.y,&joint.z,a);}
static void m_ry(float a){rotate_pair(&joint.z,&joint.x,a);}
static void m_rz(float a){rotate_pair(&joint.x,&joint.y,a);}
static void m_scale(float x,float y,float z){
    joint.x=Vector3Scale(joint.x,x);joint.y=Vector3Scale(joint.y,y);joint.z=Vector3Scale(joint.z,z);
}
static inline Vector3 unit3(Vector3 p){
    return Vector3Scale(p,1.f/sqrtf(fmaxf(1e-24f,Vector3LengthSqr(p))));
}
static inline void point3(Vector3 p,Vector3 n,unsigned rgb){
    Vector3 world=Vector3Add(joint.o,transform3(p));
    Vector3 normal=unit3(transform3(V(n.x/Vector3LengthSqr(joint.x),n.y/Vector3LengthSqr(joint.y),n.z/Vector3LengthSqr(joint.z))));
    // Garment coordinates stay attached to the part through bone transforms.
    Vector2 uv=fabsf(n.x)>fabsf(n.z)?(Vector2){p.z,p.y}:(Vector2){p.x,p.y};
    if(joint.material==THROAT)uv=(Vector2){p.x,p.y};
    if(joint.material==FACE){
        uv=(Vector2){p.x,p.y};
        unsigned side=(unsigned)(Clamp((n.z-.04f)*3.f,0,1)*255.f);
        rgb=(rgb&0xffff00u)|side;
    }
    buffer3[points3++]=(MeshPoint){world,normal,{(unsigned char)(rgb>>16),(unsigned char)(rgb>>8),(unsigned char)rgb,(unsigned char)joint.material},uv};
}
static void smooth3(Vector3 a,Vector3 b,Vector3 c,Vector3 na,Vector3 nb,Vector3 nc,unsigned rgb){
    if(failed3)return;
    if(points3+3>reserved3){
        int size=reserved3?reserved3*2:98304;
        MeshPoint *next=realloc(buffer3,sizeof(MeshPoint)*size);
        if(!next){failed3=1;return;}
        buffer3=next;reserved3=size;
    }
    point3(a,na,rgb);point3(b,nb,rgb);point3(c,nc,rgb);
}
static void tri(Vector3 a,Vector3 b,Vector3 c,unsigned rgb){
    Vector3 n=Vector3CrossProduct(Vector3Subtract(b,a),Vector3Subtract(c,a));
    smooth3(a,b,c,n,n,n,rgb);
}
static void quad3(Vector3 a,Vector3 b,Vector3 c,Vector3 d,unsigned rgb){
    tri(a,b,c,rgb);tri(c,d,a,rgb);
}
static void box(Vector3 center,Vector3 size,unsigned rgb){
    Vector3 d=Vector3Scale(size,.5f),p[8];
    for(int i=0;i<8;i++)p[i]=Vector3Add(center,V(i&1?d.x:-d.x,i&2?d.y:-d.y,i&4?d.z:-d.z));
    static const int sides[][4]={{0,2,3,1},{4,5,7,6},{0,4,6,2},{1,3,7,5},{2,6,7,3},{0,1,5,4}};
    for(int i=0;i<6;i++){const int *f=sides[i];quad3(p[f[0]],p[f[1]],p[f[2]],p[f[3]],rgb);}
}
static void ball(Vector3 center,Vector3 radii,int slices,int stacks,unsigned rgb){
    m_push();m_move(center.x,center.y,center.z);m_scale(radii.x,radii.y,radii.z);
    for(int j=0;j<stacks;j++){
        float u=PI*((float)j/stacks-.5f),v=u+PI/stacks;
        float cu=cosf(u),su=sinf(u),cv=cosf(v),sv=sinf(v);
        Vector3 a=V(0,su,cu),b=V(0,sv,cv);
        for(int i=1;i<=slices;i++){
            float theta=2*PI*i/slices,si=sinf(theta),co=cosf(theta);
            Vector3 c=V(si*cu,su,co*cu),d=V(si*cv,sv,co*cv);
            if(j)smooth3(a,c,d,a,c,d,rgb);
            if(j+1<stacks)smooth3(a,d,b,a,d,b,rgb);
            a=c;b=d;
        }
    }
    m_pop();
}
static void tube(Vector3 a,Vector3 b,float r0,float r1,int sides,unsigned rgb){
    Vector3 axis=Vector3Subtract(b,a);float len=Vector3Length(axis);
    if(len<1e-6f)return;
    Vector3 dir=Vector3Scale(axis,1/len);
    Vector3 u=unit3(Vector3CrossProduct(dir,fabsf(dir.y)>.95f?V(1,0,0):V(0,1,0)));
    Vector3 v=Vector3CrossProduct(dir,u);
    Vector3 slope=Vector3Scale(dir,(r0-r1)/len);
    Vector3 p=Vector3Add(a,Vector3Scale(u,r0)),q=Vector3Add(b,Vector3Scale(u,r1)),n=Vector3Add(u,slope);
    for(int i=1;i<=sides;i++){
        float angle=2*PI*i/sides;
        Vector3 radial=Vector3Add(Vector3Scale(u,cosf(angle)),Vector3Scale(v,sinf(angle)));
        Vector3 s=Vector3Add(a,Vector3Scale(radial,r0)),r=Vector3Add(b,Vector3Scale(radial,r1)),nn=Vector3Add(radial,slope);
        if(r0>0){smooth3(p,s,r,n,nn,nn,rgb);tri(a,s,p,rgb);}
        if(r1>0){smooth3(p,r,q,n,nn,n,rgb);tri(b,q,r,rgb);}
        p=s;q=r;n=nn;
    }
}
static void drop_group(Group3 *group){
    if(group->vao)rlUnloadVertexArray(group->vao);
    if(group->vbo)rlUnloadVertexBuffer(group->vbo);
    *group=(Group3){0};
}
static void upload_group(Group3 *group,int dynamic){
    if(failed3||depth3){group->count=0;return;}
    int bytes=points3*sizeof(MeshPoint);
    if(!bytes){group->count=0;return;}
    if(bytes>group->capacity){
        drop_group(group);
        group->capacity=dynamic?(bytes+262143)/262144*262144:bytes;
        group->vao=rlLoadVertexArray();
        rlEnableVertexArray(group->vao);
        group->vbo=rlLoadVertexBuffer(dynamic?NULL:buffer3,group->capacity,dynamic);
        rlEnableVertexBuffer(group->vbo);
        rlSetVertexAttribute(0,3,RL_FLOAT,false,sizeof(MeshPoint),offsetof(MeshPoint,pos));
        rlSetVertexAttribute(1,2,RL_FLOAT,false,sizeof(MeshPoint),offsetof(MeshPoint,uv));
        rlSetVertexAttribute(2,3,RL_FLOAT,false,sizeof(MeshPoint),offsetof(MeshPoint,n));
        rlSetVertexAttribute(3,4,RL_UNSIGNED_BYTE,true,sizeof(MeshPoint),offsetof(MeshPoint,rgba));
        for(int i=0;i<4;i++)rlEnableVertexAttribute(i);
        rlDisableVertexArray();rlDisableVertexBuffer();
        if(!dynamic){group->count=points3;return;}
    }
    rlUpdateVertexBuffer(group->vbo,buffer3,bytes,0);
    group->count=points3;
}
static void draw_group(Group3 group){
    if(group.count&&rlEnableVertexArray(group.vao)){
        rlDrawVertexArray(0,group.count);
        rlDisableVertexArray();
    }
}
