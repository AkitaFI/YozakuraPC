// A calibrated depth mesh for each vista and separate deformable actor meshes.
// All coordinates, masks and camera limits refer to a 1280 x 720 reference.
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>
#include <string.h>

enum { SUNSET, MOON, BRIDGE, MITSU, TAIYO, LAYERS };
typedef struct { Mesh mesh; Texture2D maps[3]; } Layer;
static Layer layers[LAYERS];
static Material material;
static int ready, firstPerson;
static int uCamera, uLens, uQuality, uLayer, uDetail, uExpression;
static float pose[9];
extern int garden_trace(void);

void patrol_mouse(float *x, float *y) {
    Vector2 d = GetMouseDelta();
    *x = d.x; *y = d.y;
}

void patrol_pose(const float *values) { memcpy(pose,values,sizeof(pose)); }

// The grid uses indexed triangles so distant scenery stays cheap to animate.
// Extra border encloses the full range of look and field of view. Reflect the
// outer texels on the background and extend clothing below the camera edge.
static Mesh unproject(Image map, int index) {
    Mesh mesh = {0};
    int actor = index>=MITSU;
    int nx = actor ? 64 : 256, ny = actor ? 74 : 160;
    mesh.vertexCount = (nx+1)*(ny+1);
    mesh.triangleCount = nx*ny*2;
    mesh.vertices = MemAlloc(mesh.vertexCount*3*sizeof(float));
    mesh.texcoords = MemAlloc(mesh.vertexCount*2*sizeof(float));
    mesh.indices = MemAlloc(mesh.triangleCount*3*sizeof(unsigned short));
    if (!actor) ImageFormat(&map, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
    float *p = mesh.vertices, *tex = mesh.texcoords;
    unsigned short *ix = mesh.indices;
    for (int j=0; j<=ny; j++) for (int i=0; i<=nx; i++) {
        float u = i/(float)nx, v = j/(float)ny;
        float depth;
        if (actor) {
            u = (index==MITSU ? .213f : .443f) + u*.316f;
            v *= 1.48f;
            float side = u - (index==MITSU?.365f:.618f);
            depth = (index==MITSU ? 1.76f : 1.82f) + 3.f*side*side
                    +.065f*cosf(6.28f*(v-.06f));
        } else {
            u = (i-24)/208.f;
            v = (j-16)/128.f;
            if (i==0 || i==nx) u = i==0 ? -2.f : 3.f;
            if (j==0 || j==ny) v = j==0 ? -1.5f : 2.5f;
            int x = (int)Clamp(u*map.width,0,map.width-1.f);
            int y = (int)Clamp(v*map.height,0,map.height-1.f);
            float proximity = ((unsigned char *)map.data)[y*map.width+x]/255.f;
            depth = 1.f/(.035f + proximity*.242f);
        }
        *p++ = (u-.5f)*(32.f/9.f)*depth;
        *p++ = (1.f-2.f*v)*depth;
        *p++ = depth;
        *tex++ = u;
        *tex++ = v;
        if (i<nx && j<ny) {
            int a = j*(nx+1)+i, b = a+nx+1;
            *ix++ = a; *ix++ = b; *ix++ = b+1;
            *ix++ = a; *ix++ = b+1; *ix++ = a+1;
        }
    }
    if (!actor) UnloadImage(map);
    UploadMesh(&mesh,false);
    return mesh;
}

// Asset triples: albedo, surface masks, inverse depth; for actors: face,
// blinking eyelids and mouth. Upload is lazy and happens only during loading.
void patrol_asset(int slot, const unsigned char *data, int len) {
    int index = slot/3, k = slot%3;
    if (slot<0 || index>=LAYERS || layers[index].maps[k].id) return;
    Image im = LoadImageFromMemory(k==0 && index<3 ? ".jpg" : ".png",data,len);
    if (!im.data) return;
    Texture2D map = LoadTextureFromImage(im);
    if (map.id) {
        GenTextureMipmaps(&map);
        SetTextureFilter(map,TEXTURE_FILTER_TRILINEAR);
        SetTextureWrap(map,index>=MITSU ? TEXTURE_WRAP_CLAMP : TEXTURE_WRAP_MIRROR_REPEAT);
        layers[index].maps[k] = map;
        if (k==2) {
            layers[index].mesh = unproject(im,index);
            if (index<MITSU) return;
        }
    }
    UnloadImage(im);
}

int patrol_init(const char *vs, const char *fs, int mode) {
    firstPerson = mode;
    ready = 0;
    if (!material.maps) {
        Shader sh = LoadShaderFromMemory(vs,fs);
        if (!IsShaderValid(sh) || sh.id==rlGetShaderIdDefault()) {
            if (sh.locs && sh.locs!=rlGetShaderLocsDefault()) MemFree(sh.locs);
            return 0;
        }
        material = LoadMaterialDefault();
        material.shader = sh;
        uCamera = GetShaderLocation(sh,"camera");
        uLens = GetShaderLocation(sh,"lens");
        uQuality = GetShaderLocation(sh,"quality");
        uDetail = GetShaderLocation(sh,"detail");
        uExpression = GetShaderLocation(sh,"expression");
        uLayer = GetShaderLocation(sh,"layer");
    }
    for (int i=mode?BRIDGE:SUNSET;i<(mode?LAYERS:BRIDGE);i++) {
        for (int k=0;k<3;k++) if (!layers[i].maps[k].id) return 0;
        if (!layers[i].mesh.vaoId) return 0;
    }
    return ready = 1;
}

static void paint(int layer, float opacity, float blink, float speech, float accent) {
    float expression[] = {opacity,blink,speech,accent};
    SetShaderValue(material.shader,uLayer,&layer,SHADER_UNIFORM_INT);
    SetShaderValue(material.shader,uExpression,expression,SHADER_UNIFORM_VEC4);
    for (int k=0;k<3;k++) material.maps[k].texture = layers[layer].maps[k];
    DrawMesh(layers[layer].mesh,material,MatrixIdentity());
}

static float cycle(float t) { return t-floorf(t); }
static void petals(float t, int count, float width, float height) {
    // Project a volume of drifting petals into the live view. Silhouettes
    // rotate edge-on, with nearer petals crossing the frame more quickly.
    for (int i=0;i<count;i++) {
        float d = cycle(i*.372582f);
        float a = i*2.43f+t*(.61f+d);
        float x = cycle(i*.618034f + t*(.006f+d*.022f) + .024f*sinf(a)
                        -pose[0]*.13f*d-pose[2]*.34f);
        float y = cycle(i*.54297f+t*(.027f+d*.077f)+.015f*cosf(a)+pose[3]*.55f);
        float r = height*(.00085f+.0042f*d*d);
        Color col = {255,(unsigned char)(175+44*d),219,(unsigned char)(58+112*d)};
        DrawRectanglePro((Rectangle){x*width,y*height,r*1.75f,r*(.26f+.67f*fabsf(sinf(a*2)))},
                         (Vector2){r,r*.4f}, 37.f+52.f*sinf(a),col);
    }
}

int patrol_draw(float time, float aspect, const int *p) {
    if (!ready) return 0;
    float t = p[8] ? time : 0;
    float fov = tanf(p[0]*DEG2RAD*.5f)/tanf(55.f*DEG2RAD*.5f);
    float aspectScale = 1.777778f/aspect;
    float zoom = fmaxf(1.f,1.f/aspectScale);
    // Keep wide-FOV margins small enough to stay inside the painted frustum.
    float lens[] = {zoom*pose[4]/(1.f+(fov-1.f)*.19f),1.f/aspect,pose[5],t};
    float quality[] = {(float)p[1], (float)p[2], (float)p[3], (float)p[4]};
    float detail[] = {(float)p[5], (float)p[6], (float)p[7], (float)garden_trace()};
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    SetShaderValue(material.shader,uCamera,pose,SHADER_UNIFORM_VEC4);
    SetShaderValue(material.shader,uLens,lens,SHADER_UNIFORM_VEC4);
    SetShaderValue(material.shader,uQuality,quality,SHADER_UNIFORM_VEC4);
    SetShaderValue(material.shader,uDetail,detail,SHADER_UNIFORM_VEC4);
    if (firstPerson) {
        paint(BRIDGE,1,0,0,0);
        for (int i=0;i<2;i++) {
            float blinkTime = fmodf(t+(i?.81f:2.23f),i?4.17f:3.51f);
            float blink = p[8] ? Clamp((.083f-fabsf(blinkTime-.083f))/.043f,0,1) : 0;
            float speaking = pose[7+i];
            paint(MITSU+i,1,blink,speaking*(.59f+.40f*sinf(t*27.2f)),speaking);
        }
    } else {
        if (pose[6]<1.f) paint(SUNSET,1,0,0,0);
        if (pose[6]>0.f) paint(MOON,pose[6],0,0,0);
    }
    rlEnableBackfaceCulling();
    if (p[7]>0 || p[6]>0) {
        int offscreen = rlGetActiveFramebuffer()!=0;
        petals(t,18*p[7]+16*p[6],
               (float)(offscreen ? rlGetFramebufferWidth() : GetScreenWidth()),
               (float)(offscreen ? rlGetFramebufferHeight() : GetScreenHeight()));
    }
    return 1;
}

void patrol_free(void) {
    for (int i=0;i<LAYERS;i++) {
        if (layers[i].mesh.vertices) UnloadMesh(layers[i].mesh);
        for (int k=0;k<3;k++) if (layers[i].maps[k].id) UnloadTexture(layers[i].maps[k]);
    }
    if (material.maps) {
        // Maps are borrowed from layers and have already been released.
        for (int k=0;k<3;k++) material.maps[k].texture = (Texture2D){0};
        UnloadMaterial(material);
    }
    memset(layers,0,sizeof layers);
    material = (Material){0};
    ready = 0;
}
