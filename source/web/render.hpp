#pragma once
#include "materials.hpp"
#include <GLES3/gl3.h>
#include <emscripten/html5.h>
#include <emscripten.h>

namespace gpu {
const char *header=R"(#version 300 es
precision highp float;
precision highp int;
uniform vec4 EyeTime,Hero,R,U,F;
uniform sampler2D randTex;
float saturate(float f){return clamp(f,0.,1.);}
vec4 project(vec3 p){
 vec3 v=p-EyeTime.xyz;
 float z=dot(v,F.xyz);
 return vec4(dot(v,R.xyz)/R.w,dot(v,U.xyz)/U.w,z*1.00032-.192,z);
}
)";
const char *vs=R"(
layout(location=0) in vec3 P;
layout(location=1) in vec4 N;
layout(location=2) in vec4 C;
layout(location=3) in vec2 UV;
out vec3 pos,normal;
out vec2 tex,inlay;
flat out vec4 color;
flat out float mat;
void main(){
 pos=P; normal=N.xyz*2.-1.; tex=UV; mat=round(N.w*255.);
 color=vec4(C.rgb*C.rgb,C.a*31.875); inlay=(C.xz+C.yw*256.)/257.-.5;
 gl_Position=project(P);
})";
const char *fs=R"(
in vec3 pos,normal;
in vec2 tex,inlay;
flat in vec4 color;
flat in float mat;
out vec4 frag;
)";
const char *shade=R"(
 vec3 ray=normalize(pos-EyeTime.xyz),key=normalize(vec3(-.48,.73,.51));
 vec3 light=mix(vec3(.15,.065,.15),vec3(.25,.32,.65),.5+n.y*.5);
 light+=vec3(.41,.46,.81)*saturate(dot(n,key))+vec3(.25,.075,.052)*saturate(-n.x*.7-n.z*.37);
 float spec=pow(saturate(dot(normalize(key-ray),n)),mix(15.,78.,metal))*mix(.04,1.51,metal);
 float rim=pow(saturate(1.-dot(-ray,n)),4.)*(.026+.18*metal);
 vec3 rgb=c*(light+e)+vec3(.62,.71,1.16)*(spec+rim);
 vec3 delta=pos-Hero.xyz;
 if(abs(pos.y-Hero.w)<.35 && n.y>.67){
  float pen=1.+min(3.,abs(Hero.y-Hero.w));rgb*=1.-.95*exp(-dot(delta.xz,delta.xz)*5./pen)/pen;
 }
 if(dist<30.)rgb+=vec3(1.4,.46,.07)*pow(saturate(1.-abs(dot(ray,n))),3.)*saturate(2.13-length(delta-vec3(0,1.1,0)));
 if(EyeTime.y< -60. && pos.y< -83.){
  float mist=fbm(pos.xz*.067-vec2(.021,.012)*EyeTime.w);
  rgb=mix(rgb,vec3(.22,.27,.56),(1.-smoothstep(-96.,-89.+mist*5.,pos.y))*smoothstep(4.,39.,dist)*(.31+.51*mist));
 }
 if(mat==3.)rgb*=vec3(.92,.72,.85); float tr=transmittance(dist,pos.y)*(1.-smoothstep(210.,335.,dist));
 rgb=mix(haze(pos,ray,dist),rgb,tr);
 frag=vec4(sqrt(max(rgb,vec3(0.))*.18),1.);
})";
const char *full=R"(
out vec2 uv;
void main(){uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(uv*2.-1.,1.,1.);}
)";
const char *skyFS=R"(
in vec2 uv;out vec4 frag;
void main(){
 vec2 v=uv*2.-1.;
 vec3 ray=normalize(F.xyz+R.xyz*v.x*R.w+U.xyz*v.y*U.w);
 vec3 col=sky(ray);
 if(ray.y<-.025){
  vec2 p=ray.xz/(.08-ray.y)*2.+EyeTime.w*.004;
  col=mix(col,mix(vec3(.035,.03,.146),vec3(.21,.32,.82),smoothstep(.27,.84,fbm(p+fbm(p*1.85)))),smoothstep(.025,.38,-ray.y));
 }
 frag=vec4(sqrt(col*.18),1.);
})";
const char *lampVS=R"(
layout(location=0) in vec4 bulb;
layout(location=1) in vec4 tint;
out vec3 power;
void main(){
 vec4 p=project(bulb.xyz);
 gl_PointSize=clamp(bulb.w*F.w/(U.w*max(.6,p.w))*.64,2.,220.);
 power=sqrt(max(tint.rgb,vec3(0.)))*(.042+min(.33,tint.w*2.5))*exp(-max(0.,p.w-14.)*.008);
 p.z-=min(p.w*.015,.113)*min(.085,bulb.w*.014)/max(.5,p.w);
 gl_Position=p;
})";
const char *lampFS=R"(
in vec3 power;out vec4 frag;
void main(){vec2 d=gl_PointCoord*2.-1.;float r=dot(d,d);frag=vec4(power*(exp(-r*5.)*.52+exp(-r*48.)*.65),0.);}
)";
const char *postFS=R"(
in vec2 uv;out vec4 frag;uniform sampler2D frame;
vec3 tap(float level){vec3 a=textureLod(frame,uv,level).rgb;return a*a*5.56;}
void main(){
 vec2 dx=.46/vec2(textureSize(frame,0)); vec3 a=textureLod(frame,uv,0.).rgb; vec3 edges=(textureLod(frame,uv+dx,0.).rgb+textureLod(frame,uv-dx,0.).rgb+textureLod(frame,uv+vec2(-dx.x,dx.y),0.).rgb+textureLod(frame,uv+vec2(dx.x,-dx.y),0.).rgb)*.25; a=mix(a,edges,.56); vec3 col=a*a*5.56;
 vec3 bloom=tap(2.)*.17+tap(3.5)*.22+tap(5.)*.27+tap(6.5)*.19;
 col=col*.71+max(vec3(0.),bloom-.082)*.60;
 vec2 d=uv-.5;col*=1.12-dot(d,d)*.83;
 col=col*(2.51*col+.03)/(col*(2.43*col+.59)+.14);
 col=mix(vec3(dot(col,vec3(.2126,.7152,.0722))),col,1.12);
 frag=vec4(pow(max(col,vec3(0.)),vec3(.4545)),1.);
})";
GLuint program(std::string vertex,std::string fragment){
 GLuint out=glCreateProgram();
 auto attach=[&](GLenum type,std::string s){
  s=header+s;GLuint id=glCreateShader(type);const char *p=s.c_str();
  glShaderSource(id,1,&p,nullptr);glCompileShader(id);int ok;
  glGetShaderiv(id,GL_COMPILE_STATUS,&ok);
  if(!ok){char buf[4096];glGetShaderInfoLog(id,sizeof buf,nullptr,buf);puts(buf);abort();}
  glAttachShader(out,id);glDeleteShader(id);
 };
 attach(GL_VERTEX_SHADER,vertex);attach(GL_FRAGMENT_SHADER,fragment);
 glLinkProgram(out);int ok;glGetProgramiv(out,GL_LINK_STATUS,&ok);
 if(!ok){char buf[4096];glGetProgramInfoLog(out,sizeof buf,nullptr,buf);puts(buf);abort();}
 return out;
}
struct Page{
 GLuint vao=0,vbo=0,ibo=0;
 vector<Batch> batches;
 void init(bool lamps=false){
  glGenVertexArrays(1,&vao);glBindVertexArray(vao);
  glGenBuffers(1,&vbo);glBindBuffer(GL_ARRAY_BUFFER,vbo);
  auto attr=[](int i,int n,int offset,bool byte=false,int stride=sizeof(Vertex)){
   glEnableVertexAttribArray(i);glVertexAttribPointer(i,n,byte?GL_UNSIGNED_BYTE:GL_FLOAT,byte,stride,(void*)(uintptr_t)offset);
  };
  if(lamps){attr(0,4,0,false,32);attr(1,4,16,false,32);return;}
  glGenBuffers(1,&ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
  attr(0,3,0);attr(1,4,12,true);attr(2,4,16,true);attr(3,2,20);
 }
 void upload(Mesh& m,GLenum use){
  glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
  glBufferData(GL_ARRAY_BUFFER,m.v.size()*sizeof(Vertex),m.v.data(),use);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER,m.ix.size()*4,m.ix.data(),use);
 }
};
}
struct Renderer {
 inline static vector<gpu::Page> pages;
 vector<Light> fixedLights,lights;
 gpu::Page moving,bulbs;
 int w=0,h=0;
 GLuint scene,sky,lamp,post,fbo,frame,depth,noise;
 static void page(Mesh& m){
  if(m.v.empty())return;
  auto& p=pages.emplace_back();p.init();p.upload(m,GL_STATIC_DRAW);
  p.batches.swap(m.batches);m.ix.clear();m.v.clear();m.first=m.base=0;
 }
 void finish(Mesh& m){m.flush();page(m);fixedLights.swap(m.lights);}
 void init(){
  using namespace gpu;
  scene=program(vs,std::string(fs)+atmosphere+surfaces+shade);
  sky=program(full,std::string(atmosphere)+skyFS);lamp=program(lampVS,lampFS);post=program(full,postFS);
  glGenFramebuffers(1,&fbo);glGenTextures(1,&frame);glGenTextures(1,&noise);glGenRenderbuffers(1,&depth);
  glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,noise);
  vector<unsigned char> pixels(65536);Random r;
  for(auto& i:pixels)i=r.next()&255;
  glTexImage2D(GL_TEXTURE_2D,0,GL_R8,256,256,0,GL_RED,GL_UNSIGNED_BYTE,pixels.data());
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glActiveTexture(GL_TEXTURE0);
  moving.init();bulbs.init(true);
 }
 void render(Camera c,Player hero,float time,Mesh& live){
  int x,y;emscripten_get_canvas_element_size("#game",&x,&y);
  glBindFramebuffer(GL_FRAMEBUFFER,fbo);
  if(w!=x||h!=y){
   w=x;h=y;glViewport(0,0,w,h);
   glBindTexture(GL_TEXTURE_2D,frame);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
   glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
   glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,frame,0);
   glBindRenderbuffer(GL_RENDERBUFFER,depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,h);
   glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);
   if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)abort();
  }
  glBindTexture(GL_TEXTURE_2D,0);glClear(GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT);
  V f=unit(c.dir),r=unit(f.right()),u=cross(f,r);
  float ty=tanf(c.fov*.5f),tx=ty*w/h,rx=sqrtf(1+tx*tx),ry=sqrtf(1+ty*ty);
  auto pass=[&](GLuint id){
   glUseProgram(id);
   auto vec=[&](const char *s,V v,float a){glUniform4f(glGetUniformLocation(id,s),v.x,v.y,v.z,a);};
   vec("R",r,tx);vec("U",u,ty);vec("F",f,h);vec("EyeTime",c.p,time);vec("Hero",hero.p,hero.shadow);
   glUniform1i(glGetUniformLocation(id,"randTex"),1);
  };
  auto visible=[&](V center,float rad,float range){
   V v=center-c.p;float z=dot(v,f);
   return z+rad>.09f && dot(v,v)<(range+rad)*(range+rad) && fabsf(dot(v,r))<tx*z+rad*rx && fabsf(dot(v,u))<ty*z+rad*ry;
  };
  glBindVertexArray(0);glDisable(GL_DEPTH_TEST);pass(sky);glDrawArrays(GL_TRIANGLES,0,3);
  glEnable(GL_DEPTH_TEST);pass(scene);
  moving.upload(live,GL_STREAM_DRAW);
  glDrawElements(GL_TRIANGLES,live.ix.size(),GL_UNSIGNED_INT,nullptr);
  for(auto& p:pages){
   bool bind=true;
   for(auto& b:p.batches)if(visible(b.center,b.radius,min(300.f,b.range))){
    if(bind){glBindVertexArray(p.vao);bind=false;}
    glDrawElements(GL_TRIANGLES,b.count,GL_UNSIGNED_INT,(void*)(uintptr_t)(b.start*4));
   }
  }
  lights.clear();
  for(auto list:{&fixedLights,&live.lights})for(auto& l:*list)if(visible(l.p,l.radius,175))lights.push_back(l);
  glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glDepthMask(GL_FALSE);
  pass(lamp);glBindVertexArray(bulbs.vao);glBindBuffer(GL_ARRAY_BUFFER,bulbs.vbo);
  glBufferData(GL_ARRAY_BUFFER,lights.size()*sizeof(Light),lights.data(),GL_STREAM_DRAW);
  glDrawArrays(GL_POINTS,0,lights.size());
  glDisable(GL_BLEND);glDepthMask(GL_TRUE);glDisable(GL_DEPTH_TEST);
  glBindVertexArray(0);glBindFramebuffer(GL_FRAMEBUFFER,0);glBindTexture(GL_TEXTURE_2D,frame);
  glGenerateMipmap(GL_TEXTURE_2D);glUseProgram(post);glDrawArrays(GL_TRIANGLES,0,3);
 }
};
