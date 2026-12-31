#include "raylib.h"
#include "rlgl.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static const unsigned char *bytes[16];
static int lengths[16];
static Font fonts[2];
static Texture2D tex[16];
static float scale,ox,oy,shift;
static Color col(uint32_t v) {return (Color){v>>24,(v>>16)&255,(v>>8)&255,v&255};}
static float sx(float x){return ox+(x+shift)*scale;}
static float sy(float y){return oy+y*scale;}
static Rectangle rc(float x,float y,float w,float h){return (Rectangle){sx(x),sy(y),w*scale,h*scale};}
void asset(int i,const unsigned char *data,int len){bytes[i]=data;lengths[i]=len;}
static void texture(int i) {
 if(tex[i].id)return;
 Image img=LoadImageFromMemory(i<6?".png":".jpg",bytes[i],lengths[i]);
 if(!img.data)return;
#ifndef __APPLE__
 if(i==2)SetWindowIcon(img);
#endif
 tex[i]=LoadTextureFromImage(img);UnloadImage(img);
 GenTextureMipmaps(&tex[i]);SetTextureFilter(tex[i],TEXTURE_FILTER_TRILINEAR);
}
void ui_init(void){
 int chars[350],n=0;
 for(int i=32;i<=126;i++)chars[n++]=i;
 for(int i=0x400;i<=0x45f;i++)chars[n++]=i;
 int special[]={0x2013,0x2014,0x2022,0xb7,0xb0,0xd7,0xab,0xbb,0x2026,0x2116,0x201c,0x201d,0x201e,0x2019,0x2212};
 for(int j=0;j<(int)(sizeof special/sizeof special[0]);j++)chars[n++]=special[j];
 for(int i=0;i<2;i++){
   fonts[i]=LoadFontFromMemory(".ttf",bytes[i],lengths[i],62,chars,n);
   GenTextureMipmaps(&fonts[i].texture);SetTextureFilter(fonts[i].texture,TEXTURE_FILTER_TRILINEAR);
 }
 for(int i=2;i<=7;i++)texture(i);
}
void ui_free(void){
 for(int i=0;i<2;i++)UnloadFont(fonts[i]);
 for(int i=2;i<16;i++)if(tex[i].id)UnloadTexture(tex[i]);
}
void ui_size(float *x,float *y){
 float w=(float)GetScreenWidth(),h=(float)GetScreenHeight();
 scale=fmaxf(.05f,fminf(w/1440.f,h/810.f));ox=(w-1440*scale)*.5f;oy=(h-810*scale)*.5f;
 *x=(GetMouseX()-ox)/scale;*y=(GetMouseY()-oy)/scale;shift=0;
}
void ui_shift(float dx){shift=dx;}
void block(float x,float y,float w,float h,float radius,uint32_t c){
 if(w<=0||h<=0)return;
 if(radius>.1f)DrawRectangleRounded(rc(x,y,w,h),fminf(1.f,2*radius/fminf(w,h)),12,col(c));
 else DrawRectangleRec(rc(x,y,w,h),col(c));
}
void grad(float x,float y,float w,float h,uint32_t a,uint32_t b,int vert){
 Rectangle r=rc(x,y,w,h);
 DrawRectangleGradientEx(r,col(a),col(vert?b:a),col(b),col(vert?a:b));
}
void stroke(float x,float y,float ex,float ey,float thick,uint32_t c){
 DrawLineEx((Vector2){sx(x),sy(y)},(Vector2){sx(ex),sy(ey)},fmaxf(1,scale*thick),col(c));
}
void rhomb(float x,float y,float d,uint32_t c){
 float a=scale*d*.70710678f;DrawRectanglePro((Rectangle){sx(x),sy(y),a,a},(Vector2){a/2,a/2},45,col(c));
}
void sprite(int id,float x,float y,float w,float h,float angle,uint32_t c){
 int i=id>=30?4:id;texture(i);Texture2D t=tex[i];
 Rectangle src={0,0,(float)t.width,(float)t.height};
 if(id>=30)src=(Rectangle){(float)(id-30)*64,0,64,64};
 DrawTexturePro(t,src,rc(x+w/2,y+h/2,w,h),(Vector2){w*scale/2,h*scale/2},angle,col(c));
}
void backdrop(int id,float zoom,float px,float py,uint32_t tint){
 texture(id);Texture2D t=tex[id];
 float w=(float)GetScreenWidth(),h=(float)GetScreenHeight(),k=fmaxf(w/t.width,h/t.height)*zoom;
 Rectangle r={(w-t.width*k)*.5f+px*scale,(h-t.height*k)*.5f+py*scale,t.width*k,t.height*k};
 DrawTexturePro(t,(Rectangle){0,0,(float)t.width,(float)t.height},r,(Vector2){0},0,col(tint));
}
void label(const char* s,float x,float y,float size,float maxw,uint32_t c,int flags,float spacing){
 Font f=fonts[flags&1];float fs=size*1.22f;
 float tw=MeasureTextEx(f,s,fs,spacing).x;
 if(maxw>0 && tw>maxw){fs*=maxw/tw;spacing*=maxw/tw;tw=maxw;}
 if(flags&2)x-=tw*.5f;
 if(flags&4)x-=tw;
 Vector2 p={roundf(sx(x)),roundf(sy(y)-fs*.51f*scale)};
 if(flags&8)DrawTextEx(f,s,(Vector2){p.x+1,p.y+2},fs*scale,spacing*scale,(Color){7,6,25,180});
 DrawTextEx(f,s,p,fs*scale,spacing*scale,col(c));
}
void ui_dump(const char *name){
 rlDrawRenderBatchActive();Image img=LoadImageFromScreen();ExportImage(img,name);UnloadImage(img);
}
void ui_cursor(int hand){static int last=-1;if(last!=hand){SetMouseCursor(hand?MOUSE_CURSOR_POINTING_HAND:MOUSE_CURSOR_DEFAULT);last=hand;}}
int ui_button(void){
 int k=GetKeyPressed();
 if(k>0)return k;
 for(int i=0;i<7;i++)if(IsMouseButtonPressed(i))return 500+i;
 return 0;
}
int ui_hit(int n){if(n>=500&&n<=506)return IsMouseButtonPressed(n-500);return n>0&&n<350&&(IsKeyPressed(n)||IsKeyPressedRepeat(n));}
int pad_hit(int k){return k>0&&k<=17&&IsGamepadButtonPressed(0,k);}
int pad_button(void){for(int i=1;i<=17;i++)if(pad_hit(i))return i;return 0;}
float pad_axis(int k){return IsGamepadAvailable(0)?GetGamepadAxisMovement(0,k):0;}
int pad_ready(void){return IsGamepadAvailable(0);}
int down_mouse(void){return IsMouseButtonDown(0);}
void ui_shot_start(void){BeginDrawing();ClearBackground((Color){12,13,32,255});}
void ui_end(void){EndDrawing();}
