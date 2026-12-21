#include <iostream>
#include <algorithm>
#include <cmath>
static auto& logFile=std::cout;
#include "mesh.hpp"
struct Camera {V p,dir;float fov;};
#include "city.hpp"
#include "tour.hpp"
#include "lanterns.hpp"
#include "audio.hpp"
#include "render.hpp"
struct Input{
 bool keys[256]{},jump=false,use=false,home=false,reset=false,menu=true,touring=false,boats=false,guide=false,paused=false;
 float yaw=-.072f,pitch=.024f,zoom=6.4f,tourTime=0;
 int stop=-1;
}input;
#include "game.hpp"
static Game *game;
static int16_t pcm[8192];
extern "C" {
EMSCRIPTEN_KEEPALIVE int16_t *samples(int n){
 if(n<1||n>4096)return nullptr;
 auto scene=input.touring?game->tourSound():game->sound;
 if(input.menu||input.paused||input.guide){scene.cable=scene.air=scene.walk=0;}
 game->synth.render(pcm,n,scene);return pcm;
}
EMSCRIPTEN_KEEPALIVE void key(int k,int down){
 if(k<0||k>255)return;
 input.keys[k]=down;
 if(!down)return;
 if(k==32)input.jump=true;
 if(k==70)input.use=true;
 if(k==82)input.reset=true;
 if(k==36)input.home=true;
 if(k>=49 && k<=54)input.stop=k-49;
}
EMSCRIPTEN_KEEPALIVE void mode(int m,int frozen){
 if(m>=2&&(!input.touring||input.boats!=(m==3)))input.tourTime=0;
 input.menu=m==0;input.touring=m>=2;input.boats=m==3;input.paused=frozen;
 std::fill_n(input.keys,256,false);input.jump=input.use=input.reset=input.home=false;input.stop=-1;
}
EMSCRIPTEN_KEEPALIVE void camera(float x,float y,float dz){
 input.yaw+=x*.0042f;input.pitch=std::clamp(input.pitch+y*.0034f,-.73f,1.34f);
 input.zoom=std::clamp(input.zoom*expf(dz*.00112f),2.55f,34.f);
}
EMSCRIPTEN_KEEPALIVE void draw(float dt){
 game->screen(std::clamp(dt,0.f,.1f));
 auto& p=game->player;auto& t=game->tram;
 EM_ASM({window.indicate($0,$1,$2,$3,$4,$5,$6,$7);},p.grounded,p.gliding,t.on,t.booked,t.waiting,t.nearby,t.distance,t.clock);
}
}
int main(){
 EmscriptenWebGLContextAttributes a;
 emscripten_webgl_init_context_attributes(&a);a.majorVersion=2;a.alpha=false;a.antialias=false;a.depth=false;
 auto ctx=emscripten_webgl_create_context("#game",&a);
 if(ctx<=0||emscripten_webgl_make_context_current(ctx)!=EMSCRIPTEN_RESULT_SUCCESS){EM_ASM({window.failed()});return 1;}
 game=new Game;game->init();
 EM_ASM({window.ready()});return 0;
}
