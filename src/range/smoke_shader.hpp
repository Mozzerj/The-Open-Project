// renderer.hpp uses this file to supply the smoke rendering pass.
// It uses embedded GLSL strings for the shared shader build.
#pragma once
namespace top::range {
// The interpolated world vector is a ray with unit forward component.
// Integrate scattering and extinction only between the eye and opaque depth.
constexpr auto smoke_source=R"GLSL(
uniform sampler3D medium;
uniform sampler3D curlField;
uniform vec3 volumeMin;
uniform vec3 volumeSize;
uniform vec3 flow;

vec4 plume(){
    if(lens.z>0. && length(gl_FragCoord.xy-lens.xy)>lens.z) discard;
    float depth=texelFetch(opaqueDepth,ivec2(gl_FragCoord.xy),0).r;
    float rayLength=length(passCoord);
    vec3 dir=passCoord/rayLength;
    vec3 inv=mix(vec3(1.),sign(dir),greaterThan(abs(dir),vec3(0.)))/max(abs(dir),vec3(.000001));
    vec3 a=(volumeMin-eye)*inv,b=(volumeMin+volumeSize-eye)*inv;
    vec3 nearSide=min(a,b),farSide=max(a,b);
    float start=max(.08*rayLength,max(max(nearSide.x,nearSide.y),nearSide.z));
    float stop=min(.080013*rayLength/(1.00016-depth),min(min(farSide.x,farSide.y),farSide.z));
    if(stop<=start) discard;

    float ds=max(.125,(stop-start)/40.);
    float d=start+ds*(.2+.6*hash(gl_FragCoord.xy));
    vec3 invSize=1./volumeSize;
    vec3 lightStep=sun*invSize;
    vec3 scatter=vec3(0.);
    float transmission=1.;
    for(int i=0;i<40;++i,d+=ds){
        if(d>=stop || transmission<.012) break;
        vec3 p=eye+dir*d;
        vec3 uv=(p-volumeMin)*invSize;
        vec3 base=textureLod(medium,uv,0.).rgb;
        if(dot(base,vec3(1.))<.003) continue;

        // World-space turbulence moves with the breeze, independent of view.
        vec3 q=(p-flow)/32.;
        vec4 curl=textureLod(curlField,q*.87,0.)-.5;
        vec4 fine=textureLod(curlField,q*4.8+curl.xyz*.08,0.)-.5;
        vec3 displaced=uv+(1.54*curl.xyz+.49*fine.xyz)*invSize;
        vec3 parcel=textureLod(medium,displaced,0.).rgb;
        float detail=textureLod(curlField,q*13.+fine.xyz*.14,0.).r-.5;
        float eddies=max(0.,1.+3.2*curl.w+1.75*fine.w+.92*detail);
        vec3 weights=smoothstep(.003,.05,dot(base,vec3(1.)))*parcel*vec3(.91,.76,1.6);
        float density=dot(weights,vec3(1.));
        if(density<.003) continue;
        // Two samples into the sun estimate how much of the column
        // shields this point. Dense cores receive only ambient skylight.
        vec3 cover=textureLod(medium,displaced+lightStep*.46,0.).rgb
                  +textureLod(medium,displaced+lightStep*1.37,0.).rgb;
        float direct=exp(-.67*dot(cover,vec3(1.))-.39*density*eddies);
        vec3 albedo=(vec3(.60,.59,.565)*weights.x+vec3(.87,.78,.64)*weights.y+
                     vec3(.52,.395,.265)*weights.z)/density;
        vec3 lit=albedo*(indirect(vec3(0.,.5,0.))*.7+sunlight()*direct);
        for(int j=0;j<lightCount;++j){
            vec3 delta=ignition[j].xyz-p;
            lit+=vec3(1.4,.72,.29)*ignition[j].w/(1.+dot(delta,delta));
        }
        float opacity=1.-exp(-density*eddies*min(ds,stop-d+.5*ds));
        scatter+=transmission*opacity*lit;
        transmission*=1.-opacity;
    }
    return vec4(scatter,1.-transmission);
}
)GLSL";
} // namespace top::range
