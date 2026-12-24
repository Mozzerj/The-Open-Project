#pragma once
namespace top::range {
constexpr auto vertex_source = R"GLSL(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 tint;
layout(location=2) in float material;
layout(location=3) in vec3 pattern;
out vec3 cloth;
out vec2 groundUV;
uniform bool gridRange;
uniform vec3 eye;
layout(location=4) in vec3 centre;
layout(location=5) in vec3 variation;
layout(location=6) in vec3 velocity;
layout(location=7) in vec3 extent;
layout(location=8) in vec3 style;
flat out vec2 particleInfo;
uniform vec3 anchor;
uniform vec3 scroll;
uniform vec3 lens;
uniform vec3 forwardDir;
uniform vec3 rightDir;
uniform float aspect;
uniform float halfFovTan;
uniform vec3 deviation;
uniform int mode;
uniform vec3 pose;
uniform float lowReady;
uniform float muzzleFlash;
uniform float muzzleDepth;
out vec3 world;
out vec3 colour;
out vec3 lightCoord;
flat out int kind;
const vec3 sun=normalize(vec3(-.74,.68,.38));
void main(){
    vec3 up=cross(rightDir,forwardDir);
    if(mode==14){
        float unit=min(lens.x/800.,lens.y/450.);
        vec3 d=position-vec3(0,.9,0);
        world=vec3(dot(d.xz,anchor.xy*vec2(1,-1)),d.y,dot(d.xz,anchor.yx));
        colour=tint;
        kind=int(material);
        cloth=pattern;
        gl_Position=vec4((vec2(scroll.x,0.)+world.xy*scroll.y)*unit/lens.xy,-world.z,1.);
        return;
    }
    if(mode==12 || mode==13){
        vec3 d=anchor-eye;
        float depth=dot(d,forwardDir);
        vec2 centre=vec2(dot(d,rightDir)/aspect,dot(d,up))/(max(depth,.001)*halfFovTan);
        if(mode==13){
            centre=anchor.xy*vec2(1.,-1.)*min(lens.x/800.,lens.y/450.)/lens.xy;
            depth=1.;
        }
        centre=round(centre*lens.xy)/lens.xy;
        if(depth<=.001 || any(greaterThan(abs(centre),vec2(1.)))){
            gl_Position=vec4(2.,2.,2.,1.);
            return;
        }
        const vec2 corners[6]=vec2[6](vec2(0,1),vec2(1,1),vec2(1,0),
                                     vec2(0,1),vec2(1,0),vec2(0,0));
        float scale=min(lens.x/640.,lens.y/360.);
        float side=(1.-centre.x)*lens.x<340.*scale ? -1. : 1.;
        vec2 offset=mix(vec2(-16.,-47.),vec2(340.,47.),corners[gl_VertexID]);
        world=vec3(offset,side);
        gl_Position=vec4(centre+offset*vec2(side,-1.)*scale/lens.xy,0.,1.);
        return;
    }
    if(mode==6 || mode==7){
        // Six vertices per camera-facing particle, with depth from the scene.
        const vec2 corners[6]=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),
                                     vec2(-1,-1),vec2(1,1),vec2(-1,1));
        vec2 uv=corners[gl_VertexID%6];
        world=vec3(uv,0.);
        vec3 local;
        if(mode==6){
            vec3 d=centre-eye;
            local=vec3(dot(d,rightDir),dot(d,up),dot(d,forwardDir));
            kind=int(style.x);
            vec2 offset=uv*extent.xy;
            if(kind==3 || kind==4 || kind==6){
                vec2 axis=vec2(dot(velocity,rightDir),dot(velocity,up));
                float speed=length(axis);
                axis=speed>.001 ? axis/speed : vec2(0.,1.);
                offset=mat2(axis.y,-axis.x,axis.x,axis.y)*offset;
            }
            local.xy+=offset;
            world.z=extent.z;
            colour=variation;
            particleInfo=style.yz;
        } else {
            local=vec3(.16*deviation.x,-.10,0.)*(1.-pose.x)+vec3(0.,-.07-deviation.y*muzzleDepth,muzzleDepth-pose.y*1.3);
            local.xy+=uv*.129;
        }
        gl_Position=vec4(local.x/(halfFovTan*aspect),local.y/halfFovTan,
                         1.00032*local.z-.160026,local.z);
        return;
    }
    if(mode==4){
        cloth=pattern;
        kind=int(material);
        vec3 local=position;
        world=local;
        colour=tint;
        gl_Position=vec4(local.x/(halfFovTan*aspect),local.y/halfFovTan,
                         1.00032*local.z-.160026,local.z);
        return;
    }
    if(mode>=2 && mode!=9){
        vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
        world=mode==3 ? vec3(p*vec2(aspect,1.)/min(aspect,1.),0.) : forwardDir+halfFovTan*(p.x*aspect*rightDir+p.y*up);
        gl_Position=vec4(p,.999999,1.);
        return;
    }
    cloth=pattern;
    world=position;
    colour=tint;
    kind=int(material);
    // Project mobile geometry onto the receiving surface.
    if(mode==9){
        if(kind==14 || kind==15){gl_Position=vec4(2.,2.,2.,1.);return;}
        world-=sun*(position.y/sun.y);
        world.y=.006;
        kind=gridRange ? 16 : 1;
    }
    groundUV=world.xz;
    vec3 sx=normalize(cross(vec3(0,1,0),sun));
    vec3 sy=cross(sun,sx);
    vec3 clip=vec3(dot(position,sx)/85.,dot(position,sy)/85.,-dot(position,sun)/220.);
    lightCoord=.5+.5*clip;
    if(mode==0){gl_Position=vec4(clip,1.);return;}
    vec3 d=world-eye;
    float depth=dot(d,forwardDir);
    gl_Position=vec4(dot(d,rightDir)/(halfFovTan*aspect),dot(d,up)/halfFovTan,
                     1.00032*depth-.160026,depth);
}
)GLSL";

constexpr auto fragment_source = R"GLSL(#version 330 core
in vec3 world;
in vec3 colour;
in vec3 lightCoord;
flat in int kind;
flat in vec2 particleInfo;
in vec3 cloth;
in vec2 groundUV;
uniform vec3 eye;
uniform int mode;
uniform vec3 pose;
uniform float lowReady;
uniform float muzzleFlash;
uniform sampler2DShadow shadowMap;
out vec4 outputColour;
const vec3 sun=normalize(vec3(-.74,.68,.38));
uniform bool gridRange;
const vec3 haze=vec3(.79,.83,.82);
float hash(vec2 v){
    vec3 p=fract(v.xyx*.1031);
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float noise(vec2 p){
    vec2 a=floor(p),f=fract(p); f=f*f*(3.-2.*f);
    return mix(mix(hash(a),hash(a+vec2(1,0)),f.x),
               mix(hash(a+vec2(0,1)),hash(a+vec2(1,1)),f.x),f.y);
}
vec3 sky(vec3 r){
    if(gridRange) return mix(haze,vec3(.26,.37,.47),smoothstep(-.06,.66,r.y));
    vec3 base=mix(haze,vec3(.19,.43,.65),pow(clamp(r.y*1.45,0.,1.),.6));
    vec2 uv=r.xz/max(.055,r.y)*vec2(1.5,2.8);
    float c=noise(uv)*.54+noise(uv*2.7)*.23+noise(uv*6.)*.13+noise(uv*16.)*.07+noise(uv*39.)*.03;
    base=mix(base,vec3(1.,.97,.90),smoothstep(.43,.78,c)*smoothstep(.04,.22,r.y)*.86);
    float l=max(0.,dot(r,sun));
    return base+vec3(1.,.86,.65)*(.27*pow(l,12.)+.58*pow(l,450.)+smoothstep(.9997,.9999,l));
}
float visibility(vec3 normal,float incidence){
    float edge=max(abs(lightCoord.x-.5),abs(lightCoord.y-.5));
    if(edge>=.499) return 1.;
    // Evaluate each filter tap at the receiver's depth on the light plane.
    // The 85/220 ratio follows the orthographic extents in the vertex shader.
    vec3 sx=normalize(cross(vec3(0,1,0),sun));
    vec3 sy=cross(sun,sx);
    vec2 slope=vec2(dot(normal,sx),dot(normal,sy))*(85./220.)/max(incidence,.12);
    vec2 texel=1./vec2(textureSize(shadowMap,0));
    // Cover the remaining one-texel footprint of hardware linear filtering.
    float bias=dot(abs(slope),texel)+.000012;
    float v=0.;
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++){
        vec2 offset=vec2(i,j)*texel;
        v+=texture(shadowMap,lightCoord+vec3(offset,dot(slope,offset)-bias));
    }
    return mix(v/9.,1.,smoothstep(.44,.499,edge));
}
// Each hex digit is a row of four pixels. 0-9, A Z R G N - M and degree.
uniform vec3 instrument;
uniform vec3 status;
uniform int hitCount;
uniform vec3 hits[80];
uniform sampler2D sheet;
uniform sampler2D opaqueDepth;
uniform sampler2D turbulence;
vec2 eddy(vec2 p){
    vec2 f=fract(p);
    return textureLod(turbulence,(floor(p)+f*f*(3.-2.*f)+.5)/128.,0.).rg;
}
uniform int lightCount;
uniform vec4 ignition[4];
uniform vec3 scroll;
uniform vec4 injuries[6];
uniform vec3 deviation;
uniform float halfFovTan;
uniform vec3 lens; // centre in pixels, radius zero for a full viewport
bool glyph(vec2 p,int id){
    const int font[18]=int[18](0x699996, 0x262227, 0x69124f, 0xe1611e, 0x99f111, 0xf8e11e, 0x68e996, 0xf11244, 0x696996, 0x699716, 0x699f99, 0xf1248f, 0xe99ea9, 0xf88b97, 0x9ddbb9, 0x000f00, 0x9ff999, 0x4a4000);
    ivec2 cell=ivec2(floor(p));
    int bit=23-cell.y*4-cell.x;
    return cell.x>=0 && cell.x<4 && cell.y>=0 && cell.y<6 &&
           ((font[id] >> clamp(bit,0,23)) & 1)!=0;
}
bool digits(vec2 p,int value){
    if(p.x<0. || p.x>=15.) return false;
    int i=int(p.x/5.);
    int n=value<0 ? 15 : (value/(i==0 ? 100 : i==1 ? 10 : 1))%10;
    return glyph(p-vec2(i*5,0),n);
}
vec3 optics(vec2 p){
    float r=length(p);
    if(r>.96) return vec3(.014,.018,.019);
    if(r>.945) return vec3(.09,.105,.1);
    vec2 label=vec2(p.x,-p.y-.64)/.008+vec2(38,3);
    if(abs(p.y+.64)<.053 && abs(p.x)<.319){
        int metres=instrument.y<0. ? -1 : int(round(instrument.y));
        bool lit=glyph(label,10) || glyph(label-vec2(5,0),11) ||
            digits(label-vec2(12,0),int(instrument.x)) || glyph(label-vec2(27,0),17) ||
            glyph(label-vec2(36,0),12) || glyph(label-vec2(41,0),14) ||
            glyph(label-vec2(46,0),13) || digits(label-vec2(53,0),metres) ||
            glyph(label-vec2(70,0),16);
        return lit ? vec3(1.,.65,.23) : vec3(.034,.046,.042);
    }
    // Keep the centre open. Tick spacing is fixed relative to the lens.
    vec2 a=abs(p);
    float d=max(a.x,a.y), b=min(a.x,a.y);
    float line=max(.0016,1.35/instrument.z);
    if(d>.013 && d<.282 && b<line) return vec3(.045);
    if(d>.02 && d<.28 && abs(mod(d+.025,.05)-.025)<line &&
       b<(abs(mod(d+.05,.1)-.05)<.01 ? .021 : .011)) return vec3(.045);
    if(abs(r-.008)<line) return vec3(1.,.53,.12);
    discard;
    return vec3(0.);
}
vec3 surfaceColour(){
    if(kind!=10 && kind!=11) return colour;
    vec2 uv=(cloth.xy+cloth.z*vec2(.69,-.72))*vec2(13.,19.);
    float patch=.62*noise(uv)+.26*noise(uv*3.4)+.12*noise(uv*9.);
    float blur=clamp(length(fwidth(uv))*.27,.016,.23);
    vec3 paint=mix(vec3(.24,.235,.17),vec3(.385,.41,.28),smoothstep(.36-blur,.36+blur,patch));
    paint=mix(paint,vec3(.51,.46,.335),smoothstep(.56-blur,.56+blur,patch));
    paint=mix(paint,vec3(.62,.575,.44),smoothstep(.69-blur,.69+blur,patch));
    if(kind==11) paint=paint*vec3(1.04,.96,.89)+vec3(.018,.012,.008);
    // Cloth grain follows the local section, fading before it aliases.
    float span=length(fwidth(uv));
    float thread=noise(uv*8.)-.5;
    float fold=noise(uv*vec2(.63,1.8))-.5;
    paint*=.94+.23*fold+.20*thread*(1.-smoothstep(.035,.13,span));
    return mix(paint,colour,smoothstep(.5,1.9,span));
}
vec4 plume();
void main(){
    if(mode==15){ outputColour=vec4(.003,.005,.006,1.); return; }
    if(mode==14){
        vec3 n=normalize(cross(dFdx(world),dFdy(world)));
        float diffuse=max(0.,dot(n,normalize(vec3(-.52,.83,.58))));
        float edge=pow(1.-abs(n.z),3.);
        vec3 paint=surfaceColour()*(.66+.68*diffuse)+vec3(.08,.10,.12)*edge;
        for(int i=0;i<6;++i) if(injuries[i].w>0. && abs(world.z-injuries[i].z)<injuries[i].w){
            float r=length(world.xy-injuries[i].xy);
            float mark=1.-smoothstep(.022,.096,r);
            paint=mix(paint,vec3(.84,.29,.16),mark*.68);
            paint+=vec3(.42,.23,.11)*(1.-smoothstep(.001,.006,abs(r-.046)));
        }
        outputColour=vec4(paint,1.);
        return;
    }
    if(mode==12 || mode==13){
        vec2 p=world.xy;
        vec3 paper=vec3(.96,.97,.93),ink=vec3(.044,.06,.067);
        if(p.x<24.){
            float r=length(p);
            if(r>12.5){
                if(abs(p.y)>.65 || p.x<0.) discard;
                outputColour=vec4(paper,.75);
                return;
            }
            vec2 a=abs(p);
            float mark=min(max(a.x-1.5,a.y-6.),max(a.x-6.,a.y-1.5));
            if(scroll.z>.5){
                float bag=abs(max(a.x-6.,abs(p.y-1.)-4.))-.7;
                float grip=abs(max(a.x-2.5,abs(p.y+4.)-1.7))-.65;
                mark=min(bag,min(grip,max(a.x-5.5,abs(p.y)-.6)));
            }
            float white=1.-smoothstep(-.4,.55,min(mark,abs(r-10.6)-.55));
            outputColour=vec4(mix(ink,paper,white),(.82+.18*white)*(1.-smoothstep(11.5,12.5,r)));
            return;
        }
        // The selected key stays fixed. Translate labels by one slot,
        // scaling and fading them as they approach the adjacent rows.
        float slide=scroll.x*scroll.x*sign(scroll.x);
        float slot=round(p.y/29.-slide);
        float row=slot+2.;
        if(row<0. || row>4.) discard;
        float offset=slot+slide;
        float distanceFromCentre=abs(offset);
        float fade=1.-smoothstep(1.,1.55,distanceFromCentre);
        if(fade<=0.) discard;
        float emphasis=1.-smoothstep(0.,1.,distanceFromCentre);
        float size=mix(.8,1.,emphasis);
        float width=round(texelFetch(sheet,ivec2(319,int(row)*32),0).r*510.);
        if(width<1.) discard;
        float right=88.+size*width;
        float x=world.z>0. ? p.x : right+24.-p.x;
        float y=(p.y-offset*29.)/size;
        if(abs(y)>14. || x>right || x<mix(88.,24.,emphasis)) discard;
        vec2 uv=x<88. ? vec2(x-29.,176.+y) : vec2((x-88.)/size,32.*row+16.+y);
        float label=texture(sheet,uv/vec2(320.,192.)).a;
        if(scroll.y>=0. && y>12. && x<=mix(24.,right,scroll.y)) label=1.;
        float opacity=mode==13 ? mix(.88,.98,emphasis) : mix(.60,.91,emphasis)*(.8+.2*label);
        vec3 textColour=mode==13 ? paper*mix(.77,1.,emphasis) : paper;
        outputColour=vec4(mix(ink,textColour,label),fade*opacity);
        return;
    }
    if(mode==11){
        vec2 uv=(gl_FragCoord.xy-lens.xy)*vec2(1.,-1.)/min(lens.x/800.,lens.y/450.);
        uv=uv/vec2(1600.,900.)+.5;
        outputColour=any(lessThan(uv,vec2(0.))) || any(greaterThan(uv,vec2(1.))) ?
            vec4(.024,.039,.051,.33) : texture(sheet,uv);
        return;
    }
    if(mode==10){ outputColour=plume(); return; }
    if(mode==0) return;
    if(mode==8){
        vec2 uv=(gl_FragCoord.xy-lens.xy)/min(lens.x*.92,lens.y*1.8);
        uv=uv*vec2(.5,-1.)+.5;
        if(any(lessThan(uv,vec2(0))) || any(greaterThan(uv,vec2(1)))) discard;
        outputColour=vec4(texture(sheet,uv).rgb,1.);
        return;
    }
    if(mode==6){
        if(lens.z>0. && length(gl_FragCoord.xy-lens.xy)>lens.z) discard;
        vec2 uv=world.xy;
        float r=length(uv);
        if(r>1.) discard;
        float age=particleInfo.x;
        if(kind==4 || kind==6 || kind==7){
            vec3 tint=kind==6 ? mix(vec3(1.,.85,.54),vec3(.79,.32,.075),age*4.) : vec3(.19,.155,.114);
            outputColour=vec4(tint,world.z*(1.-smoothstep(.49,1.,r)));
            return;
        }
        if(particleInfo.y>.5){
            // Reconstruct the separation in metres from the projection
            // used for this view. Fade through cover edges and terrain.
            float depth=texelFetch(opaqueDepth,ivec2(gl_FragCoord.xy),0).r;
            float gap=.080013/(1.00016-depth)-1./gl_FragCoord.w;
            float fade=smoothstep(0.,.18,gap);
            vec2 q=uv*1.85+colour.xy*58.-vec2(.17,.47)*age;
            vec2 curl=eddy(q*1.7+age*.24);
            q+=curl*.79;
            float n=.47*eddy(q).x+.28*eddy(q*2.43).y+.16*eddy(q*5.4).x+.09*eddy(q*12.).y;
            float body=1.-r+(n-.49)*1.46;
            float density=smoothstep(.035,.88,body)*(1.-smoothstep(.69,1.,r));
            float scatter=.46+.31*uv.y-.22*uv.x+.88*(n-.5)+.23*(curl.x-.5);
            float light=clamp(scatter+.21*colour.z-.13*density,0.,1.);
            vec3 tint;
            if(kind==5){
                float hot=clamp(1.32-8.2*age+(n-.5)*1.75-.54*r,0.,1.);
                tint=mix(vec3(.28,.18,.10),vec3(1.,.67,.27),smoothstep(.12,.51,hot));
                tint=mix(tint,vec3(1.,.99,.91),smoothstep(.52,.91,hot));
            } else {
                tint=mix(vec3(.105,.082,.062),vec3(.54,.45,.345),light);
                tint+=vec3(.84,.49,.21)*exp(-age*25.);
            }
            outputColour=vec4(tint,world.z*density*fade);
            return;
        }
        // Ordinary dirt impacts retain their lighter single-layer shader.
        vec2 q=uv*2.2+colour.xy*51.-vec2(.17,.68)*age;
        float n=.47*noise(q)+.29*noise(q*2.57)+.16*noise(q*5.3)+.08*noise(q*11.);
        float density=smoothstep(.025,.78,1.-r+(n-.53)*1.38)*(1.-smoothstep(.76,1.,r));
        float lit=clamp(.42+.36*uv.y-.19*uv.x+.84*(n-.5)+.18*colour.z,0.,1.);
        vec3 tint=mix(vec3(.33,.27,.20),vec3(.87,.80,.66),lit);
        outputColour=vec4(tint,world.z*density);
        return;
    }
    if(mode==7){
        float angle=atan(world.y,world.x);
        float r=length(world.xy);
        float taper=.42+.32*pow(abs(sin(3.*angle+muzzleFlash)),6.)+.14*noise(world.xy*7.);
        float glow=(1.-smoothstep(.02,taper,r))*muzzleFlash;
        outputColour=vec4(1.,.44+.54*glow,.08+.58*glow,glow);
        return;
    }
    if(mode==4){
        vec3 n=normalize(cross(dFdx(world),dFdy(world)));
        float lighting=.57+.65*abs(dot(n,normalize(vec3(-.42,.9,.25))));
        float grain=hash(floor((world.xy+world.z)*1150.));
        vec3 bounce=muzzleFlash*vec3(.52,.24,.06)*smoothstep(.14,.64,world.z);
        vec3 paint=surfaceColour();
        outputColour=vec4(paint*lighting*(.95+.1*grain)+bounce,1.);
        return;
    }
    if(mode==5){
        vec2 d=gl_FragCoord.xy-lens.xy;
        float unit=max(1.,min(lens.x,lens.y)/180.);
        vec2 sight=d+vec2(0.,deviation.y*lens.y/halfFovTan);
        if(status.z>.5 && lowReady==0. && pose.x>.97 && length(sight)<1.35*unit){
            outputColour=vec4(1.,.13,.045,1.);
            return;
        }
        vec2 p=vec2(d.x-lens.x+unit*52.,lens.y-d.y-unit*13.)/unit;
        if(p.x< -3. || p.x>41. || p.y< -3. || p.y>9.) discard;
        bool lit=digits(p,int(status.x)) || digits(p-vec2(23,0),int(status.y));
        if(abs(p.x-18.)<.6 && p.y>=0. && p.y<6.) lit=true;
        vec3 ink=lowReady>0. || pose.z>.01 || status.x==0. ? vec3(1.,.55,.15) : vec3(.9,.93,.81);
        outputColour=vec4(lit ? ink : vec3(.045,.055,.05),1.);
        return;
    }
    if(lens.z>0.){
        vec2 uv=(gl_FragCoord.xy-lens.xy)/lens.z;
        float radius=length(uv);
        if(mode==3){
            if(radius>1.075) discard;
            if(radius>1.04) outputColour=vec4(.11,.12,.11,1.);
            else outputColour=vec4(optics(uv),1.);
            return;
        }
        if(radius>1.) discard;
    } else if(mode==3){outputColour=vec4(optics(world.xy),1.);return;}
    if(mode==2){outputColour=vec4(sky(normalize(world)),1.);return;}
    vec3 n=normalize(cross(dFdx(world),dFdy(world)));
    vec3 view=eye-world;
    if(dot(n,view)<0.) n=-n;
    float dist=length(view);
    if(kind==15){outputColour=vec4(colour,1.);return;}
    vec3 albedo=surfaceColour();
    vec2 p=kind==16 ? groundUV : world.xz;
    if(kind==18) albedo=vec3(.74,.59,.32);
    // Fade detail that is finer than a screen pixel at shallow view angles.
    float footprint=max(length(dFdx(p)),length(dFdy(p)));
    if(kind==16){
        // Filter each axis independently to avoid moire at shallow angles.
        vec2 px=max(sqrt(dFdx(p)*dFdx(p)+dFdy(p)*dFdy(p)),vec2(.0001));
        vec2 minor=abs(fract(p+.5)-.5);
        vec2 major=abs(fract(p/5.+.5)-.5)*5.;
        vec2 fine=(1.-smoothstep(vec2(.006),.006+px,minor))*(1.-smoothstep(.025,.16,px));
        vec2 bold=(1.-smoothstep(vec2(.016),.016+px,major))*(1.-smoothstep(.08,.55,px));
        // Identical material for the floor and projected contact shadows.
        float grain=.013*(noise(p*2.)-.5)*(1.-smoothstep(.05,.24,footprint));
        float lines=.026*max(fine.x,fine.y)+.056*max(bold.x,bold.y);
        albedo=vec3(.426,.465,.503)+grain+lines*(1.-smoothstep(9.,42.,dist));
        if(abs(p.x)<3. && p.y>=46. && p.y<80.)
            albedo=(p.y<64. ? vec3(.44,.36,.27) : vec3(.27,.31,.34))+grain*3.;
    }
    if(kind==1){
        float grass=noise(p*.23)*.5+noise(p*1.2)*.3+mix(noise(p*8.),.5,smoothstep(.05,.14,footprint))*.2;
        vec3 soil=mix(vec3(.34,.40,.21),vec3(.68,.61,.37),grass);
        vec3 gravel=vec3(.59,.55,.47)*(.82+.28*noise(p*2.));
        float pad=1.-smoothstep(25.,36.,length(p)+noise(p)*1.5);
        albedo=mix(soil,gravel,max(pad,1.-smoothstep(3.7,6.,abs(p.x))));
        float x=abs(p.x);
        vec3 asphalt=vec3(.29,.305,.31)*(.87+.17*noise(p*.8)+.10*mix(noise(p*16.),.5,smoothstep(.02,.07,footprint)));
        asphalt*=1.-.04*(1.-smoothstep(0.,.4,abs(abs(x-1.65)-.72)));
        float edge=1.-smoothstep(.045,.065,abs(x-3.22));
        float stripe=(1.-smoothstep(.052,.068,x))*step(2.,mod(p.y,5.));
        asphalt=mix(asphalt,vec3(.96,.78,.44),max(edge,stripe)*(.53+.45*mix(noise(p*19.),.5,smoothstep(.02,.06,footprint))));
        albedo=mix(albedo,asphalt,1.-smoothstep(3.52,3.66,x+noise(p*3.)*.09));
    }
    if(kind==2){
        albedo*=.9+.12*noise(vec2(world.x+world.z,world.y)*vec2(8,1.1));
        albedo*=.77+.23*smoothstep(0.,.5,world.y);
    }
    if(kind==3 && fract((world.x-world.y)*2.3)<.5) albedo=vec3(.13,.14,.12);
    if(kind==6) albedo=mix(colour,vec3(.99,1.,1.),smoothstep(35.,49.,world.y+noise(p*.15)*12.)*smoothstep(.15,.75,n.y));
    float nd=max(0.,dot(n,sun));
    float lit=mode==9 ? 0. : visibility(n,nd);
    vec3 ambient=vec3(.52,.58,.65)*(.85+.15*n.y);
    if(gridRange) ambient=vec3(.62,.635,.65)*(.92+.08*max(0.,n.y));
    vec3 c=albedo*(ambient+vec3(.74,.65,.49)*lit*nd);
    // Approximate spill from the six overhead fixtures in each shed.
    vec3 local=world-(world.x<0. ? vec3(-14.,0.,-12.) : vec3(19.,0.,-9.));
    if(!gridRange && abs(local.x)<6.4 && abs(local.z)<6. && world.y<5.){
        vec3 lamp=vec3(sign(local.x)*3.1,4.78,round(local.z/4.)*4.)-local;
        float falloff=max(0.,dot(n,lamp))*inversesqrt(.01+dot(lamp,lamp));
        if(abs(local.z+4.)<1.8 && world.y<2.5) falloff*=.15;
        c+=albedo*vec3(.65,.63,.53)*falloff/(1.+.055*dot(lamp,lamp));
    }
    if(kind==8){
        float r=length(vec2(abs(world.x)-3.1,world.y-1.56));
        c*=r<.095 ? vec3(1.,.23,.05) : r<.22 || (r>.32 && r<.36) ? vec3(.21) : vec3(1.);
        float nearest=1.;
        for(int i=0;i<hitCount;++i) nearest=min(nearest,length(world-hits[i]));
        if(nearest<.019) c=nearest<.012 ? vec3(.045) : vec3(.77,.71,.59);
    }
    if(kind==12){
        vec2 uv=abs(world.xy-vec2(8.5,1.57));
        if(abs(uv.x-uv.y)<.115 || max(uv.x,uv.y)>.66) c=vec3(.99,.72,.16);
    }
    if(kind==7) c=vec3(1.,.99,.91);
    if(kind==4) c=mix(colour,sky(reflect(-normalize(view),n)),.39);
    c+=.026*(hash(floor(world.xz*100.+world.y*30.))-.5)*exp(-dist*.08)*(1.-smoothstep(.004,.012,footprint));
    for(int i=0;i<lightCount;++i){
        vec3 delta=ignition[i].xyz-world;
        float squared=max(.001,dot(delta,delta));
        float exposure=ignition[i].w*max(0.,dot(n,delta)*inversesqrt(squared))/(1.+.115*squared);
        c+=vec3(2.9,1.65,.69)*exposure;
    }
    float fog=1.-exp(-dist*(kind==6?.0049:.0031));
    outputColour=vec4(mix(c,haze,fog),1.);
}
)GLSL";
} // namespace top::range
