// The GL and Vulkan fragment programs append this after smoke_shader.hpp.
// All distances are in metres. Premultiplied in-scattering and opacity
// compose over opaque HDR before the local plume and sprite passes.
#pragma once
namespace top::range {
constexpr auto volume_source=R"GLSL(
uniform sampler3D medium;
vec3 airRay(vec2 pixel){
    vec2 p=(pixel-lens.xy)*(halfFovTan/lens.y);
    return forwardDir+rightDir*p.x+cross(rightDir,forwardDir)*p.y;
}
float falloffMean(float a,float b){
    float d=abs(a-b);
    return exp(min(8.,-min(a,b)))*(d<.001 ? 1.-.5*d : (1.-exp(-d))/d);
}
float airDepth(float altitude,float metres){
    float height=falloffMean(eye.y*airProfile.z,altitude*airProfile.z);
    float clear=airProfile.x*mix(height,1.,airProfile.y);
    vec4 mist=volumeData[2];
    vec2 h=(vec2(eye.y,altitude)-mist.x)*mist.y;
    float d=abs(h.x-h.y);
    float avg=h.x*h.y>=0. || d<.001 ? falloffMean(abs(h.x),abs(h.y)) :
              (2.-exp(-abs(h.x))-exp(-abs(h.y)))/d;
    return metres*(clear+mist.z*avg);
}
// A small camera-aligned 3D grid, packed in twelve vertical strips for
// GL 3.3. Local lights and near shadow tests are paid once per cell.
vec4 fogCell(){
    vec2 cells=ceil(lens.xy/12.);
    float layer=floor(gl_FragCoord.y/cells.y);
    vec2 uv=vec2(gl_FragCoord.x,gl_FragCoord.y-layer*cells.y)/cells;
    float radius=96.*pow((layer+.5)/12.,2.);
    vec3 p=eye+normalize(airRay(uv*lens.xy*2.))*radius;
    float sunVis=1.;
    if(shadowDirection().y>0. && (nightCaster.y>0. || keyDirection().y<.35)){
        // Moonlight renders only the near cascade. Fade at its edge so fog
        // cannot sample far shadows left behind by the sun or a flare.
        int cascade=lunarShadows() ? 0 : 1;
        vec3 coord=projectSun(p,cascade);
        sunVis=mix(texture(shadowMap,vec4(coord.xy,float(cascade),coord.z-.00004)),1.,border(coord));
    }
    vec3 local=vec3(0.);
    for(int i=0;i<lightCount;++i){
        vec3 delta=ignition[i].xyz-p;
        float d2=dot(delta,delta);
        float edge=max(0.,1.-d2*lightTint[i].w);
        local+=lightTint[i].rgb*(ignition[i].w*edge*edge/(1.+d2))*
               (i==0 && nightCaster.y>0. ? sunVis : 1.);
    }
    for(int j=0;j<lampCount;++j){
        vec4 left=lampData[3*j],right=lampData[3*j+1],axis=lampData[3*j+2];
        vec3 delta=p-.5*(left.xyz+right.xyz);
        float d2=dot(delta,delta);
        if(d2>2916. || dot(delta,axis.xyz)<=0.) continue;
        float mu=dot(delta,axis.xyz)*inversesqrt(.001+d2);
        local+=vec3(1.,.91,.75)*(left.w*smoothstep(right.w,axis.w,mu)/(9.+d2));
    }
    return vec4(local,nightCaster.y>0. ? 1. : sunVis);
}
vec3 fogLight(vec3 d,float dist,vec2 pixel){
    float mu=clamp(dot(d,keyDirection()),-1.,1.);
    vec3 air=horizon();
    float nearDistance=min(dist,96.);
    vec4 light=vec4(0.);
    if(lightCount>0 || lampCount>0 || (keyDirection().y>0. && keyDirection().y<.35)){
        vec2 size=ceil(lens.xy/12.);
        vec2 uv=clamp(pixel/(2.*lens.xy),.5/size,1.-.5/size);
        // Integrate in squared distance for additional resolution nearby.
        for(int i=0;i<12;++i){
            float a=float(i)/12.,b=float(i+1)/12.;
            float w=min(nearDistance,96.*b*b)-96.*a*a;
            if(w<=0.) break;
            light+=textureLod(sheet,vec2(uv.x,(uv.y+float(i))/12.),0.)*w;
        }
    }
    else light.a=nearDistance;
    float shaft=(light.a+dist-nearDistance)/max(.001,dist);
    return air+keyLight()*(.019*phase(mu)*shaft)+light.rgb*(.62/max(.001,dist));
}
// The density tile repeats in x/z. Both ends of its vertical axis hold
// clear air. Sample centres and step counts match Atmosphere::cloudDepth.
vec3 cloudCoord(vec3 p){
    vec4 deck=volumeData[0];
    float h=clamp((p.y-deck.x)/deck.y,0.,1.);
    return vec3(p.xz*deck.z-volumeData[1].xy,(h*31.+.5)/32.);
}
vec4 cloudRay(vec3 d,float distanceToSurface){
    vec4 deck=volumeData[0],motion=volumeData[1];
    float a=0.,b=min(distanceToSurface,motion.z);
    if(deck.w<=0.) return vec4(0.);
    if(abs(d.y)<1.e-7){
        if(eye.y<=deck.x || eye.y>=deck.x+deck.y) return vec4(0.);
    } else {
        vec2 interval=(deck.x+vec2(0.,deck.y)-eye.y)/d.y;
        a=max(0.,min(interval.x,interval.y));
        b=min(b,max(interval.x,interval.y));
    }
    if(b<=a) return vec4(0.);
    int count=int(clamp(ceil((b-a)*32./deck.y),1.,motion.w));
    float stepLength=(b-a)/float(count);
    vec3 origin=cloudCoord(eye+d*(a+.5*stepLength));
    vec3 advance=d.xzy*vec3(deck.zz,31./(32.*deck.y))*stepLength;
    float optical=stepLength*deck.w*volumeData[3].z;
    float through=1.,lit=0.,height=0.;
    for(int i=0;i<count;++i){
        vec3 uv=origin+advance*float(i);
        vec3 fog=textureLod(medium,uv,0.).rgb;
        if(fog.r<=0.) continue;
        float remain=exp(-fog.r*optical);
        float weight=through*(1.-remain);
        // Finer turbulent shadows perturb radiance only. No extra lookup
        // on empty samples and no holes in the authoritative column.
        float grain=fog.b;
        if(volumeData[3].y>0.) grain+=textureLod(medium,uv*vec3(6.,6.,2.3),0.).b-.5;
        lit+=weight*fog.g*max(.12,1.+(grain-.5)*volumeData[3].y);
        height+=weight*uv.z;
        through*=remain;
        if(through<.002) break;
    }
    float alpha=1.-through;
    if(alpha<=0.) return vec4(0.);
    float mu=clamp(dot(keyDirection(),d),-1.,1.);
    // A broad skylight return plus cached attenuation from the cloud top
    // approximates multiple scattering without a second march per sample.
    float diffuse=volumeData[3].x;
    vec3 skyFill=horizon()*(alpha*(.19+.28*diffuse)+.41*height);
    vec3 sunFill=keyLight()*(lit*(.58+.052*phase(mu))+.15*diffuse*(alpha-lit));
    float aerialT=exp(-airDepth(eye.y+d.y*a,a)*volumeData[3].z);
    return vec4(mix(horizon()*alpha,skyFill+sunFill,aerialT),alpha);
}
// Project to the centre of the deck. The cached integrated column moves
// with the same wind as the cloud, including when a vehicle crosses it.
float cloudShadow(vec3 p){
    vec4 deck=volumeData[0];
    vec3 key=keyDirection();
    if(deck.w<=0. || key.y<=.001 || p.y>=deck.x+deck.y) return 1.;
    float rise=max(0.,deck.x+deck.y*.46-p.y);
    vec3 q=cloudCoord(p+key*(rise/max(.13,key.y)));
    q.z=cloudCoord(p).z;
    vec4 cached=textureLod(medium,q,0.);
    float t=p.y<=deck.x ? cached.a : cached.g;
    return mix(1.,t,volumeData[2].w);
}
vec4 weatherRay(vec2 pixel,float z){
    vec3 ray=airRay(pixel);
    float len=length(ray);
    vec3 d=ray/len;
    float metres=z*len;
    vec4 cloud=cloudRay(d,metres);
    // The sky already contains the clear-air horizon. Use a finite segment
    // for local mist and preserve the solar disc and moon above the layer.
    float dist=z>1000000. ? min(volumeData[1].z,2500.) : metres;
    float haze=1.-exp(-airDepth(eye.y+dist*d.y,dist)*volumeData[3].z);
    if(z>1000000.) haze*=1.-smoothstep(.025,.48,d.y)*.88;
    float uncovered=haze*(1.-cloud.a);
    return vec4(cloud.rgb+uncovered*fogLight(d,dist,pixel),cloud.a+uncovered);
}
// Half resolution samples use a known representative pixel. Reconstruct
// only from matching depths. A thin uncovered silhouette uses its own ray.
vec4 volumePass(){
    if(mode==19) return fogCell();
    ivec2 size=textureSize(opaqueDepth,0);
    ivec2 lo=lens.z>0. ? max(ivec2(0),ivec2(lens.xy-lens.z)-1) : ivec2(0);
    ivec2 hi=size-lo-1;
    if(mode==20){
        ivec2 samplePixel=clamp(ivec2(gl_FragCoord.xy)*2,lo,hi);
        float z=linearDepth(texelFetch(opaqueDepth,samplePixel,0).r);
        // Sky is tagged in the sign of stored alpha. Never reuse a pixel
        // that moved from opaque to sky, even with a stationary camera.
        int history=int(volumeData[3].w);
        if(z>1000000. && history>1){
            ivec2 p=ivec2(gl_FragCoord.xy);
            if(((p.x+p.y)&1)==history-2){
                vec4 old=texelFetch(radiance,p,0);
                if(old.a<0.) return old;
            }
        }
        vec4 result=weatherRay(vec2(samplePixel)+.5,z);
        if(z>1000000.) result.a=-result.a;
        return result;
    }
    if(lens.z>0. && length(gl_FragCoord.xy-lens.xy)>lens.z) discard;
    ivec2 at=ivec2(gl_FragCoord.xy);
    float z=linearDepth(texelFetch(opaqueDepth,at,0).r);
    ivec2 tap=at/2;
    vec2 frac=vec2(at-2*tap)*.5;
    vec4 total=vec4(0.);
    float sum=0.;
    for(int j=0;j<2;++j) for(int i=0;i<2;++i){
        float w=(i==0?1.-frac.x:frac.x)*(j==0?1.-frac.y:frac.y);
        if(w<=0.) continue;
        ivec2 q=clamp(tap+ivec2(i,j),lo/2,hi/2);
        float d=linearDepth(texelFetch(opaqueDepth,clamp(q*2,lo,hi),0).r);
        if(abs(z-d)>max(.5,.035*z)) continue;
        vec4 sampleAir=texelFetch(radiance,q,0);
        total+=w*vec4(sampleAir.rgb,abs(sampleAir.a));
        sum+=w;
    }
    if(sum>0.) return total/sum;
    return weatherRay(gl_FragCoord.xy,z);
}
)GLSL";
}
