/* Post-processing for the live menu scene. HUD and text are drawn afterwards
   by the caller, at the native screen resolution. */
#include "raylib.h"
#include "rlgl.h"
#include <math.h>
#include <string.h>

extern void garden_draw(float time, float aspect, float fov, int textures, int shadows,
                        int reflections, int shaders, int distance, int foliage,
                        int effects, int motion);
__declspec(dllimport) void __stdcall glGetIntegerv(unsigned int name, int *value);

/* Bright pass and a separable nine-tap Gaussian, at one quarter resolution.
   The paired taps use bilinear filtering; no read/write feedback on the FBO. */
static const char bloom_fs[] =
"#version 330\n"
"in vec2 fragTexCoord; out vec4 finalColor;\n"
"uniform sampler2D texture0; uniform vec2 axis;\n"
"vec3 tap(vec2 uv) { return textureLod(texture0,uv,0.).rgb; }\n"
"vec3 highlights(vec2 uv) {\n"
"    vec3 c = tap(uv);\n"
"    float y = dot(c,vec3(.2126,.7152,.0722));\n"
"    return c * smoothstep(.52,.87,y);\n"
"}\n"
"void main() {\n"
"    vec2 p = fragTexCoord; vec3 c;\n"
"    vec2 px = 1./vec2(textureSize(texture0,0));\n"
"    if (axis == vec2(0.)) {\n"
"        vec2 d = px * vec2(1.,-1.);\n"
"        c = .25*(highlights(p+px)+highlights(p-px)+highlights(p+d)+highlights(p-d));\n"
"    } else {\n"
"        vec2 d = px*axis;\n"
"        c = tap(p)*.227027;\n"
"        c += (tap(p+1.384615*d)+tap(p-1.384615*d))*.316216;\n"
"        c += (tap(p+3.230769*d)+tap(p-3.230769*d))*.070270;\n"
"    }\n"
"    finalColor = vec4(c,1.);\n"
"}\n";

/* The source is always linearly sampled in hardware. Point sampling snaps
   the UV to a texel center, and Catmull-Rom combines the inner two weights
   into one bilinear sample per axis (nine reads instead of sixteen). */
static const char finish_fs[] =
"#version 330\n"
"in vec2 fragTexCoord; out vec4 finalColor;\n"
"uniform sampler2D texture0, glow;\n"
"uniform vec4 tone;   // sharpness, brightness, saturation, vignette\n"
"uniform vec4 fx;     // anti-aliasing, bloom, grain, film frame\n"
"uniform ivec2 options; // color assistance, resampling filter\n"
"const vec3 weights = vec3(.2126,.7152,.0722);\n"
"float luma(vec3 c) { return dot(c,weights); }\n"
"vec3 tap(vec2 p) { return textureLod(texture0,p,0.).rgb; }\n"
"vec3 cubic(vec2 p,vec2 size) {\n"
"    vec2 q = p*size-.5, f = fract(q), center = floor(q)+.5;\n"
"    vec2 a = f*(-.5+f*(1.-.5*f));\n"
"    vec2 b = 1.+f*f*(-2.5+1.5*f);\n"
"    vec2 c = f*(.5+f*(2.-1.5*f));\n"
"    vec2 d = f*f*(-.5+.5*f), m = b+c;\n"
"    vec2 lo = (center-1.)/size, mid = (center+c/m)/size, hi = (center+2.)/size;\n"
"    vec3 col = a.y*(a.x*tap(lo)+m.x*tap(vec2(mid.x,lo.y))+d.x*tap(vec2(hi.x,lo.y)));\n"
"    col += m.y*(a.x*tap(vec2(lo.x,mid.y))+m.x*tap(mid)+d.x*tap(vec2(hi.x,mid.y)));\n"
"    col += d.y*(a.x*tap(vec2(lo.x,hi.y))+m.x*tap(vec2(mid.x,hi.y))+d.x*tap(hi));\n"
"    return clamp(col,0.,1.);\n"
"}\n"
"vec3 fxaa(vec2 p,vec2 px,vec3 center,bool enhanced) {\n"
"    vec2 crossStep = px*vec2(1.,-1.);\n"
"    float nw = luma(tap(p-px)), ne = luma(tap(p+crossStep));\n"
"    float sw = luma(tap(p-crossStep)), se = luma(tap(p+px));\n"
"    float y = luma(center);\n"
"    float lo = min(y,min(min(nw,ne),min(sw,se)));\n"
"    float hi = max(y,max(max(nw,ne),max(sw,se)));\n"
"    float contrast = hi-lo;\n"
"    if (contrast < max(.024,hi*(enhanced?.065:.125))) return center;\n"
"    vec2 dir = vec2((sw+se)-(nw+ne),(nw+sw)-(ne+se));\n"
"    float reduce = max((nw+ne+sw+se)*.03125,.0078125);\n"
"    float span = enhanced?8.:4.;\n"
"    dir = px*clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),-span,span);\n"
"    vec3 a = .5*(tap(p-dir/6.)+tap(p+dir/6.));\n"
"    vec3 b = .5*a+.25*(tap(p-dir*.5)+tap(p+dir*.5));\n"
"    float yb = luma(b);\n"
"    vec3 aa = (yb<lo || yb>hi)?a:b;\n"
"    if (enhanced) {\n"
"        vec2 x = vec2(px.x,0.), v = vec2(0.,px.y);\n"
"        vec3 neighbors = .25*(tap(p+x)+tap(p-x)+tap(p+v)+tap(p-v));\n"
"        float fine = smoothstep(.12,.85,abs(luma(neighbors)-y)/contrast);\n"
"        aa = mix(aa,neighbors,.33*fine);\n"
"    }\n"
"    return aa;\n"
"}\n"
/* Estimate the signal a dichromat loses and distribute it to other channels.
   A pure simulation matrix would make the missing contrasts less legible. */
"vec3 assist(vec3 c,int mode) {\n"
"    if (mode==0) return c;\n"
"    if (mode==4) return vec3(luma(c));\n"
"    vec3 src = pow(max(c,vec3(0.)),vec3(2.2));\n"
"    vec3 sim;\n"
"    if (mode==1) sim = vec3(dot(src,vec3(.152286,1.052583,-.204868)),\n"
"        dot(src,vec3(.114503,.786281,.099216)),dot(src,vec3(-.003882,-.048116,1.051998)));\n"
"    else if (mode==2) sim = vec3(dot(src,vec3(.367322,.860646,-.227968)),\n"
"        dot(src,vec3(.280085,.672501,.047413)),dot(src,vec3(-.011820,.042940,.968881)));\n"
"    else sim = vec3(dot(src,vec3(1.255528,-.076749,-.178779)),\n"
"        dot(src,vec3(-.078411,.930809,.147602)),dot(src,vec3(.004733,.691367,.303900)));\n"
"    vec3 loss = src-sim;\n"
"    vec3 adjust = mode==1?vec3(0.,loss.g+.65*loss.r,loss.b+.76*loss.r):\n"
"        (mode==2?vec3(loss.r+.56*loss.g,0.,loss.b+.86*loss.g):\n"
"                 vec3(loss.r+.72*loss.b,loss.g+.56*loss.b,0.));\n"
"    return pow(clamp(src+.68*adjust,0.,1.),vec3(1./2.2));\n"
"}\n"
"float noise(vec2 p) {\n"
"    vec3 q = fract(vec3(p,mod(fx.w,4096.))*vec3(.1031,.1030,.0973));\n"
"    q += dot(q,q.yzx+33.33);\n"
"    return fract((q.x+q.y)*q.z)-.5;\n"
"}\n"
"void main() {\n"
"    vec2 size = vec2(textureSize(texture0,0));\n"
"    vec2 p = fragTexCoord, px = 1./size;\n"
"    if (options.y==0) p = (floor(p*size)+.5)*px;\n"
"    vec3 c = options.y==2?cubic(p,size):tap(p);\n"
"    if (fx.x>.5) c = fxaa(p,px,c,fx.x>1.5);\n"
"    if (tone.x>0.) {\n"
"        vec2 x = vec2(px.x,0.), y = vec2(0.,px.y);\n"
"        vec3 low = .25*(tap(p+x)+tap(p-x)+tap(p+y)+tap(p-y));\n"
"        c += tone.x*clamp((c-low)*.94,-.095,.095);\n"
"    }\n"
"    if (fx.y>0.) c += (1.-c)*texture(glow,fragTexCoord).rgb*fx.y;\n"
"    c = mix(vec3(luma(c)),c,tone.z);\n"
"    c = assist(c,options.x)*tone.y;\n"
"    vec2 radial = fragTexCoord*2.-1.;\n"
"    c *= 1.-tone.w*smoothstep(.12,1.8,dot(radial,radial));\n"
"    if (fx.z>0.) c += fx.z*noise(floor(gl_FragCoord.xy));\n"
"    finalColor = vec4(clamp(c,0.,1.),1.);\n"
"}\n";

static struct {
    RenderTexture2D scene, bright, scratch;
    Shader finish, blur;
    int tone_loc, fx_loc, options_loc, glow_loc, axis_loc;
    int max_size, ready;
    float tone[4], fx[4];
    int options[2];
} post;

static void release_target(RenderTexture2D *target) {
    if (target->id) UnloadRenderTexture(*target);
    memset(target, 0, sizeof(*target));
}

static void release_shader(Shader shader) {
    if (shader.id && shader.id != rlGetShaderIdDefault()) UnloadShader(shader);
    else if (shader.locs && shader.locs != rlGetShaderLocsDefault()) MemFree(shader.locs);
}

void world_free(void) {
    release_target(&post.scene);
    release_target(&post.bright);
    release_target(&post.scratch);
    release_shader(post.finish);
    release_shader(post.blur);
    memset(&post, 0, sizeof(post));
}

static int prepare(void) {
    if (post.finish.id) return 1;
    glGetIntegerv(0x0D33 /* GL_MAX_TEXTURE_SIZE */, &post.max_size);
    post.finish = LoadShaderFromMemory(NULL, finish_fs);
    post.blur = LoadShaderFromMemory(NULL, bloom_fs);
    if (IsShaderValid(post.finish) && IsShaderValid(post.blur) &&
        post.finish.id != rlGetShaderIdDefault() && post.blur.id != rlGetShaderIdDefault()) {
        post.tone_loc = GetShaderLocation(post.finish, "tone");
        post.fx_loc = GetShaderLocation(post.finish, "fx");
        post.options_loc = GetShaderLocation(post.finish, "options");
        post.glow_loc = GetShaderLocation(post.finish, "glow");
        post.axis_loc = GetShaderLocation(post.blur, "axis");
        if (post.tone_loc >= 0 && post.fx_loc >= 0 && post.options_loc >= 0 &&
            post.glow_loc >= 0 && post.axis_loc >= 0) return 1;
    }
    world_free();
    return 0;
}

static int ensure_target(RenderTexture2D *target, int width, int height) {
    if (target->id && target->texture.width == width && target->texture.height == height)
        return 1;
    release_target(target);
    *target = LoadRenderTexture(width, height);
    if (!IsRenderTextureValid(*target) || !rlFramebufferComplete(target->id)) {
        release_target(target);
        return 0;
    }
    SetTextureFilter(target->texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(target->texture, TEXTURE_WRAP_CLAMP);
    return 1;
}

static void cover(Texture2D texture, int width, int height) {
    Rectangle src = {0, 0, (float)texture.width, -(float)texture.height};
    Rectangle dst = {0, 0, (float)width, (float)height};
    DrawTexturePro(texture, src, dst, (Vector2){0, 0}, 0, WHITE);
}

static void bloom_pass(Texture2D source, RenderTexture2D dest, float dx, float dy) {
    float axis[2] = {dx, dy};
    BeginTextureMode(dest);
    BeginShaderMode(post.blur);
    SetShaderValue(post.blur, post.axis_loc, axis, SHADER_UNIFORM_VEC2);
    cover(source, dest.texture.width, dest.texture.height);
    EndShaderMode();
    EndTextureMode();
}

static int bounded(int n, int lo, int hi) {
    return n < lo ? lo : (n > hi ? hi : n);
}

int world_render(float time, int width, int height, const int *p) {
    post.ready = 0;
    if (!p || width <= 0 || height <= 0 || !IsWindowReady() || !prepare()) return 0;
    if (width > post.max_size || height > post.max_size) return 0;
    if (!ensure_target(&post.scene, width, height)) return 0;
    int bloom = bounded(p[10], 0, 3);
    if (bloom) {
        int w = (width + 3)/4, h = (height + 3)/4;
        if (!ensure_target(&post.bright, w, h) || !ensure_target(&post.scratch, w, h)) return 0;
    } else if (post.bright.id || post.scratch.id) {
        release_target(&post.bright);
        release_target(&post.scratch);
    }
    post.tone[0] = (float)bounded(p[12], 0, 100)*.01f;
    post.tone[1] = (float)bounded(p[13], 50, 150)*.01f;
    post.tone[2] = (float)bounded(p[14], 0, 150)*.01f;
    post.tone[3] = (float)bounded(p[11], 0, 3)*.145f;
    post.fx[0] = (float)bounded(p[9], 0, 2);
    post.fx[1] = (float)bloom*.185f;
    post.fx[2] = (float)bounded(p[16], 0, 3)*.022f;
    post.fx[3] = p[8] ? floorf(time*24.0f) : 0.0f;
    post.options[0] = bounded(p[15], 0, 4);
    post.options[1] = bounded(p[17], 0, 2);

    BeginTextureMode(post.scene);
    ClearBackground(BLACK);
    garden_draw(time, (float)width/(float)height, (float)p[0], p[1], p[2], p[3],
                p[4], bounded(p[5], 0, 3), bounded(p[6], 0, 3), bounded(p[7], -1, 3), p[8]);
    EndTextureMode();

    if (bloom) {
        float radius = fmaxf(.8f, (float)height/1080.0f)*(.7f + .3f*(float)bloom);
        bloom_pass(post.scene.texture, post.bright, 0, 0);
        bloom_pass(post.bright.texture, post.scratch, radius, 0);
        bloom_pass(post.scratch.texture, post.bright, 0, radius);
    }
    post.ready = 1;
    return 1;
}

void world_present(void) {
    if (!post.ready) return;
    BeginShaderMode(post.finish);
    SetShaderValue(post.finish, post.tone_loc, post.tone, SHADER_UNIFORM_VEC4);
    SetShaderValue(post.finish, post.fx_loc, post.fx, SHADER_UNIFORM_VEC4);
    SetShaderValue(post.finish, post.options_loc, post.options, SHADER_UNIFORM_IVEC2);
    if (post.fx[1] > 0.0f) SetShaderValueTexture(post.finish, post.glow_loc, post.bright.texture);
    // Keep the camera projection intact if the selected canvas and screen differ.
    float w = (float)GetScreenWidth(), h = (float)GetScreenHeight();
    float tw = (float)post.scene.texture.width, th = (float)post.scene.texture.height;
    float fit = fminf(w/tw, h/th);
    Rectangle src = {0, 0, tw, -th};
    Rectangle dst = {(w - tw*fit)*.5f, (h - th*fit)*.5f, tw*fit, th*fit};
    DrawTexturePro(post.scene.texture, src, dst, (Vector2){0,0}, 0, WHITE);
    EndShaderMode();
}
