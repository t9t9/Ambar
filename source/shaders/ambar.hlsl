// Ámbar — world, deferred lighting and camera passes (SM 5.0)
cbuffer Frame : register(b0) {
    row_major float4x4 VP, InvVP, SunVP;
    float4 EyeTime, CamRight, CamUp, CamForward;
    float4 Hero;                  // foot position, deck height
    float4 Pixel;                 // texel size, resolution
    float4 FilterData;                   // filter texel size, level, exposure
};
Texture2D<float4> Base : register(t0);
Texture2D<float4> Normal : register(t1);
Texture2D<float> Depth : register(t2);
Texture2D<float> Shadow : register(t3);
Texture2D<float4> Noise : register(t4);
Texture2D<float4> Glow : register(t5);
SamplerState Linear : register(s0);
SamplerState Repeat : register(s1);
SamplerComparisonState ShadowSampler : register(s2);
static const float PI=3.14159265;
static const float3 key=normalize(float3(-.48,.73,.51));
float hash(float2 p) {
    float3 t=frac(p.xyx*float3(.1031,.1030,.0973));
    t+=dot(t,t.yzx+33.33);
    return frac((t.x+t.y)*t.z);
}
float noise(float2 p){
    float2 i=floor(p),u=frac(p);u=u*u*(3-2*u);
    return Noise.SampleLevel(Repeat,(i+u+.5)/256,0).x;
}
float fbm(float2 p){
    return .54*noise(p)+.27*noise(p*2.12+7)+.13*noise(p*4.35)+.06*noise(p*8.8);
}
struct In {float3 p:POSITION;float4 norm:NORMAL;float4 color:COLOR;float2 uv:TEXCOORD;};
struct Geo {
    float4 clip:SV_Position;
    float3 p:POSITION;float3 n:NORMAL;nointerpolation float4 color:COLOR;float2 uv:TEXCOORD0;
    nointerpolation uint mat:TEXCOORD1;
    float2 inlay:TEXCOORD2;
};
Geo sceneVS(In v){
    Geo o;
    o.clip=mul(float4(v.p,1),VP);
    o.p=v.p;o.n=v.norm.xyz*2-1;o.mat=uint(v.norm.w*255+.5);
    o.color=float4(v.color.rgb*v.color.rgb,v.color.w*31.875);
    o.inlay=(v.color.xz+256*v.color.yw)/257-.5;
    o.uv=v.uv;return o;
}
float4 shadowVS(In v):SV_Position{return mul(float4(v.p,1),SunVP);}
struct GBuffer{float4 base:SV_Target0;float4 normal:SV_Target1;};
float band(float x,float width,float aa){return 1-smoothstep(width-aa,width+aa,abs(x));}
GBuffer material(Geo g,bool face:SV_IsFrontFace){
    float3 n=normalize(g.n),c=g.color.rgb;
    float e=g.color.w,metal=0;
    float2 uv=g.uv,plane=abs(n.y)>.64?g.p.xz:float2(abs(n.x)>.67?g.p.z:g.p.x,g.p.y);
    float dist=length(g.p-EyeTime.xyz);
    uint k=g.mat;
    float2 grad=fwidth(uv);
    if(k==6){
        // Arched lights, brass mullions and a recessed stone frame
        float2 f=frac(uv)-.5;
        float2 q=float2(abs(f.x),max(0.,f.y-.117)*1.47);
        float style=frac(e*.73+g.color.g*7.3);
        float sdf=max(length(q)-.207,-f.y-.285);
        if(style<.30)sdf=max(abs(f.x)-.217,abs(f.y)-.227);
        if(style>.79)sdf=max(length(q*float2(1.24,1))-.207,-f.y-.23);
        clip(-sdf+.044);
        float id=hash(floor(uv)+floor(float2(e*63,style*12)));
        float bright=id<.34?.01:lerp(.20,1.18,frac(id*5.743));
        float litPane=step(sdf,-.02);
        float lineWidth=max(grad.x,grad.y);
        float bars=max(band(f.x,.014,.004),max(band(f.y-.09,.013,.003),band(f.y+.14,.012,.003)));
        bars*=1-smoothstep(.018,.14,lineWidth);
        float3 pane=c*lerp(float3(.95,.46,.32),float3(1.12,1.09,1.4),frac(id*13.73))*(.76+.42*f.y);
        c=lerp(float3(.56,.244,.106),pane,litPane);
        e=litPane*e*bright*(1-.97*bars);
        c*=lerp(1.,.035,bars*litPane);
        if(id<.34)c*=float3(.037,.07,.17);
        if(sdf>0.)c*=.35;
    }else if(k==3){
        // A marigold carpet with a double inlaid braid and a scalloped border.
        float edge=min(uv.y,1-uv.y)*8.5;
        float2 a=float2(uv.x,uv.y*8.5);
        float f=fbm(a*1.64),u=noise(a*20),v=noise(a*54);
        float h=hash(floor(a*12+u));
        c=lerp(float3(.39,.028,.006),float3(1,.39,.009),saturate(f*.85+u*.6+v*.48+h*.4-.63));
        e=.31+f*.67+v*.34;
        n=normalize(n+float3(u-.5,0,v-.5)*.45*saturate(1-dist/41));
        float aa=min(.07,grad.y*6+.001);
        float chain=abs(frac(a.x*.89)-.5)+abs(edge-.514);
        float braid=max(band(chain-.265,.027,aa),band(chain-.12,.034,aa));
        float border=max(band(edge-.23,.037,aa),max(band(edge-.805,.024,aa),band(edge-.91,.012,aa)));
        if(edge<.865){c=float3(.145,.021,.019)*(.65+u*.5);e=.16;}
        float ink=saturate(braid+border);
        c=lerp(c,float3(1,.578,.068),ink);e+=ink*1.36;
        if(edge<.095){c=float3(1,.43,.057);e=2.4;}
        metal=.12;
    }else if(k==14){
        float2 q=g.p.xz;
        float t=EyeTime.w;
        float2 uvw=q*float2(.65,3.1);
        float waves=noise(uvw+float2(t*.52,t*.24))+noise(uvw.yx*1.7-t*.62)*.47;
        float mist=fbm(q*.058-float2(.038,.009)*t+waves*.05);
        float ripple=smoothstep(.83,1.34,waves);
        c=lerp(float3(.015,.033,.103),float3(.19,.33,.64),smoothstep(.29,.76,mist));
        c+=float3(.049,.084,.145)*ripple;
        n=normalize(float3(.13*(noise(q*1.28+t*.27)-.5),1,.22*(waves-.74)));
        e=.43;metal=.41;
    }else if(k==13){
        // The landing's radial sun inlay shares the deck itself, with no
        // floating decal. UVs track the fan even on skewed approaches.
        float2 p=g.inlay*2.55;
        float radius=length(p), angle=atan2(p.y,p.x);
        float2 cell=uv*float2(10,14);
        cell.y+=.5*floor(cell.x);
        float2 f=abs(frac(cell)-.5);
        float aa=clamp(max(grad.x,grad.y),.00045,.03);
        float detail=1-smoothstep(.008,.037,aa);
        float mortar=smoothstep(.44,.49,max(f.x,f.y))*detail;
        float tint=lerp(.5,hash(floor(cell)),detail);
        c=lerp(float3(.12,.046,.079),float3(.42,.195,.13),tint)*(1-.51*mortar);
        float side=min(uv.y,1-uv.y);
        float end=min(uv.x,1-uv.x);
        if(side<.095||end<.088)c=float3(.024,.051,.097)*(1-.34*mortar);
        float ink=max(band(side-.082,.008,aa),band(end-.076,.006,aa));
        ink=max(ink,band(side-.032,.004,aa));
        ink=max(ink,band(end-.026,.004,aa));
        float star=.103+.136*pow(abs(cos(4*angle)),5);
        float sun=1-smoothstep(star-aa,star+aa,radius);
        float ring=max(band(radius-.294,.009,aa),band(radius-.264,.004,aa));
        if(radius<.294)c=float3(.023,.073,.109)*(1-.31*mortar);
        float rays=smoothstep(.8,1.,cos(32*angle))*band(radius-.204,.04,aa);
        float filigree=band(radius-.251,.005,aa)*step(.33,cos(16*angle));
        sun*=.61+.39*step(0,sin(8*angle));
        ink=max(ink,max(ring,max(sun,max(filigree,rays)*detail)));
        if(radius<.093)ink=band(radius-.071,.009,aa)+1-smoothstep(.04,.055,radius);
        float3 brass=float3(1,.524,.112);
        c=lerp(c,brass,saturate(ink));
        metal=.12+.67*ink;
        e=.075+ink*(.34+.32*smoothstep(.20,.49,uv.x));
    }else if(k==7||k==11){
        float2 a=k==7?float2(uv.x,uv.y*7.35):plane;
        float2 f=a*float2(1.24,1.87);
        f.x+=floor(f.y)*.5;
        float2 r=abs(frac(f)-.5);
        float id=hash(floor(f)),v=noise(a*11);
        float footprint=max(fwidth(f.x),fwidth(f.y));
        float detail=1-smoothstep(.25,1.25,footprint);
        float grout=smoothstep(.448,.488,max(r.x,r.y))*(1-smoothstep(22,60,dist))*detail;
        id=lerp(.5,id,detail);
        v=lerp(.5,v,detail);
        if(k==7){
            c=lerp(float3(.25,.116,.114),float3(.48,.26,.223),id);
            float l=min(uv.y,1-uv.y);
            if(l<.092)c*=.36;
            if(abs(l-.075)<.005 || l<.012){c=float3(1,.52,.14);e=1;}
        }
        c*=(.73+id*.37+v*.14)*(1-grout*.54);
        n=normalize(n+float3(v-.5,.0,id-.5)*.088);
    }else if(k==2){
        float2 a=plane*float2(3.28,4.85);
        a.x+=.5*floor(a.y);
        c*=(.67+.35*hash(floor(a))+.2*frac(a.y))*(1-.41*step(.92,frac(a.y)));
        metal=.15;
    }else if(k==1){
        c*=.68+.42*noise(plane*.8)+.17*noise(plane*8);
        c*=.64+.36*saturate(min(uv.y,1-uv.y)*8);
        n=normalize(n+float3(1,0,1)*(noise(plane*12.4)-.5)*.056);
    }else if(k==4){
        metal=1;
    }else if(k==5||k==8){
        c*=.92+.16*noise(plane*181);
        e+=.16;
    }else if(k==9){
        float2 leaf=uv-.5;
        leaf.x*=1.05+.43*leaf.y;
        leaf.y+=.08*cos(leaf.x*9);
        clip(.197-dot(leaf,leaf));
        float vein=1-.23*abs(uv.x-.5)*2;
        c*=vein*(.81+.37*uv.y);
        n=normalize(n+float3(.71,.23,.15)*(.5-uv.x));
    }else if(k==10){
        float2 s=float2((uv.x-.5)*2,(uv.y-.49)*.87);
        float r=length(s);
        float phi=atan2(s.y,s.x);
        float petal=.18+.047*cos(12*phi);
        float radial=abs(frac(uv.x*8)-.5)*2;
        float stitch=abs(radial-uv.y*1.26);
        float ring=abs(r-petal);
        float3 baseColor=lerp(float3(.48,.009,.016),float3(.95,.126,.014),.18+.72*radial);
        if(uv.y>.77||abs(s.x)>.918)baseColor=float3(.009,.044,.172);
        float pattern=max(band(stitch-.10,.017,.007),band(stitch-.28,.009,.004));
        if(r<.26)pattern=0;
        if(r<.083||ring<.015||abs(r-.112)<.007||abs(r-.277)<.008||abs(uv.y-.765)<.012||abs(uv.y-.934)<.017||radial>.971)pattern=1;
        c=lerp(baseColor,float3(1,.635,.084),pattern);e=.27+pattern*.91;
        if(dot(n,EyeTime.xyz-g.p)<0)n=-n;
    }
    GBuffer o;
    o.base=float4(c,e);o.normal=float4(n*.5+.5,metal);return o;
}

struct Screen {float4 p:SV_Position;float2 uv:TEXCOORD;};
Screen fullscreen(uint id:SV_VertexID){
    Screen o;o.uv=float2((id<<1)&2,id&2);o.p=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;
}
float3 posAt(float2 uv,float z){
    float4 q=mul(float4(uv*float2(2,-2)+float2(-1,1),z,1),InvVP);
    return q.xyz/q.w;
}
float3 rayAt(float2 uv){
    float2 s=uv*float2(2,-2)+float2(-1,1);
    return normalize(CamForward.xyz+CamRight.xyz*(s.x*CamRight.w)+CamUp.xyz*(s.y*CamUp.w));
}
float stars(float2 p){
    float2 f=frac(p)-.5;
    float id=hash(floor(p));
    float a=lerp(.018,.124,frac(id*58.7));
    float r=dot(f,f)/(a*a);
    return step(.927,id)*exp(-r)*(.75+.25*sin(id*1e4+EyeTime.w));
}
float3 sky(float3 d){
    float2 u=d.xz/(.11+max(.04,d.y))*.95;
    float2 v=u+EyeTime.w*.00195;
    float t=fbm(v*2.3+fbm(v*3.3));
    float cloud=smoothstep(.41,.84,t);
    float3 col=lerp(float3(.105,.125,.52),float3(.006,.017,.095),smoothstep(-.13,.6,d.y));
    col+=cloud*float3(.122,.071,.291);
    col+=float3(.17,.084,.26)*pow(saturate(1-abs(d.y-.05)),5);
    float2 st=d.xz/(.84+max(d.y,0.));
    col+=float3(.84,1,1.5)*(stars(st*148)*2.45+stars(st*326)*1.14)*smoothstep(.02,.45,d.y);
    float ang=length(d-normalize(float3(-.294,.321,1)));
    col+=float3(1.2,.75,.52)*(.034/(.018+ang*ang*7)+3.25*(1-smoothstep(.042,.044,ang)));
    return lerp(col,float3(.048,.037,.175)+cloud*float3(.098,.17,.44),smoothstep(.0,.55,-d.y));
}
float transmittance(float dist,float h){
    float ext=.00265+.0068*smoothstep(7,105,-h);
    return exp(-max(0,dist-7)*ext-.0000062*dist*dist);
}
float3 haze(float3 p,float3 dir,float dist){
    float t=fbm(p.xz*.015+float2(p.y*.024,EyeTime.w*.008));
    float h=saturate(-p.y*.011+.29);
    float3 mist=lerp(float3(.021,.036,.152),float3(.05,.029,.175),h);
    mist+=float3(.092,.19,.603)*smoothstep(.364,.837,t);
    mist+=float3(.194,.024,.216)*smoothstep(.38,.94,noise(p.zy*.021))*(.46+h);
    return lerp(mist,sky(dir),smoothstep(260,651,dist));
}
float occlusion(float2 uv,float3 p,float3 n,float dist){
    float seed=hash(floor(uv*Pixel.zw))*6.28318;
    float2 a=float2(cos(seed),sin(seed));
    float sum=0;
    float radius=min(1.85,.58+.028*dist);
    float scale=min(.135,radius/(2*dist*CamUp.w));
    [unroll]for(int i=0;i<10;i++){
        float2 q=uv+a*scale*float2(Pixel.w/Pixel.z,1)*((i+.58)/10.);
        float3 dir=posAt(q,Depth.Load(int3(clamp(q*Pixel.zw,0,Pixel.zw-1),0)))-p;
        float len=length(dir);
        sum+=saturate(dot(dir,n)/max(len,.0001)-.081)*saturate(1-len/radius);
        a=float2(a.x*-.7374-a.y*.6755,a.x*.6755-a.y*.7374);
    }
    return max(.35,1-sum*.208);
}
float visibility(float3 p,float3 n){
    float3 s=mul(float4(p+.078*n,1),SunVP).xyz;
    s.xy=s.xy*float2(.5,-.5)+.5;
    if(any(s.xy<0)||any(s.xy>1))return .65;
    float v=0;
    [unroll]for(int i=0;i<4;i++){
        float2 uv=s.xy+(float2(i&1,i>>1)-.5)*.00032;
        v+=Shadow.SampleCmpLevelZero(ShadowSampler,uv,s.z-.00031);
    }
    return v*.25;
}
float3 cloudSea(float3 dir){
    float d=clamp((-108-EyeTime.y)/min(-.001,dir.y),.01,853.);
    float2 p=(EyeTime.xz+d*dir.xz)*.013+float2(.006,.001)*EyeTime.w;
    float h=fbm(p*2.08+fbm(p*.86)*3);
    float3 c=lerp(float3(.026,.016,.132),float3(.202,.244,.73),smoothstep(.22,.79,h));
    c+=float3(.22,.025,.122)*noise(p*1.7)*smoothstep(.42,.77,h);
    return c;
}
// Trace short reflections against the visible city and the passing hulls.
// A depth miss blends back into the moving violet fog on the water.
float3 reflection(float3 p,float3 ray,float3 n,float3 base){
    float3 d=reflect(ray,normalize(lerp(float3(0,1,0),n,.58)));
    float s=.07;
    [loop]for(int i=0;i<30;i++){
        float3 q=p+d*s;
        float4 clipPos=mul(float4(q,1),VP);
        float2 uv=.5+float2(.5,-.5)*clipPos.xy/clipPos.w;
        if(any(uv<=0)||any(uv>=1))break;
        int3 px=int3(uv*Pixel.zw,0);
        float z=Depth.Load(px);
        if(z>0 && z>=clipPos.z/clipPos.w){
            float3 hit=posAt(uv,z);
            if(hit.y>p.y+.02 && length(q-hit)<.32+s*.21){
                float4 paint=Base.Load(px);
                float2 fade=saturate(min(uv,1-uv)*13);
                return lerp(base,paint.rgb*(.43+paint.w*.81),fade.x*fade.y*.36);
            }
        }
        s=s*1.15+.064;
    }
    return base;
}
float4 shade(Screen f):SV_Target{
    int3 px=int3(f.p.xy,0);
    float z=Depth.Load(px);
    float3 ray=rayAt(f.uv);
    if(z<=0){
        float3 farColor=sky(ray);
        if(ray.y<-.04)farColor=lerp(farColor,cloudSea(ray),smoothstep(.04,.27,-ray.y));
        return float4(farColor,1);
    }
    float4 albedo=Base.Load(px),normal=Normal.Load(px);
    float3 p=posAt(f.uv,z);
    float3 n=normalize(normal.xyz*2-1);
    float dist=length(p-EyeTime.xyz);
    float ambient=dist<110?occlusion(f.uv,p,n,dist):1;
    float v=visibility(p,n);
    float up=saturate(.5+.5*n.y);
    float3 irradiance=lerp(float3(.094,.039,.106),float3(.19,.24,.53),up)*ambient;
    irradiance+=float3(.45,.56,1.02)*saturate(dot(n,key))*v;
    irradiance+=float3(.164,.043,.055)*saturate(-n.x*.7-n.z*.37);
    float3 halfVector=normalize(key-ray);
    float spec=pow(saturate(dot(halfVector,n)),lerp(15,78,normal.w))*lerp(.06,2.2,normal.w)*v;
    float rim=pow(saturate(1-dot(-ray,n)),4)*(.031+.17*normal.w);
    float3 rgb=albedo.rgb*irradiance+float3(.62,.71,1.16)*(spec+rim)*ambient;
    rgb+=albedo.rgb*albedo.a;
    if(dist<40){
        float3 toKey=Hero.xyz+float3(-1.45,2.67,.84)-p;
        float edge=pow(1-abs(dot(ray,n)),3)*smoothstep(.0,.9,dot(normalize(toKey),n));
        rgb+=float3(1.8,.52,.07)*edge*saturate(2.1-length(p-Hero.xyz-float3(0,1.1,0)));
    }
    float3 toHero=p-Hero.xyz;
    if(abs(p.y-Hero.w)<.35 && n.y>.67){
        float2 q=toHero.xz+float2(-.035,.037);
        float penumbra=1+min(3,abs(Hero.y-Hero.w));
        rgb*=1-.94*exp(-dot(q,q)*5/penumbra)/penumbra;
    }
    if(EyeTime.y< -63 && abs(p.y+95.85)<.008 && n.y>.9 && dist<50){
        rgb=lerp(reflection(p,ray,n,rgb),rgb,smoothstep(32,50,dist));
    }
    if(EyeTime.y< -60 && p.y< -83){
        float2 pos=p.xz*.067-float2(.021,.012)*EyeTime.w;
        float density=smoothstep(.24,.78,fbm(pos));
        float veil=(1-smoothstep(-96.,-89.+density*5,p.y))*smoothstep(4,39,dist);
        rgb=lerp(rgb,float3(.22,.27,.56),veil*(.34+.46*density));
    }
    float tr=transmittance(dist,p.y);
    tr*=1-.35*smoothstep(245,382,length(p.xz));
    rgb=lerp(haze(p,ray,dist),rgb,tr);
    if(p.y< -66&&ray.y<-.04)
        rgb=lerp(rgb,cloudSea(ray),smoothstep(66,108,-p.y)*smoothstep(12,70,dist)*(1-.72*smoothstep(60,92,-EyeTime.y)));
    return float4(rgb,1);
}
struct Lamp {float3 center:POSITION;float radius:RADIUS;float3 rgb:COLOR;float glow:GLOW;};
struct Disc {float4 p:SV_Position;nointerpolation float4 center:TEXCOORD0;nointerpolation float4 color:TEXCOORD1;};
Disc lightVS(Lamp i,uint id:SV_VertexID){
    Disc o;
    float4 c=mul(float4(i.center,1),VP);
    float2 edge=float2(id&1,id>>1)*2-1;
    float2 aperture=float2(CamRight.w,CamUp.w);
    bool outside=any(abs(c.xy)*aperture>c.w*aperture+i.radius*sqrt(1+aperture*aperture));
    float2 clip=c.xy/max(.1,c.w);
    float2 s=i.radius*(1+abs(clip))*1.24/(float2(CamRight.w,CamUp.w)*max(.1,c.w-i.radius));
    float2 finalPos=clamp(clip+s*edge,-1,1);
    o.p=float4((outside||c.w < -i.radius)?float2(-2,-2):finalPos,0,1);
    o.center=float4(i.center,i.radius);o.color=float4(i.rgb,i.glow);
    return o;
}
float4 illuminate(Disc f):SV_Target{
    int3 px=int3(f.p.xy,0);
    float2 uv=f.p.xy*Pixel.xy;
    float z=Depth.Load(px);
    float3 p=posAt(uv,z),delta=f.center.xyz-p;
    float3 l=f.center.xyz-EyeTime.xyz;
    float dist=length(l),r=length(delta),a=r/f.center.w;
    float3 n=normalize(Normal.Load(px).xyz*2-1);
    float3 viewDir=rayAt(uv);
    float diffuse=saturate(.13+.87*dot(n,delta/max(.001,r)));
    float att=pow(saturate(1-a*a),2)/(1+6*a*a);
    float3 albedo=Base.Load(px).rgb;
    float3 rgb=albedo*att*diffuse;
    float dr=length(l-viewDir*min(dot(viewDir,l),length(p-EyeTime.xyz)));
    float scatter=pow(saturate(1-dr/f.center.w),4)/(1+dr*dr*1.2);
    rgb+=scatter*f.color.w;
    return float4(rgb*f.color.rgb*transmittance(dist,f.center.y),0);
}
float3 tap(float2 uv){return Base.SampleLevel(Linear,uv,0).rgb;}
float4 shrink(Screen i):SV_Target{
    float2 s=FilterData.xy*.65;
    float3 c=(tap(i.uv+s)+tap(i.uv-s)+tap(i.uv+float2(s.x,-s.y))+tap(i.uv+float2(-s.x,s.y)))*.25;
    if(FilterData.z==0){
        float br=max(c.x,max(c.y,c.z));
        c*=saturate((br-.51)/max(.01,br));
    }
    return float4(c,1);
}
float4 expand(Screen i):SV_Target{
    float2 a=float2(FilterData.x,0),b=float2(0,FilterData.y);
    float3 c=tap(i.uv)*4+(tap(i.uv+a)+tap(i.uv-a)+tap(i.uv+b)+tap(i.uv-b))*2;
    c+=tap(i.uv+a+b)+tap(i.uv-a+b)+tap(i.uv+a-b)+tap(i.uv-a-b);
    return float4(c*(.85/16),1);
}
float3 tone(float3 x){
    x*=FilterData.w;
    float3 y=saturate((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14));
    return pow(y,1/2.2);
}
float4 finish(Screen i):SV_Target {
    float2 uv=i.uv;
    float2 q=uv-.5;
    float3 c=tap(uv);
    float3 bloom=Glow.SampleLevel(Linear,uv,0).rgb;
    c+=bloom*.294;
    c*=1.035-.79*dot(q,q);
    c*=float3(1.036,.956,1.041);
    float3 outColor=tone(c);
    outColor=lerp(dot(outColor,float3(.23,.67,.1)),outColor,1.11);
    outColor+=.009*(hash(i.p.xy)-.5);
    if(FilterData.z>0.5){
        float4 ink=Normal.SampleLevel(Linear,uv,0);
        return float4(outColor*(1-ink.a)+ink.rgb,1);
    }
    // Scale the complete gameplay HUD while keeping full-resolution text rasterization.
    float panelWidth=.5*min(.94,1.04*Pixel.w/Pixel.z);
    float2 size=float2(panelWidth,panelWidth*(122./1024.)*Pixel.z/Pixel.w);
    float2 panel=(uv-float2(.5,.955))/size+float2(.5,1);
    if(all(panel>=0)&&all(panel<=1)){
        float4 ink=Normal.SampleLevel(Linear,panel,0);
        outColor=lerp(outColor,ink.rgb,ink.a);
    }
    return float4(outColor,1);
}
