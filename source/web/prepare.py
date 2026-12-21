"""Build portable views of the native platform-neutral game and material functions."""
from pathlib import Path
import re
out=Path('build/web')
out.mkdir(exist_ok=True,parents=True)
def src(f):return (Path("src")/f).read_text('utf8')
def put(f,s):(out/f).write_text(s,encoding='utf8')
def section(s,a,b):return s[s.index(a):s.index(b,s.index(a))]
for f in ['mesh.hpp','city.hpp','tram.hpp','traveler.hpp','locale.hpp','audio.hpp','tour.hpp','lanterns.hpp']:
    s=src(f).replace('#include "renderer.hpp"','')
    if f=='audio.hpp':s=s[:s.index('struct Audio {')].replace('#include <mmsystem.h>','')
    if f=='mesh.hpp':
        # Stream static geometry in small pages. Dynamic character meshes retain full resolution.
        s=s.replace('void flush(float','void (*stream)(Mesh&)=nullptr;\n    void flush(float').replace('base = (u32)v.size();','base = (u32)v.size(); if(stream && base>85000)stream(*this);')
        s=s.replace('V h = unit(b - a),','if(stream && r<.19f)n=min(n,5);\n        V h = unit(b - a),').replace('u32 k = (u32)v.size();','if(stream && length(x)<.29f){nx=min(nx,5);ny=min(ny,3);}\n        u32 k = (u32)v.size();')
    if f=='city.hpp':s=s.replace('10500000','180000').replace('21500000','440000').replace('if (distance > 320)','if (distance > 205)')
    put(f,s)
s=src('main.cpp')
g=section(s,'struct Game {','    void verifyTransit()')+section(s,'    AcousticScene tourSound()', '    void film(')+'};\n'
g=g.replace('Audio audio;', 'Synth synth;').replace('void init(HWND window, bool warp)', 'void init()').replace('gfx.init(window, warp);','gfx.init();').replace('Mesh map;','Mesh map; map.stream=Renderer::page;')
g=g.replace(section(g,'        // Live sessions','        logFile << "Boat'), '        for(auto& lane:fleet.lanes)lane.seed^=unsigned(emscripten_get_now());\n')
g=g.replace('gfx.upload(gfx.fixed, map, false);','gfx.finish(map);').replace('input.paint(gfx);','').replace('VK_SHIFT','16')
g=re.sub(r' *gfx.hud\(.*','',g)
g=g.replace(section(g,'        logFile << map.v.size()', '        gfx.finish(map);'), '')
put('game.hpp',g)
h=Path('shaders/ambar.hlsl').read_text('utf8')
def glsl(s):
    s=re.sub(r'//.*','',s).replace('float2','vec2').replace('float3','vec3').replace('float4','vec4').replace('frac(','fract(').replace('lerp(','mix(').replace('atan2(','atan(').replace('uint k=g.mat','float k=mat').replace('g.n','normal').replace('g.color','color').replace('g.p','pos').replace('g.uv','tex').replace('g.inlay','inlay')
    s=re.sub(r'(?<![\w.])(\d+)(?![\w.])',r'\1.',s)
    return re.sub(r'clip\((.*)\);',r'if ((\1)<0.) discard;',s).replace('Noise.SampleLevel(Repeat,(i+u+.5)/256.,0.).x','textureLod(randTex,(i+u+.5)/256.,0.).x')
common=glsl(section(h,'float hash(','struct In {')+section(h,'float stars(','float occlusion('))
material=glsl(section(h,'float band(','GBuffer material')+'void main(){\n'+section(h,'    float3 n=normalize(g.n)','    GBuffer o;'))
put('materials.hpp','const char *atmosphere=R"GLSL('+common+')GLSL";\nconst char *surfaces=R"GLSL('+material+')GLSL";')
