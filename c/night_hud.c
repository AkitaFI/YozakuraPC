/* Overlay for the third-person night patrol. All atlas cells are masked
 * artwork from the supplied mockups; labels, instruments, markers and
 * key states are rendered independently at the display's native resolution. */
#include "raylib.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>

extern void label(const char *s, float x, float y, float size, float maxw,
                  uint32_t c, int flags, float spacing);

static Texture2D atlas;
enum { HUD_KEYS = 12 };
static char key_names[HUD_KEYS][48];
static int key_codes[HUD_KEYS], using_pad;

void night_hud_bind(int slot, const char *name, int code, int pad) {
    if (slot<0 || slot>=HUD_KEYS) return;
    snprintf(key_names[slot],sizeof key_names[slot],"%s",name);
    key_codes[slot] = code;
    using_pad = pad;
}
static int held(int slot) {
    int k = key_codes[slot];
    if (!k) return 0;
    if (using_pad) return IsGamepadButtonDown(0,k);
    return k>=500 ? IsMouseButtonDown(k-500) : IsKeyDown(k);
}
static float player_x, player_z, heading, objective_x, objective_z;
static int leader;
static float health[2], capacity[2], stamina[2], cooldown;
static char skill[80];
void night_hud_status(int active, float hp, float max_hp, float energy,
                      float other_hp, float other_max, float other_energy,
                      float cooldown_seconds, const char *ability,
                      float goal_x, float goal_z) {
    leader = active == 1;
    health[0] = hp; capacity[0] = max_hp; stamina[0] = energy;
    health[1] = other_hp; capacity[1] = other_max; stamina[1] = other_energy;
    cooldown = cooldown_seconds;
    objective_x = goal_x; objective_z = goal_z;
    snprintf(skill, sizeof skill, "%s", ability);
}
static float w, h, scale, ui_scale;

static float clamp(float v, float a, float b) {
    return fminf(b, fmaxf(a, v));
}

void night_hud_pose(float x, float z, float yaw) {
    player_x = clamp(x, -1.f, 1.f);
    player_z = clamp(z, -1.f, 1.f);
    heading = yaw;
}

void night_hud_free(void) {
    if (atlas.id) UnloadTexture(atlas);
    atlas = (Texture2D){0};
    night_hud_pose(0, 0, 0);
}

void night_hud_load(int slot, const unsigned char *bytes, int len) {
    if (atlas.id || slot != 0 || !bytes || len <= 0) return;
    Image image = LoadImageFromMemory(".png", bytes, len);
    if (!image.data) return;
    if (image.width == 512 && image.height == 512) {
        night_hud_free();
        atlas = LoadTextureFromImage(image);
        if (atlas.id) {
            GenTextureMipmaps(&atlas);
            SetTextureFilter(atlas, TEXTURE_FILTER_TRILINEAR);
        }
    }
    UnloadImage(image);
}

static Color rgba(uint32_t v) {
    return (Color){(unsigned char)(v >> 24), (unsigned char)(v >> 16),
                   (unsigned char)(v >> 8), (unsigned char)v};
}

static Vector2 point(float x, float y) {
    return (Vector2){x * scale, y * scale};
}

static void tile(int u, int v, int size, float x, float y, float diameter) {
    if (!atlas.id) return;
    float width = diameter*scale;
    DrawTexturePro(atlas, (Rectangle){(float)u, (float)v, (float)size, (float)size},
                   (Rectangle){x*scale, y*scale, width, width},
                   (Vector2){width*.5f, width*.5f}, 0.f, WHITE);
}

/* The exploration overlay shares the menu's centred 1440 x 810 canvas. */
void roam_portrait(int index, float x, float y, float size) {
    if (!atlas.id || index < 0 || index > 1) return;
    float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
    float k = fminf(sw/1440.f, sh/810.f);
    float d = size*k;
    DrawTexturePro(atlas, (Rectangle){256, (float)(index*192), 192, 192},
                   (Rectangle){sw*.5f + (x-720)*k, sh*.5f + (y-405)*k, d, d},
                   (Vector2){d*.5f, d*.5f}, 0.f, WHITE);
}

static void box(float x, float y, float width, float height, float r, uint32_t color) {
    Rectangle rect = {x*scale, y*scale, width*scale, height*scale};
    if (r > 0) DrawRectangleRounded(rect, fminf(1, 2*r/height), 8, rgba(color));
    else DrawRectangleRec(rect, rgba(color));
}

static void line(float x, float y, float x1, float y1, float width, uint32_t color) {
    DrawLineEx(point(x, y), point(x1, y1), fmaxf(1, width*scale), rgba(color));
}

static void disc(float x, float y, float r, uint32_t color) {
    DrawCircleV(point(x, y), r*scale, rgba(color));
}

static void ring(float x, float y, float r, float stroke, uint32_t color) {
    float outside = r*scale;
    DrawRing(point(x, y), fmaxf(0, outside - fmaxf(1, stroke*scale)), outside,
             0, 360, (int)clamp(3.f*r, 20, 120), rgba(color));
}

static void diamond(float x, float y, float r, uint32_t color) {
    float a = r*scale*1.41421356f;
    DrawRectanglePro((Rectangle){x*scale, y*scale, a, a},
                     (Vector2){a*.5f, a*.5f}, 45, rgba(color));
}

/* Reuse the menu's Cyrillic fonts. Its 1440x810 canvas is centred, whereas
 * the HUD is anchored to all four edges, including on 4:3 and ultrawide. */
static void text(const char *s, float x, float y, float size, float maxw,
                 uint32_t color, int align) {
    label(s, 720 + (x - w*.5f)*ui_scale, 405 + (y - h*.5f)*ui_scale,
          size*ui_scale, maxw*ui_scale, color, align, 0);
}

static void feather(float x, float y, float width, float height, uint32_t from, uint32_t to) {
    DrawRectangleGradientEx((Rectangle){x*scale, y*scale, width*scale, height*scale},
                            rgba(from), rgba(from), rgba(to), rgba(to));
}

static void key(float x, float y, float width, const char *name, int active);
static void party(const char *objective) {
    const char *names[] = {"Тайё Асано", "Муцуми Ёдзакура"};
    for (int i = 0; i < 2; ++i) {
        int actor = leader ^ i;
        float cy = 63 + i*91.f, radius = i ? 34.f : 41.f;
        char numbers[40];
        snprintf(numbers, sizeof numbers, "%.0f / %.0f", health[i], capacity[i]);
        box(70, cy - 30, 213, 63, 8, i ? 0x1810329e : 0x181032cd);
        box(125, cy + 10, 142, 7, 2, 0x170f2def);
        box(125, cy + 21, 142, 4, 2, 0x170f2def);
        feather(125, cy + 10, 142*clamp(health[i]/capacity[i], 0, 1), 7, 0x8339baff, 0xe580f8ff);
        feather(125, cy + 21, 142*clamp(stamina[i], 0, 1), 4, 0x4377c5ff, 0x71d8ffff);
        disc(73, cy, radius + 2, 0x120d25eb);
        tile(256, actor*192, 192, 73, cy, radius*2);
        ring(73, cy, radius, i ? 1.3f : 2.f, i ? 0xaf86e3ec : 0xffd68eff);
        text(names[actor], 124, cy - 17, 15.2f, 150, 0xfffcffff, 9);
        text(numbers, 125, cy, 12.6f, 105, 0xfffbffff, 9);
        if (objective) {
            int slot = i ? 8 : 9;
            key(75, cy + radius - 2, using_pad?56:39, key_names[slot], held(slot));
            text(i ? "Смена" : "Осмотр", 267, cy, 11.8f, 61, 0xe1d4f8ff, 5);
        }
    }
    feather(0, 213, 302, 65, 0x100b28ca, 0x100b2800);
    tile(0, 288, 96, 30, 234, 35);
    text("Основная миссия", 60, 234, 15, 188, 0xfffafcff, 9);
    text(objective ? objective : "Исследуйте территорию особняка", 60, 259, 13, 247, 0xfbf5ffff, 8);
}
static void minimap(void) {
    float x = w - 98, y = 115;
    disc(x, y, 83, 0x0c091cce);
    tile(0, 0, 256, x, y, 166);
    ring(x, y, 83.2f, 1.8f, 0xb698d7ed);
    text("N", x, y - 79, 16, 16, 0xffffffff, 11);
    float px = x + 43*player_x, py = y + 43*player_z;
    if (isfinite(objective_x) && isfinite(objective_z)) {
        float ox = x + 43*objective_x, oy = y + 43*objective_z;
        diamond(ox, oy, 8, 0x170f2dff);
        diamond(ox, oy, 6.5f, 0xffd68eff);
        diamond(ox, oy, 3, 0x6d4350ff);
    }
    float dx = sinf(heading), dz = -cosf(heading);
    Vector2 tip = point(px + dx*11, py + dz*11);
    Vector2 left = point(px - dx*8 + dz*8, py - dz*8 - dx*8);
    Vector2 right = point(px - dx*8 - dz*8, py - dz*8 + dx*8);
    Vector2 tail = point(px - dx*4, py - dz*4);
    disc(px, py, 12, 0x8b49dc43);
    DrawTriangle(tip, left, tail, rgba(0xf7d5ffff));
    DrawTriangle(tip, tail, right, rgba(0xd49affff));
    DrawLineEx(tip, left, scale, WHITE);
    DrawLineEx(tip, right, scale, WHITE);
}

static void key(float x, float y, float width, const char *name, int active) {
    box(x - width*.5f, y - 10, width, 20, 3, active ? 0xfcd0ffff : 0xbda8d7cb);
    box(x - width*.5f + 1, y - 9, width - 2, 18, 2.4f, active ? 0x7b3ca6ff : 0x221b35eb);
    text(name, x, y, 12.7f, width - 4, 0xfffbffff, 3);
}

static void controls(float time, int focus) {
    char ready[32];
    snprintf(ready,sizeof ready,"%.1f с",cooldown);
    const char *actions[] = {"Атака", "Уклонение", skill, "Действие", "Блок", "Захват цели"};
    const int slots[] = {0, 1, 2, 3, 10, 11};
    float y=h-72;
    for(int i=0;i<3;++i){
        float x=w-207+i*76.f;
        int on=held(i)||focus==i+1;
        if(on)diamond(x,y,39+1.4f*sinf(6*time),0xd478fb93);
        diamond(x,y,35,on?0xffd8ffff:0xbe94eaed);
        diamond(x,y,33.6f,0x241c3cda);
        if(i==2 && cooldown>0) text(ready,x,y,14,51,0xffd68eff,3);
        else tile(i*128,384,128,x,y,51);
        key(x,y+35,39.f,key_names[i],on);
    }
    // Bindings remain live when keyboard or controller mappings change.
    for(int i=0;i<6;++i){
        int slot=slots[i];
        if(!key_codes[slot]) continue;
        float row=h-325+i*29.f;
        feather(w-230,row-12,230,24,0x100d2400,0x100b22bc);
        key(w-193,row,using_pad?56:45,key_names[slot],held(slot));
        text(actions[i],w-154,row,15.1f,147,0xfffbffff,9);
    }
    if(using_pad)key(73,h-72,82,"Лев. стик",0);
    else{
        for(int i=0;i<4;++i){
            float x=62+(i==2?-28:i==3?28:0);
            key(x,h-(i==0?83:59),24,key_names[i+4],held(i+4));
        }
    }
    ring(123,h-72,22,1.2f,0xdab5eacf);
    tile(128,384,128,123,h-72,37);

}

static void instruments(float progress, int fps, float ms, int talk) {
    char metrics[56];
    float x = w*.5f;
    if (fps >= 0) {
        box(w - 186, 14, 169, 28, 6, 0x110c23c3);
        if (fps > 0 && ms > 0)
            snprintf(metrics, sizeof(metrics), "%d FPS   %.1f мс", fps, ms);
        else
            snprintf(metrics, sizeof(metrics), "— FPS   — мс");
        text(metrics, w - 101, 28, 14.2f, 153, 0xfff9ffff, 3);
    }
    if (progress >= 0) {
        char timer[32];
        float part = clamp(progress, 0, 1);
        snprintf(timer, sizeof(timer), "%.1f / 12 с", 12*part);
        box(x - 134, 16, 268, 28, 6, 0x100d21b8);
        text("Третье лицо", x - 121, 30, 14, 148, 0xfff6ffff, 1);
        text(timer, x + 120, 30, 13, 86, 0xfffbf5ff, 5);
        line(x - 129, 44, x + 129, 44, 2, 0x38283fc0);
        if (part > 0) line(x - 129, 44, x - 129 + 258*part, 44, 2, 0xd78effff);
    }
    if (talk == 1) {
        float cy = h*.62f;
        box(x - 79, cy - 20, 158, 40, 6, 0xc7a1e3b8);
        box(x - 78, cy - 19, 156, 38, 5, 0x1a112bf2);
        key(x - 57, cy, 32, key_names[3], held(3));
        text("Поговорить", x - 37, cy, 15, 105, 0xfffcf7ff, 1);
    }
    if (talk != 2 && progress>=0) {
        box(x - 51, h - 42, 102, 29, 5, 0x100d20b5);
        key(x - 28, h - 28, 33, using_pad ? "B" : "Esc", 0);
        text("Выход", x - 3, h - 28, 13, 51, 0xfffaffff, 8);
    }
}

void night_hud_draw(float time, float progress, int fps, float ms, int talk, int focus, const char *objective) {
    float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
    if (sw < 1 || sh < 1) return;
    scale = fminf(sw/1080.f, sh/720.f);
    ui_scale = scale/fmaxf(.05f, fminf(sw/1440.f, sh/810.f));
    w = sw/scale;
    h = sh/scale;
    if(!objective)night_hud_status(0,100,100,1,90,90,1,0,"Вспышка сакуры",NAN,NAN);
    party(objective);
    minimap();
    controls(time, focus);
    if (objective) {
        key(w-132,217,using_pad?52:31,using_pad?"Back":"M",0);
        text("Карта",w-99,217,13,80,0xfffcf7ff,1);
    }
    instruments(progress, fps, ms, talk);
}
