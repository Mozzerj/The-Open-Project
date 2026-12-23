#pragma once
namespace top::range {
constexpr auto vertex_source = R"GLSL(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 tint;
layout(location=2) in float material;
uniform vec3 eye;
uniform vec3 forwardDir;
uniform vec3 rightDir;
uniform float aspect;
uniform int mode;
out vec3 world;
out vec3 colour;
out vec3 lightCoord;
flat out int kind;
const vec3 sun=normalize(vec3(-.74,.68,.38));
void main(){
    vec3 up=cross(rightDir,forwardDir);
    if(mode==2){
        vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
        world=forwardDir+.62*(p.x*aspect*rightDir+p.y*up);
        gl_Position=vec4(p,.999999,1.);
        return;
    }
    world=position;
    colour=tint;
    kind=int(material);
    vec3 sx=normalize(cross(vec3(0,1,0),sun));
    vec3 sy=cross(sun,sx);
    vec3 clip=vec3(dot(position,sx)/85.,dot(position,sy)/85.,-dot(position,sun)/220.);
    lightCoord=.5+.5*clip;
    if(mode==0){gl_Position=vec4(clip,1.);return;}
    vec3 d=position-eye;
    float depth=dot(d,forwardDir);
    gl_Position=vec4(dot(d,rightDir)/(.62*aspect),dot(d,up)/.62,
                     1.00032*depth-.160026,depth);
}
)GLSL";

constexpr auto fragment_source = R"GLSL(#version 330 core
in vec3 world;
in vec3 colour;
in vec3 lightCoord;
flat in int kind;
uniform vec3 eye;
uniform int mode;
uniform sampler2DShadow shadowMap;
out vec4 outputColour;
const vec3 sun=normalize(vec3(-.74,.68,.38));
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
void main(){
    if(mode==0) return;
    if(mode==2){outputColour=vec4(sky(normalize(world)),1.);return;}
    vec3 n=normalize(cross(dFdx(world),dFdy(world)));
    vec3 view=eye-world;
    if(dot(n,view)<0.) n=-n;
    float dist=length(view);
    vec3 albedo=colour;
    vec2 p=world.xz;
    // Fade detail that is finer than a screen pixel at shallow view angles.
    float footprint=max(length(dFdx(p)),length(dFdy(p)));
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
    float lit=visibility(n,nd);
    vec3 ambient=vec3(.52,.58,.65)*(.85+.15*n.y);
    vec3 c=albedo*(ambient+vec3(.74,.65,.49)*lit*nd);
    if(kind==4) c=mix(colour,sky(reflect(-normalize(view),n)),.39);
    c+=.026*(hash(floor(world.xz*100.+world.y*30.))-.5)*exp(-dist*.08)*(1.-smoothstep(.004,.012,footprint));
    float fog=1.-exp(-dist*(kind==6?.0049:.0031));
    outputColour=vec4(mix(c,haze,fog),1.);
}
)GLSL";
} // namespace top::range
