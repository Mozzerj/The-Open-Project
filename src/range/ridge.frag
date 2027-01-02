// Vulkan scene shading. The build prepends uniforms.glsl and appends
// smoke.glsl and volume.glsl for the plume and atmosphere passes.
layout(location=3) noperspective in vec3 passCoord;
layout(location=4) flat in vec3 colour;
layout(location=5) flat in int kind;
layout(location=2) flat in vec2 particleInfo;
layout(location=0) smooth in vec4 surfaceDetail;
layout(location=6) smooth in vec4 compressed;
layout(location=7) smooth in vec4 filmDetail;
layout(location=1) flat in vec3 surfaceNormal;
layout(location=8) smooth in vec3 terrainNormal;

layout(binding=8) uniform sampler2D radiance;
layout(binding=1) uniform sampler2DArrayShadow shadowMap;
layout(binding=7) uniform sampler2DArray terrainMaps;
layout(binding=12) uniform sampler2DArray stoneMaps;
layout(binding=9) uniform sampler2DArray treeMaps;
layout(location=0) out vec4 outputColour;

layout(binding=13) uniform sampler2D lakeMap;
layout(binding=14) uniform sampler2D lakeTrees;

vec4 seasonSample(ivec2 cell) {
    int i=cell.y*12+cell.x;
    int v=(int(seasonData[i/6][(i/2)%3])>>(12*(i%2)))&4095;
    float pool=float(v>>8)/15.;
    float ice=float((int(seasonData[i/6].w)>>(4*(i%6)))&15)/15.;
    float code=float((v>>4)&15);
    float depth=(code+4.*max(0.,code-9.))/9.;
    return vec4(float(v&15)/15.,depth,pool*pool,ice*ice);
}
vec4 surfaceWeather(vec2 worldXZ) {
    vec2 p=clamp((worldXZ+weatherMap.xy)*weatherMap.z+5.5,vec2(0.),vec2(10.9999));
    ivec2 c=ivec2(p);
    vec2 f=fract(p);
    return mix(mix(seasonSample(c),seasonSample(c+ivec2(1,0)),f.x),
               mix(seasonSample(c+ivec2(0,1)),seasonSample(c+ivec2(1,1)),f.x),f.y);
}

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
// Shared linear irradiance and simple cloud cover from Lighting.
vec3 sunlight(){return daylight.rgb;}
vec3 keyDirection(){return lunar.w>0. ? lunar.xyz : sun;}
vec3 keyLight(){return lunar.w>0. ? vec3(.052,.061,.081)*lunar.w : sunlight();}
float skyGain(){return smoothstep(-.24,-.08,sun.y);}
vec3 horizon(){
    return vec3(.009,.012,.021)*lunar.w+skyGain()*(mix(vec3(.012,.018,.035),vec3(.61,.70,.80),smoothstep(-.13,.45,sun.y))
           +vec3(.39,.15,.044)*exp(-abs(sun.y)*10.));
}
vec3 zenith(){
    return vec3(.003,.005,.011)*lunar.w+skyGain()*mix(vec3(.003,.006,.016),vec3(.092,.26,.53),smoothstep(-.12,.56,sun.y));
}
float phase(float mu){
    const float g=.76;
    return (1.-g*g)/pow(max(.04,1.+g*g-2.*g*mu),1.5);
}
vec3 sky(vec3 r){
    float mu=clamp(dot(r,sun),-1.,1.);
    vec3 rayleigh=zenith()*(.75+.75*mu*mu);
    vec3 air=mix(horizon(),rayleigh,1.-exp(-max(0.,r.y)*4.));
    vec3 clearSky=air+sunlight()*(.037*phase(mu)+12.*smoothstep(.999975,.999995,mu));
    // Shade a small sphere facing the astronomical sun. Its dark side
    // receives no light. The disc and directional shadows share one vector.
    if(phaseSun.w>0. && r.y>0. && dot(r,lunar.xyz)>.99997){
        vec3 offset=(r-lunar.xyz)/.00455;
        float rr=dot(offset,offset);
        vec3 normal=offset-lunar.xyz*sqrt(max(0.,1.-rr));
        clearSky+=vec3(.86,.9,1.)*phaseSun.w*(1.-smoothstep(.8,1.2,rr))
                  *smoothstep(-.05,.05,dot(normal,phaseSun.xyz));
    }
    if(daylight.w<=0. || sun.y<=-.03) return clearSky;
    // World-direction cloud deck. Fade octaves near the horizon to avoid shimmer.
    vec2 q=3.5*r.xz/max(.065,r.y+.12);
    float cloud=.54*noise(q)+.27*noise(q*2.03)+.13*noise(q*4.1)+.06*noise(q*8.2);
    float low=exp(-abs(r.y)*7.);
    vec3 layer=mix(vec3(.17,.21,.285)*(.12+2.2*cloud*cloud),horizon(),low);
    layer+=vec3(.48,.25,.11)*pow(max(0.,mu),16.)*low*(1.4-cloud);
    return mix(clearSky,layer,daylight.w*smoothstep(-.05,.04,r.y)*smoothstep(-.03,.11,sun.y));
}
// Broad hemispherical irradiance, including approximate diffuse ground return.
vec3 indirect(vec3 n){
    // Open sky illuminates the top hemisphere. Vertical faces also
    // see bright sky near the horizon, even on the shaded side.
    vec3 rim=horizon();
    vec3 upper=.52*rim+.48*zenith();
    // A cloud deck scatters light from the whole sky into open shade.
    // Keep the clear sky and the lunar response intact.
    float diffuse=daylight.w*smoothstep(-.03,.11,sun.y);
    upper=mix(upper,rim*vec3(.88,.86,.83),diffuse);
    rim=mix(rim,upper,diffuse*.45);
    vec3 lower=(upper+keyLight()*max(0.,keyDirection().y))*vec3(.28,.25,.22);
    vec3 side=.5*lower+.5*rim;
    return mix(side,n.y>0. ? upper : lower,abs(n.y));
}

// With moon and flare each source has one near map. A lone flare uses both.
vec3 shadowDirection(int k){
    return nightCaster.y>0. && (k==1 || lunar.w<=0.) ? nightCaster : keyDirection();
}
vec3 projectSun(vec3 point,int k){
    vec3 sx=normalize(cross(vec3(0,1,0),shadowDirection(k))),sy=cross(shadowDirection(k),sx);
    vec2 uv=vec2(dot(point,sx),dot(point,sy));
    return .5+.5*vec3((uv-maps[k].xy)/maps[k].z,(maps[k].w-dot(point,shadowDirection(k)))/600.);
}
float border(vec3 uv){
    return smoothstep(.41,.496,max(abs(uv.x-.5),abs(uv.y-.5)));
}
float filtered(vec3 uv,int k,vec3 normal,float contact){
    vec3 sx=normalize(cross(vec3(0,1,0),shadowDirection(k))),sy=cross(shadowDirection(k),sx);
    float facing=dot(normal,shadowDirection(k));
    float incidence=facing<0. ? min(facing,-.025) : max(facing,.025);
    vec2 slope=vec2(dot(normal,sx),dot(normal,sy))*(maps[k].z/600.)/incidence;
    vec2 texel=1./vec2(textureSize(shadowMap,0).xy);
    // Compare at the shallowest corner of the actual bilinear footprint.
    // Integer tap offsets leave the sub-texel phase unchanged.
    vec2 phase=fract(uv.xy/texel-.5);
    vec2 reach=mix(1.-phase,phase,step(vec2(0.),slope));
    // At distance a phase-dependent bias makes low sun shimmer on snow.
    // Use the full texel margin beyond the close contact band.
    float bias=dot(abs(slope)*texel,mix(vec2(1.),reach,contact))+.000003;
    float v=0.;
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++){
        vec2 offset=vec2(i,j)*texel;
        v+=texture(shadowMap,vec4(uv.xy+offset,float(k),uv.z+dot(slope,offset)-bias));
    }
    return v/9.;
}
float visibility(vec3 world,vec3 n,float nd,bool flare){
    int k=flare && lunar.w>0. ? 1 : 0;
    if(nd<=0. || shadowDirection(k).y<=0.) return 0.;
    vec3 a=projectSun(world,k);
    float fade=border(a);
    float contact=1.-smoothstep(2.25,4.5,distance(eye,world));
    float nearLight=fade<1. ? filtered(a,k,n,contact) : 1.;
    if(fade==0.) return nearLight;
    if(lunar.w>0.) return mix(nearLight,1.,fade);
    vec3 b=projectSun(world,1);
    float edge=border(b);
    float farLight=edge<1. ? mix(filtered(b,1,n,0.),1.,edge) : 1.;
    return mix(nearLight,farLight,fade);
}
// Exponential height density integrated over the view segment. Sample the
// low sun at fixed world distances along the ray, without screen noise.
vec3 aerial(vec3 world,vec3 colourIn,float dist){
    vec3 ray=(world-eye)/max(.001,dist);
    // Integrate from the lower endpoint so an aircraft looking down
    // sees the same extinction as an observer looking up the same ray.
    float dy=abs(world.y-eye.y)*airProfile.z;
    float fog=exp(min(8.,-min(world.y,eye.y)*airProfile.z));
    fog*=dy<.001 ? 1.-.5*dy : (1.-exp(-dy))/dy;
    float density=mix(fog,1.,airProfile.y);
    float airDensity=airProfile.x;
    density*=mix(1.,mix(.13,1.13,smoothstep(0.,79.,dist)),daylight.w);
    float transmission=exp(-(airDensity>0. ? airDensity : (woodland ? .010 : .0026))*dist*density);
    float scatter=.026*(1.-.93*daylight.w)*phase(clamp(dot(ray,sun),-1.,1.));
    vec3 air=horizon()+sunlight()*scatter;
    if(daylight.w<.98 && sun.y>0. && sun.y<.35 && dist>1.){
        float stepLength=min(96.,dist)/8.;
        float shade=0.;
        for(int i=0;i<8;i++){
            float t=(float(i)+.5)*stepLength;
            vec3 uv=projectSun(eye+ray*t,1);
            float blocked=1.-texture(shadowMap,vec4(uv.xy,1.,uv.z-.00004));
            shade+=blocked*(1.-border(uv))*exp(-.0026*t);
        }
        air-=sunlight()*scatter*shade*(1.-smoothstep(.22,.35,sun.y))*(min(96.,dist)/dist)/8.;
    }
    return mix(air,colourIn,transmission);
}
// Each hex digit is a row of four pixels. 0-9, A Z R G N - M and degree.

layout(binding=2) uniform sampler2D sheet;
layout(binding=3) uniform sampler2D opaqueDepth;
float linearDepth(float depth){
    return .08/max(depth,1.e-9);
}
layout(binding=4) uniform sampler2D turbulence;
vec2 eddy(vec2 p){
    vec2 f=fract(p);
    return textureLod(turbulence,(floor(p)+f*f*(3.-2.*f)+.5)/128.,0.).rg;
}

 // centre in pixels, radius zero for a full viewport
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
// Use the same world-space footprint for adjacent material IDs. Keep
// derivatives outside per-material branches, including at tile seams.
vec3 groundMap(vec2 p,vec2 dx,vec2 dy,float scale,float layer){
    float stepSize=scale*1.8;
    return textureGrad(terrainMaps,vec3(p*scale,layer),dx*stepSize,dy*stepSize).rgb;
}
// Return the long-wave slope and crest, plus filtered capillary
// detail from the existing normal atlas. A full clock advances by
// whole texture repeats, even on a diagonal wind.
vec3 waveSlope(vec2 p,vec2 dx,vec2 dy,float footprint,vec2 d){
    vec2 across=vec2(-d.y,d.x);
    vec2 phase=wavePhase(p,d);
    vec2 c=cos(phase);
    vec2 slope=-.06*(.72*.43*c.x*d+.28*c.y*(.68*d+.26*across));
    float small=1.-smoothstep(.35,2.,footprint);
    if(small>0.){
        mat2 uv=transpose(mat2(d,across));
        vec2 scale=vec2(.037,.012);
        vec2 pos=(uv*p)*scale-vec2(3.,1.)*(lakeMotion.y/6.283185307);
        vec2 ripple=groundMap(pos,(uv*dx)*scale,(uv*dy)*scale,1.,9.).rg-.5;
        // Limit outliers from high-contrast source textures. Filtering
        // removes individual wavelets before they can sparkle in motion.
        slope+=small*(d*clamp(1.7*ripple.x,-.18,.18)+across*clamp(.72*ripple.y,-.09,.09));
    }
    return vec3(slope*(1.-smoothstep(1.,4.,footprint)),dot(sin(phase),vec2(.72,.28)));
}
// A local photograph can include two signed relief channels in the
// same fetch. Turn the sample obliquely to avoid vertical projection stripes.
vec3 rockTap(vec2 p,vec2 dx,vec2 dy,float scale,float layer,inout vec2 tilt,float weight,float detail,inout vec2 surface){
    const mat2 turn=mat2(.8,.6,-.6,.8);
    vec3 colourSample=vec3(0.);
    vec2 gradient=vec2(0.);
    if(detail>0.){
        vec2 uv=turn*p*scale,a=turn*dx*scale,b=turn*dy*scale;
        vec4 diffuse=textureGrad(stoneMaps,vec3(uv,0.),a,b);
        vec4 relief=textureGrad(stoneMaps,vec3(uv,1.),a,b);
        surface+=weight*vec2(relief.a,diffuse.a);
        colourSample=diffuse.rgb*(.64+.36*relief.b);
        gradient=transpose(turn)*(relief.rg*2.-1.)*scanSteps.z;
        if(detail>=1.){
            tilt=gradient;
            return colourSample;
        }
    }
    vec3 value=textureGrad(terrainMaps,vec3(turn*p*scale,min(layer,12.)),turn*dx*scale,turn*dy*scale).rgb;
    if(layer>12.5){
        tilt=mix(transpose(turn)*(value.gb-vec2(128./255.)),gradient,detail);
        return mix(value.rrr,colourSample,detail);
    }
    return value;
}
// Full-resolution height shares a BC3 sample with the normal. Keep the
// existing packed photograph for legacy surveys and devices without BC.
float depthToRock(vec2 uv,vec2 a,vec2 b){
    if(scanRange.x>0.) return 1.-textureGrad(stoneMaps,vec3(uv,1.),a,b).a;
    return 1.-textureGrad(terrainMaps,vec3(uv,12.),a,b).r;
}
vec3 stoneOffset(vec3 pos,vec3 a,vec3 b,vec3 n,vec3 v,float dist,float scale,vec3 weights){
    float strength=stoneProfile.x*(1.-smoothstep(stoneRanges.y,stoneRanges.z,dist));
    float angle=abs(dot(n,v));
    float dominance=max(weights.x,max(weights.y,weights.z));
    strength*=smoothstep(.52,.85,dominance)*smoothstep(.08,.26,angle);
    if(strength<=0.) return pos;
    bool x=weights.x==dominance,y=weights.y==dominance;
    mat2 turn=mat2(.8,.6,-.6,.8)*scale;
    vec2 uv=turn*(x?pos.zy:y?pos.xz:pos.xy);
    vec2 da=turn*(x?a.zy:y?a.xz:a.xy),db=turn*(x?b.zy:y?b.xz:b.xy);
    vec3 ray=(v-n*dot(n,v))*(strength/max(.28,angle));
    if(scanRange.x>0.) ray*=1.-smoothstep(.88,.998,angle);
    vec2 travel=turn*(x?ray.zy:y?ray.xz:ray.xy);
    float fade=smoothstep(stoneRanges.x,stoneRanges.y,dist);
    if(scanRange.x>0.){
        float footprint=max(length(da),length(db))*float(textureSize(stoneMaps,0).x);
        fade=max(fade,max(smoothstep(4.,14.,footprint),smoothstep(scanRange.x,stoneRanges.y,dist)));
        if(dot(ray,ray)<1e-10) return pos;
    }
    float first=depthToRock(uv,da,db);
    if(fade>=1.) return pos-ray*first;
    int steps=int(mix(10.,4.,max(angle,fade)));
    if(scanRange.x>0.) steps=int(mix(scanSteps.y,scanSteps.x,max(angle,fade))+.5);
    float prev=first;
    for(int i=1;i<=steps;++i){
        float t=float(i)/float(steps);
        float gap=depthToRock(uv-t*travel,da,db)-t;
        if(gap<=0.){
            float crossing=t+gap/(max(prev-gap,.00001)*float(steps));
            return pos-ray*mix(crossing,first,fade);
        }
        prev=gap;
    }
    return pos;
}
vec3 linearColour(vec3 x){
    x=max(x,vec3(0.));
    return mix(x/12.92,pow((x+.055)/1.055,vec3(2.4)),step(.04045,x));
}
// The compact height survey follows the actual reflection ray from the
// surface. Increasing strides bound far-water work. A hit gets a short
// refinement and a normal from the same survey. No extra world pass.
float bankHeight(vec2 uv) {
    float h;
    if(lakeHeights.w>0.) h=textureLod(lakeMap,uv,0.).r;
    else {
        // Fallback RG8 stores a little-endian height. Reconstruct before
        // blending. Rounding the high byte first creates false shore hits.
        vec4 field=(textureGather(lakeMap,uv,0)+256.*textureGather(lakeMap,uv,1))/257.;
        vec2 f=fract(uv*vec2(textureSize(lakeMap,0))-.5);
        h=mix(mix(field.w,field.z,f.x),mix(field.x,field.y,f.x),f.y);
    }
    return lakeHeights.x+lakeHeights.y*h;
}
vec3 reflectedBank(vec3 world,vec3 ray,vec3 air) {
    vec2 base=(world.xz+lakeCoords.xy)*lakeCoords.z;
    // Distances are horizontal metres. Limit the step to 11 survey cells
    // to retain distant summits. Steep rays leave through the height bound.
    ray/=max(.001,length(ray.xz));
    vec2 dir=ray.xz*lakeCoords.z;
    float stride=lakeHeights.z;
    float lo=0.,hi=stride,gap=max(.001,surfaceDetail.x);
    for(int i=0;i<32;i++){
        vec2 q=base+dir*hi;
        float y=world.y+hi*ray.y;
        if(any(lessThan(q,vec2(0.))) || any(greaterThan(q,vec2(1.))) || y>lakeHeights.x+lakeHeights.y) break;
        float h=bankHeight(q);
        if(h>y){
            // Estimate the crossing between the last two signed gaps.
            // Returning the upper endpoint leaves bands across still water.
            float over=h-y;
            for(int j=0;j<4;j++){
                float t=.5*(lo+hi);
                float difference=bankHeight(base+dir*t)-(world.y+ray.y*t);
                if(difference>0.){hi=t; over=difference;}
                else {lo=t; gap=-difference;}
            }
            hi=mix(lo,hi,gap/max(.00001,gap+over));
            h=world.y+ray.y*hi;
            q=base+dir*hi;
            vec2 tap=vec2(abs(lakeHeights.w),0.);
            vec3 n=normalize(vec3(h-bankHeight(q+tap),lakeHeights.z,h-bankHeight(q+tap.yx)));
            vec2 field=textureLod(lakeTrees,q,0.).rg;
            float cover=smoothstep(.04,.6,field.r);
            vec3 crown=field.g>.5 ? vec3(.64,.45,.12) : vec3(.24,.41,.15);
            vec3 leaf=mix(vec3(.10,.20,.14),crown,abs(2.*field.g-1.));
            vec3 rock=mix(vec3(.43,.39,.34),vec3(.54,.48,.42),1.-smoothstep(.51,.96,n.y));
            vec3 albedo=mix(rock,leaf,cover);
            vec3 lit=linearColour(albedo)*(indirect(n)+keyLight()*max(0.,dot(n,keyDirection())));
            return mix(horizon(),lit,exp(-airProfile.x*hi*.54));
        }
        lo=hi; gap=y-h;
        stride=min(stride+2.*lakeHeights.z,11.*lakeHeights.z);
        hi+=stride;
    }
    return air;
}
// Loose and compacted snow share one far colour and one read cutoff.
vec3 snowColour(vec2 bed,vec2 dx,vec2 dy,float dist){
    float tone=.98;
    if(dist<46.) tone+=.28*(groundMap(bed,dx,dy,.68,0.).r-.5)*(1.-smoothstep(32.,46.,dist));
    return vec3(.82,.88,.94)*tone;
}
// All offsets are in fixed world metres. Limit displacement at grazing
// angles and keep the footprint of the unshifted surface throughout the search.
vec3 groundRelief(inout vec2 pos,vec2 dx,vec2 dy,vec3 v,float dist,float layer,float scale,float depth,out float bedHeight){
    float strength=1.-smoothstep(5.,15.,dist);
    if(strength>0. && depth>0.){
        int steps=int(mix(3.,10.,(1.-abs(v.y))*strength));
        vec2 stride=v.xz*(strength*depth/max(.28,abs(v.y))/float(steps));
        // The height search cannot resolve ridges narrower than one step.
        // Bound only that search footprint. Shade the hit at full detail.
        vec2 widest=dot(dx,dx)>dot(dy,dy) ? dx : dy;
        float previous=1.;
        for(int i=0;i<=steps;++i){
            vec3 tap=groundMap(pos,widest,stride,scale,layer);
            // Keep coverage on the original bed. Only visual grain moves.
            if(i==0) bedHeight=tap.b;
            float gap=1.-tap.b-float(i)/float(steps);
            if(gap<=0.){
                if(i>0) pos+=stride*clamp(-gap/max(previous-gap,.0001),0.,1.);
                break;
            }
            previous=gap;
            pos-=stride;
        }
        return groundMap(pos,dx,dy,scale,layer);
    }
    vec3 tap=groundMap(pos,dx,dy,scale,layer);
    bedHeight=tap.b;
    return tap;
}
// Height only shifts the transition. Preserve both endpoints and a
// complete underlying material even if the two heights are identical.
float bedBlend(float weight,float height){
    return clamp(weight+4.*weight*(1.-weight)*height,0.,1.);
}
float materialRoughness=.8;
float roughness(){
    if(kind>=40 || (kind==2 && surfaceDetail.w>0.)) return materialRoughness;
    if(kind==39) return materialRoughness;
    if(kind==13 || kind==38 || (kind>=20 && kind<32)) return materialRoughness;
    if(kind==35) return mix(.55,.22,surfaceDetail.y);
    if(kind==36) return .51;
    if(kind==37) return .16;
    if(kind==32 && woodland) return .66;
    if(kind==32) return .46;
    if(kind==33) return .69;
    return .88;
}
// GGX, Smith masking and dielectric Fresnel. Irradiance includes 1/pi.
vec3 reflectance(vec3 base,vec3 n,vec3 v,vec3 l){
    float nl=max(0.,dot(n,l)),nv=max(.001,dot(n,v));
    if(nl<=0.) return vec3(0.);
    vec3 h=normalize(v+l);
    float nh=clamp(dot(n,h),0.,1.);
    float a2=pow(roughness(),4.);
    float d=1.+nh*nh*(a2-1.);
    float mask=.5/(nl*sqrt(nv*nv*(1.-a2)+a2)+nv*sqrt(nl*nl*(1.-a2)+a2));
    float f=.04+.96*pow(clamp(1.-dot(v,h),0.,1.),5.);
    return nl*((1.-f)*base+f*mask*a2/(d*d));
}

vec3 beam(vec3 profile,vec3 lampAxis,vec3 world,vec3 point,vec3 base,vec3 n,vec3 v){
    vec3 d=point-world;
    float r2=max(.0001,dot(d,d));
    vec3 l=d*inversesqrt(r2);
    float aim=-dot(l,lampAxis);
    if(aim<=profile.y || r2>=2500.) return vec3(0.);
    // Concentrate the centre with a soft fringe. Finite near-field
    // attenuation keeps overlapping emitters additive on reflective snow.
    float cone=smoothstep(profile.y,profile.z,aim);
    float power=profile.x*cone*(.30+.70*cone)*(1.-smoothstep(900.,2500.,r2))/(9.+r2);
    return reflectance(base,n,v,l)*vec3(1.,.91,.75)*power;
}
vec3 surfaceColour(){
    if(kind!=10 && kind!=11) return colour;
    vec3 cloth=surfaceDetail.xyz;
    vec2 uv=(cloth.xy+cloth.z*vec2(.69,-.72))*vec2(13.,19.);
    float fabricMask=.62*noise(uv)+.26*noise(uv*3.4)+.12*noise(uv*9.);
    float blur=clamp(length(fwidth(uv))*.27,.016,.23);
    vec3 paint=mix(vec3(.24,.235,.17),vec3(.385,.41,.28),smoothstep(.36-blur,.36+blur,fabricMask));
    paint=mix(paint,vec3(.51,.46,.335),smoothstep(.56-blur,.56+blur,fabricMask));
    paint=mix(paint,vec3(.62,.575,.44),smoothstep(.69-blur,.69+blur,fabricMask));
    if(kind==11) paint=paint*vec3(1.04,.96,.89)+vec3(.018,.012,.008);
    // Cloth grain follows the local section, fading before it aliases.
    float span=length(fwidth(uv));
    float thread=noise(uv*8.)-.5;
    float fold=noise(uv*vec2(.63,1.8))-.5;
    paint*=.94+.23*fold+.20*thread*(1.-smoothstep(.035,.13,span));
    return mix(paint,colour,smoothstep(.5,1.9,span));
}
vec4 plume();
vec4 volumePass();
float cloudShadow(vec3 p);
layout(constant_id=0) const int family=0;
void main(){
    // Specialise the weather work away from ordinary Vulkan draws.
    if(family==3){outputColour=mode==10 ? plume() : volumePass(); return;}
    if(family==0){
    if(mode==18){
        vec2 uv=gl_FragCoord.xy/lens.xy;
        vec4 ui=texture(sheet,vec2(uv.x,1.-uv.y));
        vec3 world=texture(radiance,uv).rgb;
        outputColour=vec4(mix(world,ui.rgb,ui.a),1.);
        return;
    }
    if(mode==16){
        ivec2 pixel=ivec2(gl_FragCoord.xy);
        vec4 sampleHDR=texelFetch(radiance,pixel,0);
        // A single local distortion in the existing HDR resolve. Reject the
        // weapon, foreground surfaces, viewport edges and the PiP boundary.
        if(hotZone.w>0. && sampleHDR.a>.5){
            vec3 v=hotZone.xyz-eye;
            float z=dot(v,forwardDir);
            if(z>.1){
                vec2 offset=gl_FragCoord.xy-lens.xy;
                vec2 local=offset*(z*halfFovTan/lens.y)-vec2(dot(v,rightDir),dot(v,cross(rightDir,forwardDir)));
                float amount=1.-smoothstep(0.,hotZone.w,length(local));
                if(amount>0. && (lens.z<=0. || length(offset)<lens.z-4.)){
                    int dx=int(round(amount*2.5*sin(offset.y*.13+heatTime*8.+sin(offset.x*.08+heatTime))));
                    ivec2 other=clamp(pixel+ivec2(dx,0),ivec2(0),textureSize(radiance,0)-1);
                    float depth=min(linearDepth(texelFetch(opaqueDepth,pixel,0).r),linearDepth(texelFetch(opaqueDepth,other,0).r));
                    vec4 warped=texelFetch(radiance,other,0);
                    if(depth>z && warped.a>.5) sampleHDR=warped;
                }
            }
        }
        vec3 x=max(vec3(0.),sceneExposure*sampleHDR.rgb);
        // Linear midtones, continuous shoulder for highlights.
        vec3 high=max(x-.55,vec3(0.));
        x=min(x,vec3(.55))+.45*high/(.45+high);
        outputColour=vec4(mix(12.92*x,1.055*pow(x,vec3(1./2.4))-.055,step(.0031308,x)),1.);
        return;
    }
    if(mode==15){ outputColour=vec4(.003,.005,.006,1.); return; }
    if(mode==14){
        vec3 n=normalize(cross(dFdx(passCoord),dFdy(passCoord)));
        float diffuse=max(0.,dot(n,normalize(vec3(-.52,.83,.58))));
        float edge=pow(1.-abs(n.z),3.);
        vec3 paint=surfaceColour()*(.66+.68*diffuse)+vec3(.08,.10,.12)*edge;
        for(int i=0;i<6;++i) if(injuries[i].w>0. && abs(passCoord.z-injuries[i].z)<injuries[i].w){
            float r=length(passCoord.xy-injuries[i].xy);
            float mark=1.-smoothstep(.022,.096,r);
            paint=mix(paint,vec3(.84,.29,.16),mark*.68);
            paint+=vec3(.42,.23,.11)*(1.-smoothstep(.001,.006,abs(r-.046)));
        }
        outputColour=vec4(paint,1.);
        return;
    }
    if(mode==12 || mode==13){
        vec2 p=passCoord.xy;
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
        float x=passCoord.z>0. ? p.x : right+24.-p.x;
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
    if(mode==17){
        vec2 uv=(vec2(gl_FragCoord.x,2.*lens.y-gl_FragCoord.y)-12.)/vec2(448.,148.);
        if(any(lessThan(uv,vec2(0.))) || any(greaterThan(uv,vec2(1.)))) discard;
        outputColour=texture(sheet,uv);
        return;
    }
    if(mode==11){
        vec2 uv=(gl_FragCoord.xy-lens.xy)*vec2(1.,-1.)/min(lens.x/800.,lens.y/450.);
        uv=uv/vec2(1600.,900.)+.5;
        outputColour=any(lessThan(uv,vec2(0.))) || any(greaterThan(uv,vec2(1.))) ?
            vec4(.024,.039,.051,.33) : texture(sheet,uv);
        return;
    }
    if(mode==0) {
        if(kind>=41 && texture(treeMaps,surfaceDetail.xyz).a<.5) discard;
        return;
    }
    if(mode==8){
        vec2 uv=(gl_FragCoord.xy-lens.xy)/min(lens.x*.92,lens.y*1.8);
        uv=uv*vec2(.5,-1.)+.5;
        if(any(lessThan(uv,vec2(0))) || any(greaterThan(uv,vec2(1)))) discard;
        outputColour=vec4(texture(sheet,uv).rgb,1.);
        return;
    }
    if(mode==6){
        if(lens.z>0. && length(gl_FragCoord.xy-lens.xy)>lens.z) discard;
        vec2 uv=passCoord.xy;
        // Flashes, sparks and tracers emit light. Other particles need an incident source.
        float gain=kind==5 || kind==6 || kind==11 ? 1. : skyGain()+.22*lunar.w;
        if(gain<1.){
            vec3 world=surfaceDetail.xyz;
            for(int i=0;i<lightCount;++i){
                vec3 d=ignition[i].xyz-world;
                float d2=dot(d,d);
                float edge=max(0.,1.-d2*lightTint[i].w);
                gain+=ignition[i].w*edge*edge/(1.+.115*d2);
            }
            for(int i=0;i<lampCount;++i){
                vec4 left=lampData[3*i],right=lampData[3*i+1],axis=lampData[3*i+2];
                vec3 d=world-.5*(left.xyz+right.xyz);
                gain+=left.w*smoothstep(right.w,axis.w,dot(d,axis.xyz)*inversesqrt(.001+dot(d,d)))/(9.+dot(d,d));
            }
        }
        gain=min(1.,gain);
        if(kind==15){ outputColour=vec4(colour*gain,1.); return; }
        if(kind==13 || kind==14){
            float r=length(uv);
            if(kind==13){
                r+=.085*sin(uv.x*13.+uv.y*7.)*sin(uv.y*17.);
                outputColour=vec4(gain*mix(vec3(.013),colour*.46,smoothstep(.36,.68,r)),
                                  passCoord.z*(1.-smoothstep(.58,1.,r)));
            } else outputColour=vec4(colour*gain,passCoord.z*(1.-smoothstep(.04,1.,r)));
            return;
        }
        if(kind==11 || kind==12){
            // Evaluate the glow only inside the luminous footprint. Occlusion
            // and the PiP aperture apply to every sample, including the halo.
            float d=length(vec2(uv.x,max(0.,abs(uv.y)-particleInfo.x)));
            if(d>=particleInfo.y) discard;
            if(kind==12){
                outputColour=vec4(gain*mix(vec3(.17),colour,.18),passCoord.z*(1.-smoothstep(.04,1.,d)));
                return;
            }
            float core=1.-smoothstep(.12,1.,d);
            float halo=1.-smoothstep(0.,particleInfo.y,d);
            float alpha=core+(1.-core)*.15*halo*halo;
            outputColour=vec4(colour*passCoord.z*(.26+.74*core),alpha);
            return;
        }
        float r=length(uv);
        if(r>1.) discard;
        if(kind==9 || kind==10){
            float a=(1.-smoothstep(.16,1.,r))*passCoord.z;
            outputColour=vec4((kind==9 ? vec3(.91,.95,1.) : vec3(.24,.275,.30))*gain,a);
            return;
        }
        float age=particleInfo.x;
        if(kind==4 || kind==6 || kind==7){
            vec3 tint=kind==6 ? mix(vec3(1.,.85,.54),vec3(.79,.32,.075),age*4.) : vec3(.19,.155,.114);
            outputColour=vec4(tint*gain,passCoord.z*(1.-smoothstep(.49,1.,r)));
            return;
        }
        if(particleInfo.y>.5){
            // Reconstruct the separation in metres from the projection
            // used for this view. Fade through cover edges and terrain.
            float depth=texelFetch(opaqueDepth,ivec2(gl_FragCoord.xy),0).r;
            float gap=linearDepth(depth)-1./gl_FragCoord.w;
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
                tint=gain*mix(vec3(.105,.082,.062),vec3(.54,.45,.345),light);
                tint+=vec3(.84,.49,.21)*exp(-age*25.);
            }
            outputColour=vec4(tint,passCoord.z*density*fade);
            return;
        }
        // Ordinary dirt impacts retain their lighter single-layer shader.
        vec2 q=uv*2.2+colour.xy*51.-vec2(.17,.68)*age;
        float n=.47*noise(q)+.29*noise(q*2.57)+.16*noise(q*5.3)+.08*noise(q*11.);
        float density=smoothstep(.025,.78,1.-r+(n-.53)*1.38)*(1.-smoothstep(.76,1.,r));
        float lit=clamp(.42+.36*uv.y-.19*uv.x+.84*(n-.5)+.18*colour.z,0.,1.);
        vec3 tint=mix(vec3(.33,.27,.20),vec3(.87,.80,.66),lit);
        outputColour=vec4(tint*gain,passCoord.z*density);
        return;
    }
    if(mode==7){
        float angle=atan(passCoord.y,passCoord.x);
        float r=length(passCoord.xy);
        float taper=.42+.32*pow(abs(sin(3.*angle+muzzleFlash)),6.)+.14*noise(passCoord.xy*7.);
        float glow=(1.-smoothstep(.02,taper,r))*muzzleFlash;
        outputColour=vec4(1.,.44+.54*glow,.08+.58*glow,glow);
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
        if(status.x<0.)discard;
        vec2 p=vec2(d.x-lens.x+unit*52.,lens.y-d.y-unit*13.)/unit;
        if(p.x< -3. || p.x>41. || p.y< -3. || p.y>9.) discard;
        bool lit=digits(p,int(status.x)) || digits(p-vec2(23,0),int(status.y));
        if(abs(p.x-18.)<.6 && p.y>=0. && p.y<6.) lit=true;
        vec3 ink=lowReady>0. || pose.z>.01 || status.x==0. ? vec3(1.,.55,.15) : vec3(.9,.93,.81);
        outputColour=vec4(lit ? ink : vec3(.045,.055,.05),1.);
        return;
    }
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
    } else if(mode==3){outputColour=vec4(optics(passCoord.xy),1.);return;}
    // One unlit quad per cockpit glyph. Z carries the exact 15-bit bitmap.
    if(mode==4 && kind==91){
        ivec2 cell=clamp(ivec2(compressed.xy),ivec2(0),ivec2(2,4));
        if((int(round(compressed.z)) & (1<<(14-cell.y*3-cell.x)))==0)discard;
        outputColour=vec4(colour,1.);return;
    }
    if(mode==2){outputColour=vec4(sky(normalize(passCoord)),1.);return;}
    // The projection sets clip W to forward depth. Invert it once at
    // the pixel centre, using the active projection for either lens.
    vec2 plane=(gl_FragCoord.xy-lens.xy)*(halfFovTan/lens.y);
    vec3 ray=forwardDir+rightDir*plane.x+cross(rightDir,forwardDir)*plane.y;
    vec3 relative=ray/gl_FragCoord.w;
    vec3 world=eye+relative;
    // Track grids (13.5) encode their fractional material in compressed.x.
    bool terrain=kind>=20 && kind<32;
    bool terrainFace=(terrain || (kind==13 && compressed.x>5.)) && (surfaceNormal.y>0. || (colour.r>1.875 && stoneRanges.x>0.));
    vec3 groundNormal=normalize((terrainFace || kind==5) ? terrainNormal : surfaceNormal);
    vec3 n=groundNormal;
    vec3 view=terrain ? -relative : eye-world;
    if(!terrainFace && dot(n,view)<0.) n=-n;
    float bedUp=n.y; // Keep the oriented, unperturbed face for snow cover.
    float dist=length(view);
    if(kind==15 || kind==92){outputColour=vec4(colour,1.);return;}
    vec3 albedo=family==0 ? surfaceColour() : colour;
    if(kind==5 && surfaceDetail.z>.5) albedo*=texture(sheet,surfaceDetail.xy).rgb;
    // Bias uses the receiver plane before any normal mapping. Derive it
    // in eye-relative coordinates to keep precision on large maps.
    vec3 worldDx=dFdx(relative),worldDy=dFdy(relative);
    vec3 receiver=normalize(cross(worldDx,worldDy));
    vec2 p=world.xz,dx=worldDx.xz,dy=worldDy.xz;
    float puddle=0.;
    // Part-space UVs hold the photographed paint grain and dirt to moving parts.
    if(family==0 && (kind==32 || kind==33 || kind==36 || kind==37)) {
        vec3 q=surfaceDetail.xyz;
        vec2 uv=q.xy+q.z*vec2(.71,.56);
        float grain=texture(terrainMaps,vec3(uv*.79,0.)).r;
        vec3 grime=texture(terrainMaps,vec3(uv*.48,6.)).rgb;
        albedo*=.82+.28*grain;
        if(kind==32 || kind==33)
            albedo=mix(albedo,grime*.42,clamp(.44-.80*q.y,0.,.44));
    }
    if(family!=2 && kind==39){
        float depth=max(0.,surfaceDetail.x),fetch=surfaceDetail.y;
        bool pool=surfaceDetail.z<0.;
        vec4 wet=weatherMap.z>0. ? surfaceWeather(p) : vec4(0.);
        if(pool){
            depth-=.18*(1.-clamp(fetch*(wet.x+wet.z+wet.w),0.,1.));
            if(depth<=0. || wet.y>.52) discard;
            fetch=0.;
        }
        materialRoughness=.12;
        float foam=0.;
        if(!pool && lakeMotion.z>=0.){
            float energy=lakeMotion.z*(.19+.81*surfaceDetail.w);
            float footprint=max(length(dx),length(dy));
            vec2 slope=vec2(0.);
            if(energy>0. && footprint<4.) {
                float t=smoothstep(0.,1.,fract(lakeMotion.x));
                int i=int(lakeMotion.x);
                vec3 a=waveSlope(p,dx,dy,footprint,waveAxis(i));
                vec3 b=t>0. ? waveSlope(p,dx,dy,footprint,waveAxis(i+1)) : a;
                vec3 train=mix(a,b,t);
                slope=train.xy*energy*(.54+.46*smoothstep(0.,.65,depth));
                float rim=1.-smoothstep(.02,.34,depth);
                foam=waves.z*rim*smoothstep(.22,.78,energy)*smoothstep(.42,.95,train.z);
            }
            materialRoughness=clamp(wetLook.y+energy*(.12+.14*smoothstep(.08,.8,footprint)),.065,.65);
            n=normalize(n+vec3(slope.x,0.,slope.y));
            // Attenuate the colour of the surveyed bed. Opaque depth
            // continues to hide submerged actors in every graphics preset.
            float transmission=exp(-depth*waves.y);
            albedo=mix(vec3(.11,.25,.205),vec3(.045,.21,.225),fetch);
            if(transmission>1./255.) {
                vec2 weights=filmDetail.xy;
                vec2 uv=p+slope*min(depth,1.5);
                vec3 bed=vec3(0.);
                float soil=max(0.,1.-weights.x-weights.y);
                if(soil>0.) bed+=groundMap(uv,dx,dy,.39,4.)*(.72*soil);
                if(weights.x>0.) bed+=groundMap(uv,dx,dy,.39,2.)*(.84*weights.x);
                if(weights.y>0.) bed+=groundMap(uv,dx,dy,.39,7.)*(.90*weights.y);
                albedo=mix(albedo,.74*bed,transmission);
            }
        } else {
            float t=waves.x;
            // De-correlate wave fronts. Filter small ripples as their pixel footprint grows.
            vec2 flow=vec2(cos(t),sin(t));
            float phase=6.*noise(p*.35+flow*.27);
            float chop=noise(p*2.4+flow*.65);
            vec2 ripple=vec2(sin(dot(p,vec2(.8,3.1))+phase+t)+chop-.5,
                             cos(dot(p,vec2(2.6,-.8))-phase-t)+.5-chop);
            ripple*=1.-smoothstep(.08,.52,max(length(dx),length(dy)));
            vec2 slope=ripple*(.012+.034*fetch)*(1.-smoothstep(30.,240.,dist));
            // Filter wind patches over open water after individual ripples
            // become subpixel. Reuse the existing mipmapped slope atlas.
            if(!pool && fetch>0. && grainStrength>0.){
                vec2 swell=groundMap((p+flow*3.)*vec2(1.,3.),dx*vec2(1.,3.),dy*vec2(1.,3.),.002,9.).rg-.5;
                slope+=swell*fetch*grainStrength*.32*(1.-wet.w);
            }
            if(!pool && lakeCoords.w>0.){
                // Gentle crosswind ripples filtered in world metres remain after
                // the short waves become subpixel. Use the existing slope atlas.
                vec2 wave=vec2(.31,1.);
                vec2 broad=groundMap((p+flow)*wave,dx*wave,dy*wave,.025,9.).rg-.5;
                slope=mix(slope,(slope+.15*broad)*(.09+.48*wetLook.y),lakeCoords.w);
            }
            n=normalize(n+vec3(slope.x,0.,slope.y));
            vec3 bed=groundMap(p,dx,dy,.39,fetch>.55 ? 6. : 5.)*.62;
            if(!pool) bed=mix(bed,groundMap(p,dx,dy,.39,7.)*.72,1.-smoothstep(0.,.4,abs(surfaceDetail.z-11.)));
            vec3 lake=mix(vec3(.18,.25,.19),vec3(.11,.24,.29),fetch);
            float transmission=exp(-depth*waves.y);
            albedo=mix(lake,bed,transmission);
            foam=(1.-smoothstep(.01,.34,depth))*smoothstep(.58,.94,fetch)
                      *smoothstep(.05,1.1,ripple.x+ripple.y)*waves.z;
            if(pool) albedo=mix(albedo,vec3(.58,.66,.68),wet.w);
        }
        albedo=mix(albedo,vec3(.79,.83,.78),foam);
        puddle=1.-foam;
    }
    // Shared bed signal through colour, snow, and liquid coverage.
    float clods=0.,hollow=0.,gritHeight=0.,bedHeight=.5;
    bool seasonal=weatherMap.z>0.;
    vec4 weatherHere=vec4(0.);
    if(family!=2 && seasonal && (kind==13 || (kind>=20 && kind<32) || kind==34 || kind==35 || kind==38))
        weatherHere=surfaceWeather(world.xz);
    if(family==0 && (kind==13 || kind==38)){
        float snow=kind==38 ? smoothstep(.60,.90,n.y)*smoothstep(-.84,.10,world.y) : surfaceDetail.x;
        if(seasonal) snow=0.;
        float dry=kind==38 ? 1. : surfaceDetail.z;
        float wet=kind==38 ? 0. : surfaceDetail.y;
        float micro=1.-smoothstep(15.,30.,dist);
        vec3 grain=vec3(.5);
        if(micro>0.){
            bool frost=snow>.5;
            grain=groundRelief(p,dx,dy,normalize(view),dist,frost ? 9. : (dry>.5 ? 11. : 10.),
                               frost ? .68 : (dry>.5 ? .74 : .88),frost ? .009 : .016,bedHeight);
            vec2 slope=(grain.rg-.5)*micro*mix(.88,.34,snow);
            n=normalize(n+vec3(slope.x,0.,slope.y));
        }
        vec3 earth=groundMap(p,dx,dy,.74,4.);
        vec3 stone=groundMap(p,dx,dy,.46,7.);
        vec3 mud=groundMap(p,dx,dy,.88,5.);
        vec3 frost=groundMap(p,dx,dy,.68,0.);
        float cover=smoothstep(.16,.80,snow+.62*(earth.r-.43)+.51*micro*(grain.b-.5));
        vec3 grit=groundMap(p,dx,dy,1.45,2.);
        vec3 soil=mix(.96*mud,mix(earth,grit,.53),dry);
        soil*=.76+.68*grit.r;
        // Break up smooth tyre grooves with smaller world-anchored grains.
        if(micro>0.) {
            vec3 clod=groundMap(p,dx,dy,2.23,10.);
            float broken=(clod.b-.54)*micro;
            soil*=1.+broken*.69;
            wet-=broken*.55;
            n=normalize(n+vec3(clod.x-.5,0.,clod.y-.5)*.64*micro);
        }
        if(kind==38) soil=mix(stone,earth,.32);
        vec3 ice=vec3(.79,.84,.89)+.41*(frost-.6)+.16*(stone-.42);
        puddle=seasonal ? 0. : smoothstep(.35,.87,wet+.38*(.48-mud.r))*(1.-cover);
        materialRoughness=mix(.79,.19,puddle);
        albedo=mix(soil,ice,cover)*(1.-.30*puddle)*(.91+.18*grain.b);
        if(dist<5.){
            // Fine photographed grain survives the low camera angle when prone.
            float closeWeight=1.-smoothstep(1.,5.,dist);
            vec3 detail=groundMap(p,dx,dy,3.6,9.);
            n=normalize(n+vec3(detail.r-.5,0.,detail.g-.5)*.38*closeWeight);
            albedo*=1.+(detail.b-.5)*.21*closeWeight;
        }
        if(kind==13) albedo*=1.-surfaceDetail.w;
    }
    if(family==0 && (kind==34 || kind==35)){
        vec3 frost=groundMap(p,dx,dy,.26,0.);
        vec3 earth=groundMap(p,dx,dy,.32,4.);
        vec3 mud=groundMap(p,dx,dy,.51,5.);
        vec3 snow=vec3(.78,.84,.90)+.14*(frost-.5);
        float cover=kind==34 ? smoothstep(.48,.77,n.y) : surfaceDetail.x;
        if(seasonal) cover=0.;
        cover=smoothstep(.13,.88,cover+(earth.r-.44)*.7);
        vec3 gravel=groundMap(p,dx,dy,.42,2.);
        vec3 path=mix(.76*mud,mix(earth,gravel,.26),surfaceDetail.z);
        albedo=mix(path,snow,cover)*(1.-surfaceDetail.w);
        puddle=seasonal ? 0. : smoothstep(.29,.76,surfaceDetail.y+.42*(.45-mud.r))*(1.-cover);
        albedo*=1.-.48*puddle;
    }
    // Project only the contributing axes. World coordinates keep layers
    // aligned through LOD changes, and the ordinary stone weather pass follows.
    if(kind==17 && surfaceDetail.w>.5 && surfaceDetail.y>0.){
        vec3 w=n*n;
        w=max(w*w-.015,vec3(0.));
        w/=dot(w,vec3(1.));
        float k=surfaceDetail.y,id=surfaceDetail.x;
        vec3 a=dFdx(world),b=dFdy(world),rock=vec3(0.);
        if(w.x>0.) rock+=w.x*groundMap(world.zy,a.zy,b.zy,k,id);
        if(w.y>0.) rock+=w.y*groundMap(world.xz,a.xz,b.xz,k,id);
        if(w.z>0.) rock+=w.z*groundMap(world.xy,a.xy,b.xy,k,id);
        albedo=colour*rock*1.45;
    }
    if(kind==17 && surfaceDetail.w<0.){
        // Treat thin leaves as one softly lit canopy. Lighting individual
        // back faces makes alternate sides of a tuft look black.
        n=normalize(vec3(groundNormal.x*.32,1.,groundNormal.z*.32));
        albedo*=.68+.54*surfaceDetail.x;
        albedo=mix(albedo,vec3(.79,.83,.82),surfaceDetail.y*.22*surfaceDetail.x);
    } else if(kind==17 && weatherMap.z>0.){
        vec4 season=surfaceWeather(world.xz);
        albedo=mix(albedo*(1.-.24*season.x),vec3(.72,.78,.81),min(1.,season.y)*smoothstep(.12,.88,n.y));
    }
    if(kind==18) albedo=vec3(.74,.59,.32);
    if(kind==19 && colour.r<0.){
        // Integrate narrow lines across the pixel footprint. Fade unresolved
        // frequencies independently to keep the grid fixed at grazing angles.
        vec2 footprint=max(abs(dx)+abs(dy),vec2(.00001));
        vec2 spacing=vec2(-colour.r,colour.g);
        float ink=0.;
        for(int i=0;i<2;i++){
            vec2 width=footprint*spacing[i];
            vec2 d=abs(fract(p*spacing[i]+.5)-.5);
            float halfLine=(i==0 ? .009 : .024)*spacing[i];
            vec2 line=clamp((halfLine-d)/width+.5,0.,1.)*min(vec2(1.),2.*halfLine/width)
                      *(1.-smoothstep(.15,.55,width));
            ink=max(ink,max(line.x,line.y)*(i==0 ? .067 : .145));
        }
        albedo=vec3(.49,.50,.51)+ink;
    } else if(kind==16 || kind==19){
        vec3 cement=groundMap(p,dx,dy,.3,0);
        albedo=vec3(.407,.446,.484)+.055*cement;
        if(kind==19){
            float x=textureGrad(terrainMaps,vec3(p.x*.2,.5,8.),vec2(dx.x*.2,0.),vec2(dy.x*.2,0.)).r;
            float z=textureGrad(terrainMaps,vec3(p.y*.2,.5,8.),vec2(dx.y*.2,0.),vec2(dy.y*.2,0.)).r;
            albedo+=.051*max(x,z);
        }
    }
    // These repeating ground layers all complete whole tiles in 100 m.
    // Subtract a common period before adding the small camera offset.
    // Leave survey, noise and non-repeating coordinates in world space.
    vec2 bed=world.xz;
    if(terrain){
        bed=(eye.xz-round(eye.xz*.01)*100.)+relative.xz;
        p=bed;
    }
    // Use one filtered, world-anchored break line for snow and gravel.
    float margin=0.,slush=0.,pixel=fwidth(surfaceDetail.x);
    float roadDistance=abs(surfaceDetail.x);
    if(terrain && colour.g<0.){
        float beyond=colour.b>=0. ? abs(surfaceDetail.z)-colour.b : surfaceDetail.z;
        if(beyond>0.) roadDistance=length(vec2(surfaceDetail.x,beyond));
    }
    if(family!=2 && terrain){
        if(colour.g<0. && compressed.z<0. && compressed.w>0. && dist<64.)
            margin=(groundMap(p,dx,dy,.27,4.).r-.5)*.34*(1.-smoothstep(32.,64.,dist));
        float hold=1.+compressed.y;
        if(colour.g<0. && compressed.z<0.){
            float d=roadDistance-1.+margin;
            float shoulder=max(.1,surfaceDetail.y);
            if(filmDetail.w>0.) {
                // Allow snow to cross onto the road independently of gravel.
                // Fine breakup is filtered in world space, including in PiP.
                float edge=d+filmDetail.z;
                // Feather only the visible fringe. Keep the centre of
                // the transition aligned with the contact profile.
                float feather=.10*(filmDetail.w-1.);
                float t=smoothstep(-.4*shoulder-feather,.6*shoulder+feather,edge);
                float bank=max(0.,1.-abs(edge-shoulder)/shoulder);
                hold=mix(1.+compressed.z,hold,t)-.32*compressed.z*bank*(1.+.5*filmDetail.z);
                slush=(filmDetail.w-1.)*max(0.,1.-abs(edge)/max(.35,1.65*shoulder));
                margin+=.28*filmDetail.z;
            } else {
                float bank=max(0.,1.-abs(d-shoulder)/shoulder);
                hold=mix(1.+compressed.z,hold,smoothstep(-.08,shoulder,d))-.32*compressed.z*bank;
            }
        }
        // Past the detailed bed use the same filtered wheel centres as
        // the distant mud. Leave the verge and median on the habitat snow.
        if(colour.g<0. && compressed.z>=1. && compressed.w>0. && dist>15.){
            float lane=1.-smoothstep(.045,.14+pixel*.5,abs(roadDistance-compressed.w));
            float fade=smoothstep(15.,32.,dist)*(1.-smoothstep(.035,.25,pixel));
            hold=mix(hold,compressed.z-1.,lane*fade);
        }
        weatherHere.y*=hold;
    }
    float loose=terrain ? max(0.,weatherHere.y-compressed.x) : 0.;
    // Deep unbroken cover hides the underlying soil. Avoid searching the
    // gravel, mud and moss layers under a visibly opaque snow surface.
    float mineralHeight=.5;
    bool blanket=family!=2 && terrain && loose>1.24 && n.y>.92 && (colour.g>=0. || compressed.z>=0.);
    if(blanket){
        albedo=snowColour(bed,dx,dy,dist);
        if(dist<20.){
            vec3 g=groundRelief(p,dx,dy,normalize(view),dist,9.,1.18,reliefDepth.z,bedHeight);
            if(grainStrength>0. && dist<6.){
                vec3 chips=groundMap(vec2(-p.y,p.x),vec2(-dx.y,dx.x),vec2(-dy.y,dy.x),3.7,9.);
                g+=grainStrength*.55*(1.-smoothstep(1.,6.,dist))*(chips-.5);
            }
            n=normalize(n+vec3(g.r-.5,0.,g.g-.5)*(.57*(1.-smoothstep(8.,20.,dist))));
            albedo*=mix(.90+.18*g.b,1.,smoothstep(8.,20.,dist));
        }
        materialRoughness=.89;
    } else if(family!=2 && terrain) {
        const int layers[12]=int[12](0,1,2,3,4,4,5,5,6,0,7,7);
        const vec3 tint[12]=vec3[12](vec3(.7),vec3(.42),vec3(.84),vec3(.65,.86,.54),
            vec3(1.),vec3(.72),vec3(.9),vec3(.57),vec3(.97,.87,.7),vec3(1.),vec3(.7,.85,.99),vec3(.9));
        const float grain[12]=float[12](.88,.88,.88,.88,.88,.88,.69,.46,.88,.88,.29,.88);
        // Reuse the grass atlas for moss around moist, exposed peat.
        const float moss[12]=float[12](0.,0.,0.,0.,0.,1.,.76,.46,0.,0.,0.,0.);
        int k=kind-20;
        float cover=colour.g<0. ? 0. : moss[k];
        materialRoughness=grain[k];
        // Blend depth before marching so roads and habitat boundaries
        // share one search. Mips use the undisturbed world footprint.
        float fine=1.-smoothstep(11.,24.,dist);
        float variation=1.;
        float feather=max(.018+.10*fine*min(1.,grainStrength),.55*pixel);
        float width=1.+surfaceDetail.y,d=roadDistance;
        float edgeWeight=1.-smoothstep(width-feather,width+feather,d+margin);
        float roadWeight=1.-smoothstep(1.-feather,1.+feather,d+margin);
        // During a thaw use the habitat beneath undisturbed snow.
        // Reveal the surveyed material where wheels have cut through it.
        if(colour.g<0. && compressed.z>=0. && weatherHere.y>0.){
            float reveal=1.-smoothstep(0.,.5,loose);
            roadWeight*=reveal;
            edgeWeight*=reveal;
            cover=moss[k]*(1.-reveal);
        }
        vec2 uv=smoothstep(vec2(.08),vec2(.92),surfaceDetail.xy);
        if(fine>0.){
            const vec3 weights[12]=vec3[12](vec3(0),vec3(0),vec3(1,0,0),vec3(.8,0,0),
                vec3(.6,0,0),vec3(.3,.5,0),vec3(0,1,0),vec3(0,.7,0),vec3(.6,0,0),
                vec3(0,0,1),vec3(0),vec3(.45,0,0));
            vec3 w=weights[k];
            if(colour.g>=2.){
                int id=int(colour.g)-2;
                w=mix(mix(weights[id%16],weights[(id/16)%16],uv.x),
                      mix(weights[(id/256)%16],weights[(id/4096)%16],uv.x),uv.y);
            } else if(colour.g<0.){
                int id=int(-colour.g)-1;
                w=mix(w,weights[id/16],edgeWeight);
                w=mix(w,weights[id%16],roadWeight);
            }
            // A worn groove exposes mud even on a gravel route. Use the
            // same relief search, including where live wheels cut the bed.
            float cut=smoothstep(3.,32.,filmDetail.x);
            w=mix(w,vec3(0,1,0),cut);
            w=mix(w,vec3(0,0,1),smoothstep(.04,.7,loose)*(1.-cut));
            float depth=dot(w,reliefDepth)*(1.-clamp(weatherHere.w,0.,1.));
            if(depth>.0001){
                float layer=w.z>.5 ? 9. : w.y>.5 ? 10. : 11.;
                vec3 g=groundRelief(p,dx,dy,normalize(view),dist,layer,1.18,depth,bedHeight);
                float gain=fine*min(1.,depth*50.);
                if(dist<6.){
                    vec3 chips=groundMap(vec2(-p.y,p.x),vec2(-dx.y,dx.x),vec2(-dy.y,dy.x),3.7,layer);
                    float focus=1.-smoothstep(1.,6.,dist);
                    g.rg+=.52*focus*(chips.rg-.5);
                    variation+=.26*gain*focus*(chips.b-.5);
                }
                n=normalize(n+vec3(g.r-.5,0.,g.g-.5)*(.76*gain));
                clods=gain*(bedHeight-.5);
                variation+=.32*gain*(g.b-.5);
                if(grainStrength>0. && colour.g<0. && dist<12.) {
                    float grainFade=grainStrength*(1.-smoothstep(4.,12.,dist));
                    vec3 grit=groundMap(bed,dx,dy,2.23,10.);
                    n=normalize(n+vec3(grit.x-.5,0.,grit.y-.5)*grainFade*.55);
                    clods+=grainFade*(grit.b-.5);
                    variation+=grainFade*(grit.b-.5)*.56;
                }
            }
        }
        // At most a quarter weight of break-up. This keeps the transition
        // monotone and the shoulder at least as wide as the road.
        float breakup=clamp(clods,-.25,.25);
        if(colour.g<0.){
            roadWeight=bedBlend(roadWeight,-breakup);
            edgeWeight=bedBlend(edgeWeight,-breakup);
        }
        if(colour.g<2. && (colour.g>=0. || edgeWeight<1.)) albedo=groundMap(p,dx,dy,.39,float(layers[k]))*tint[k];
        if(colour.g>=2.) {
            int ids=int(colour.g)-2;
            vec3 paint[4];
            vec4 finish,plant;
            for(int i=0;i<4;i++){
                int id=ids%16;
                finish[i]=grain[id]; plant[i]=moss[id];
                paint[i]=groundMap(p,dx,dy,.39,float(layers[id]))*tint[id];
                if(id==9) paint[i]=mix(paint[i],vec3(.9,.94,.99),.72);
                if(id==10) paint[i]=mix(paint[i],vec3(.54,.65,.72),.43);
                ids/=16;
            }
            uv=vec2(bedBlend(uv.x,breakup),bedBlend(uv.y,-breakup));
            cover=mix(mix(plant.x,plant.y,uv.x),mix(plant.z,plant.w,uv.x),uv.y);
            materialRoughness=mix(mix(finish.x,finish.y,uv.x),mix(finish.z,finish.w,uv.x),uv.y);
            albedo=mix(mix(paint[0],paint[1],uv.x),mix(paint[2],paint[3],uv.x),uv.y);
        } else if(colour.g<0.) {
            int pairId=int(-colour.g)-1;
            int centre=pairId%16, shoulder=pairId/16;
            // Wear is independent of base moisture and packed film depth.
            hollow=roadWeight*smoothstep(.18,.50,surfaceDetail.w);
            if(rutFill>0. && filmDetail.x>0.) hollow=max(hollow,smoothstep(8.,76.,filmDetail.x));
            // Keep the two wheel lanes legible past the detailed rut mesh.
            // Filter by the pixel footprint so they disappear at distance.
            if(compressed.w>0. && dist>15.){
                float lane=1.-smoothstep(.02,.12+feather,abs(d-compressed.w));
                float strength=smoothstep(15.,32.,dist)*(1.-smoothstep(.035,.18,feather));
                hollow=max(hollow,.62*lane*strength*roadWeight);
            }
            vec3 road=roadWeight>0. ? groundMap(p,dx,dy,.39,float(layers[centre]))*tint[centre] : vec3(0.);
            vec3 edge=edgeWeight>0. && roadWeight<1. ? groundMap(p,dx,dy,.39,float(layers[shoulder]))*tint[shoulder] : vec3(0.);
            albedo=mix(mix(albedo,edge,edgeWeight),road,roadWeight);
            if(hollow>0. || (compressed.w>0. && grainStrength>0. && fine>0.)){
                vec3 mud=groundMap(bed,dx,dy,.88,5.);
                // Vary the exposed gravel across the road without a new sample.
                float damp=clamp(grainStrength*weatherHere.x*fine*roadWeight*(1.25-mud.r),0.,1.);
                gritHeight=fine*min(grainStrength,1.)*(mud.r-.28);
                float amount=bedBlend(clamp(max(.80*hollow,damp),0.,1.),-clods-gritHeight);
                // Keep raised aggregate visible through the softer soil.
                float grit=smoothstep(.05,.24,gritHeight+clods);
                albedo=mix(albedo,mud*(1.04+.56*clods),amount*(1.-.46*grit));
            }
            if(compressed.w>0. && rutFill<=0.) {
                albedo*=1.-.38*hollow*smoothstep(15.,32.,dist);
                albedo*=mix(vec3(1.),vec3(.88,.75,.64),hollow*weatherHere.x);
            }
            materialRoughness=mix(mix(materialRoughness,grain[shoulder],edgeWeight),grain[centre],roadWeight);
        }
        if(colour.g<2. && k==9) albedo=mix(albedo,vec3(.9,.94,.99),.72);
        if(colour.g<2. && k==10) albedo=mix(albedo,vec3(.54,.65,.72),.43);
        if(cover>0.){
            float group=.58*noise(world.xz*.26)+.27*noise(world.xz*1.1)+.15*noise(world.xz*3.2);
            vec3 mossColour=groundMap(p,dx,dy,.62,3.)*vec3(.89,.93,.52);
            albedo=mix(albedo,mossColour,cover*smoothstep(.22,.62,group));
        }
        if(colour.r>1.05 && colour.r<1.99 && colour.g>=0. && max(filmDetail.z,filmDetail.w)>0.){
            float profile=colour.r*16.-17.;
            float scale=exp2(1.-fract(profile)*8.);
            float layer=floor(profile);
            vec3 weights=n*n;
            weights=max(weights*weights-.018,vec3(0.));
            weights/=dot(weights,vec3(1.));
            vec3 a=worldDx,b=worldDy;
            vec3 sampleAt=world;
            bool resolved=stoneRanges.x>0. && layer>12.5;
            float detail=resolved && scanRange.x>0. ? 1.-smoothstep(scanRange.y,scanRange.z,dist) : 0.;
            vec2 surface=vec2(0.);
            if(resolved && dist<stoneRanges.z && filmDetail.z>.08 && (loose<1.2 || n.y<.64))
                sampleAt=stoneOffset(world,a,b,n,normalize(view),dist,scale,weights);
            vec3 rock=vec3(0.);
            vec2 tx=vec2(0.),ty=vec2(0.),tz=vec2(0.);
            float farWeight=resolved && scanSnow.z>0. && scanRange.z>scanRange.y ?
                smoothstep(scanRange.y,scanRange.z*2.,dist) : 0.;
            // Past the scan, individual texels cover the entire fine tile.
            // Fade out all three face fetches together and reuse the filtered
            // broad relief. The two views still choose their own texture mip.
            if(farWeight<1.){
                if(weights.x>0.) rock+=weights.x*rockTap(sampleAt.zy,a.zy,b.zy,scale,layer,tx,weights.x,detail,surface);
                if(weights.y>0.) rock+=weights.y*rockTap(sampleAt.xz,a.xz,b.xz,scale,layer,ty,weights.y,detail,surface);
                if(weights.z>0.) rock+=weights.z*rockTap(sampleAt.xy,a.xy,b.xy,scale,layer,tz,weights.z,detail,surface);
            }
            int packedTint=int(round(compressed.w))-1;
            vec3 mineral=vec3(packedTint>>16,(packedTint>>8)&255,packedTint&255)/255.;
            float debris=filmDetail.w*smoothstep(.13,.76,n.y);
            // Break the repeating tile at close range using one coarser,
            // oblique sample of the same photograph.
            vec2 macro=vec2(world.x+.63*world.z,world.y-.32*world.z);
            vec3 broad=vec3(0.);
            vec2 ma=vec2(a.x+.63*a.z,a.y-.32*a.z),mb=vec2(b.x+.63*b.z,b.y-.32*b.z);
            if(farWeight<1.) broad=groundMap(macro,ma,mb,resolved ? 1./stoneProfile.z : scale*.34,min(layer,12.));
            // The far view reuses the packed atlas slopes and an oblique
            // projection. Only the transition samples both wavelengths.
            if(resolved && scanSnow.z>0.){
                if(farWeight>0.){
                    // Two crossing projections avoid streaks on walls aligned
                    // with a single plane. Derive both tilts from the same
                    // filtered height samples that break up the snow margin.
                    const mat3x2 face=mat3x2(1.,.12,0.,.80,-.78,.21);
                    const mat3x2 seam=mat3x2(.63,-.24,0.,1.,1.,-.32);
                    vec3 u=groundMap(face*world,face*a,face*b,.11/stoneProfile.z,12.);
                    vec3 v=groundMap(seam*world,seam*a,seam*b,.19/stoneProfile.z,12.);
                    float weight=clamp(.5+.84*n.x*n.z,.08,.92);
                    vec3 tilt=mix(transpose(seam)*(v.gb-.5),transpose(face)*(u.gb-.5),weight);
                    float grain=mix(v.r,u.r,weight);
                    float strength=scanSnow.z*farWeight*filmDetail.z;
                    n=normalize(n+(tilt-n*dot(tilt,n))*strength*2.3);
                    mineralHeight=clamp(.5+(grain-.425)*3.3,0.,1.);
                    broad=mix(broad,vec3(clamp(.42+2.15*(grain-.425),.22,.75)),farWeight);
                    weatherHere.y*=clamp(1.+(.5-mineralHeight)*strength,0.,1.5);
                }
            }
            if(layer>12.5) broad=broad.rrr;
            rock=mix(rock,broad,farWeight);
            vec3 stone=max(vec3(.055),mix(rock,broad,.38)*1.55-.22)*mineral*1.84;
            if(debris>.001) stone=mix(stone,mix(stone,groundMap(p,dx,dy,.22,2.)*vec3(.59,.65,.75),.55),debris);
            float exposure=filmDetail.z;
            if(resolved){
                // Keep the base material under every transition, including
                // joints where both the loose layer and rock fall to zero.
                mineralHeight=mix(mix(rock.r,mineralHeight,farWeight),surface.x,detail);
                float grain=mineralHeight*.75+broad.r*.25;
                float edge=4.*exposure*(1.-exposure);
                exposure=clamp(exposure+edge*(grain-.5)*stoneProfile.y,0.,1.);
                stone*=.8+.36*broad.r;
                materialRoughness=mix(materialRoughness,surface.y,detail*exposure);
            }
            albedo=mix(albedo,stone,max(exposure,debris))*(1.-surfaceDetail.z);
            // Retain a little of the fine face orientation on steep rock.
            vec3 normalFace=normalize(cross(a,b));
            if(dot(normalFace,n)<0.) normalFace=-normalFace;
            vec3 slope=weights.x*vec3(0.,tx.yx)+weights.y*vec3(ty.x,0.,ty.y)+weights.z*vec3(tz,0.);
            n=normalize(n+((resolved ? .08+.19*detail : .43)*(normalFace-n)+slope-n*dot(slope,n))*exposure*(1.-smoothstep(44.,240.,dist)));
        }
        if(lakeMotion.z>=0. && colour.g>=0. && colour.r<=1.05 && filmDetail.z>0.){
            float wet=smoothstep(0.,.29,filmDetail.z+.09*clods);
            albedo*=1.-.28*wet;
            materialRoughness=mix(materialRoughness,.29,wet);
        }
        // The rut also drives water, so avoid double darkening the bed.
        albedo*=variation*(1.-surfaceDetail.w*(rutFill>0. ? 1.-hollow : 1.));
    }
    if(kind==1){
        vec3 grass=groundMap(p,dx,dy,.18,3)*vec3(.68,.91,.52);
        vec3 gravel=groundMap(p,dx,dy,.32,2);
        vec3 asphalt=groundMap(p,dx,dy,.5,1)*.48;
        float x=abs(p.x);
        albedo=mix(grass,gravel,1.-smoothstep(25.,36.,length(p)));
        float edge=1.-smoothstep(.045,.065,abs(x-3.22));
        float stripe=(1.-smoothstep(.052,.068,x))*step(2.,mod(p.y,5.));
        asphalt=mix(asphalt,vec3(.96,.78,.44),max(edge,stripe)*.82);
        albedo=mix(albedo,asphalt,1.-smoothstep(3.52,3.66,x));
    }
    bool site=kind==2 && surfaceDetail.w>0.;
    if(site){
        // The mixed terrain array also holds scalar masks. Convert only RGB
        // colour samples, leaving roughness and optional fine grain untouched.
        vec2 uv=surfaceDetail.xy;
        albedo=linearColour(colour)*linearColour(texture(terrainMaps,vec3(uv,surfaceDetail.z)).rgb);
        if(surfaceDetail.w>1.5){
            vec3 grain=texture(terrainMaps,vec3(uv*4.,surfaceDetail.w-2.)).rgb;
            albedo*=.9+.2*dot(grain,vec3(.2126,.7152,.0722));
        }
        materialRoughness=compressed.x;
    } else if(kind==2){
        albedo*=.9+.12*noise(vec2(world.x+world.z,world.y)*vec2(8,1.1));
    }
    if(family!=2 && !blanket && seasonal && (kind==13 || terrain || kind==34 || kind==35 || kind==38)){
        vec4 w=weatherHere;
        // Water rests on the physical slope. Grain and parallax do not
        // change the drainage or tilt a puddle towards the camera.
        float level=smoothstep(.88,.992,abs(groundNormal.y));
        // Water highlights low, level patches. A dry regional budget cannot
        // reveal the old fixed wet-road mask after a summer dry spell.
        float basin=(kind==13 || kind==35) ? surfaceDetail.y : 0.;
        float relief=w.z>0. || w.y>0. ? groundMap(bed,dx,dy,.27,4.).r : 0.;
        float pooled=level*w.z*smoothstep(.26,.68,.67-relief+basin*.57);
        if(terrain && rutFill>0. && w.z+w.w>0.) {
            float supply=(w.z+w.w)*12.;
            float gain=max(0.,1.-filmDetail.y);
            float held=filmDetail.x*rutFill*min(1.,supply*gain*.25);
            float scale=gain+held/max(.001,supply);
            float liquid=w.z*12.*scale;
            // Submerge the micro-relief progressively as a rut fills.
            float sill=max(.6,3.8+(relief-.45)*19.+clods*21.+gritHeight*16.);
            // A pool covers the low grains before its banks. Give a
            // shallow film a narrow transition without wetting dry soil.
            float surface=smoothstep(0.,3.5,liquid-sill);
            float floorWeight=smoothstep(4.,42.,filmDetail.x);
            float basinLevel=smoothstep(.92,.996,abs(groundNormal.y));
            pooled=mix(level,basinLevel,floorWeight)*surface;
            w.w=clamp(w.w*scale*2.4,0.,1.);
            hollow=max(hollow,smoothstep(6.,48.,filmDetail.x));
        } else if(!terrain || rutFill<=0.) pooled=max(pooled,hollow*level*clamp(w.x*.76+w.z,0.,1.));
        float printDepth=(kind==13 || kind==35) ? surfaceDetail.x : (kind>=20 && kind<32 ? compressed.x : 0.);
        float exposed=w.y-printDepth-.72*hollow+.56*(.45-relief);
        // Broken snow at the road edge uses the same world-fixed grain as
        // the bank, including in the secondary camera.
        if(terrain && compressed.z<-.1 && w.y>0.)
            exposed+=.5*(.5-relief)*(1.-hollow);
        exposed-=clods*.58*min(1.,w.y*4.);
        // Reuse the sampled relief and mud grain to interrupt the
        // wet line. Covered banks and compacted prints retain their shapes.
        exposed+=slush*(.85*(.44-relief)-.7*gritHeight);
        float snow=smoothstep(.04,.81+.78*slush,exposed)*smoothstep(.42,.9,terrain ? bedUp : n.y);
        if(terrain && stoneRanges.x>0. && colour.r>1.875){
            // Retention already accounts for grade. Use the unperturbed
            // orientation for shelf coverage. Fine grains only break edges.
            float shelfCover=smoothstep(.06,.94,exposed)*smoothstep(.12,.64,groundNormal.y);
            snow=mix(snow,shelfCover,.85);
            // Both BC and atlas paths supply mineralHeight. Snow follows
            // the survey's retention profile regardless of device features.
            if(scanRange.z>scanRange.y){
                // Fill crevices before covering projecting grains. Keep the
                // snow line anchored to the same material as the shifted rock.
                float facing=smoothstep(.04,.66,groundNormal.y);
                float grainHeight=(.5-mineralHeight)*filmDetail.z;
                float field=w.y-printDepth+scanSnow.x*(grainHeight+.45*(.5-relief));
                // A projecting rib sheds snow first. The interpolated
                // reservoir still limits both coverage and final melt.
                field-=scanSnow.x*filmDetail.z*min(w.y,.65)*mineralHeight;
                float transition=scanSnow.y+.12*(1.-facing);
                float fill=smoothstep(.04,.04+2.*transition,field);
                float frost=smoothstep(.0,.32,w.y)*(1.-fill);
                snow=(fill+.13*frost)*facing;
            }
        }
        snow*=smoothstep(0.,.14,w.y);
        // Wet grains darken once. Water reflection is added in linear light.
        float dampness=terrain && rutFill>0. ? max(w.x,.85*pooled) : w.x;
        albedo*=max(.12,1.-wetLook.x*dampness-(terrain && rutFill>0. ? 0. : .15*pooled));
        if(terrain && rutFill>0.) {
            // Saturated groove walls keep their shape and a rough sheen
            // even where they sit above a local pool.
            float sheen=w.x*hollow;
            materialRoughness=mix(materialRoughness,.48-.18*sheen,w.x);
            puddle=max(puddle,.38*sheen);
            // Retain the uneven banks. Only submerged grains lose relief.
            float film=pooled*(1.-snow);
            n=normalize(mix(n,vec3(0,1,0),film*(.63+.27*film)));
        }
        albedo=mix(albedo,vec3(.50,.62,.72),level*w.w*.72*(1.-pooled));
        vec3 frost=vec3(0.);
        if(snow>0.){
            frost=snowColour(bed,dx,dy,dist);
            frost*=mix((.88+.17*albedo.r)/.98,1.,smoothstep(.7,1.24,w.y-printDepth));
        }
        // Mud stains the fringe of melting or compressed snow. Deep
        // undisturbed cover stays clean and bare soil gets no white film.
        float stain=slush*min(1.,w.x+printDepth)*4.*snow*(1.-snow);
        frost=mix(frost,vec3(.42,.36,.31),stain);
        // Crevices receive less skylight even under snow. Reuse the baked
        // horizon term and let a deep blanket hide the smallest fractures.
        if(terrain && colour.r>1.875 && colour.g>=0.)
            frost*=1.-.56*surfaceDetail.z;
        albedo=mix(albedo,frost,snow);
        puddle=max(puddle,pooled)*(1.-snow);
        float waterFinish=max(wetLook.y,.085+.15*smoothstep(8.,48.,dist));
        materialRoughness=mix(mix(materialRoughness,waterFinish,max(pooled,w.w)),.89,snow);
    }
    if(kind==3 && fract((world.x-world.y)*2.3)<.5) albedo=vec3(.13,.14,.12);
    if(kind==6) albedo=mix(colour,vec3(.99,1.,1.),smoothstep(35.,49.,world.y+noise(p*.15)*12.)*smoothstep(.15,.75,n.y));
    float transmission=0.;
    if(family!=1 && kind>=40){
        vec3 uv=surfaceDetail.xyz;
        vec3 x=dFdx(world),y=dFdy(world);
        vec2 s=dFdx(uv.xy),t=dFdy(uv.xy);
        float tone=1.;
        if(kind>=43){
            if(particleInfo.x>1.){
                // Adjacent intervals use the same displaced endpoint. The
                // derivative stays in [.6,1.4], so no tree folds or repeats.
                float count=particleInfo.x;
                float cell=clamp(filmDetail.x,0.,.99999)*count;
                vec2 ends=floor(cell)+vec2(0.,1.);
                vec2 q=ends+particleInfo.y;
                vec2 d=.40*(fract(q*q*.754877666)-.5);
                if(ends.x==0.) d.x=0.;
                if(ends.y==count) d.y=0.;
                float u=cell+mix(d.x,d.y,fract(cell));
                float lane=floor(u);
                float k=lane+particleInfo.y+.37;
                vec3 seed=fract(k*k*vec3(.618034,1.324718,2.414214));
                float shrink=1.+.34*seed.x;
                tone=.92+.16*seed.y;
                float sector=mod(round(filmDetail.y)+floor(4.*seed.z),4.);
                uv.x=(sector+.07+.86*fract(u))*.25;
                // Scale around the root of the -0.5 to 19.98 m card.
                // Half a texel at mip 3 keeps mod atlases from wrapping.
                const float foot=.5/20.48;
                uv.y=foot+(uv.y-foot)*shrink;
                if(uv.y<0. || uv.y>1.) discard;
                uv.y=clamp(uv.y,1./64.,63./64.);
                vec2 ratio=vec2(count*(1.+d.y-d.x)*.86/.98,shrink);
                s*=ratio;t*=ratio;
            }
            // A 256px atlas stores four views horizontally. Coarser than
            // mip 3 the alpha test reduces a whole tree to a single row.
            float keep=min(1.,.03125/max(1.e-6,max(length(s),length(t))));
            s*=keep;t*=keep;
        }
        if(passCoord.z!=0.){
            // Complementary, opaque coverage. Shared pixels survive exactly once.
            vec2 cell=floor(gl_FragCoord.xy-passCoord.xy);
            float rank=fract(52.982*fract(dot(cell,vec2(.06711056,.00583715))));
            if((rank<abs(passCoord.z))!=(passCoord.z>0.)) discard;
        }
        vec4 paint=textureGrad(treeMaps,uv,s,t);
        if(kind>=41 && paint.a<.5) discard;
        vec4 grain=textureGrad(treeMaps,uv+vec3(0,0,1),s,t);
        vec3 a=x*t.y-y*s.y,b=y*s.x-x*t.x;
        float inv=sign(s.x*t.y-s.y*t.x)*inversesqrt(max(1.e-18,max(dot(a,a),dot(b,b))));
        vec2 slope=grain.rg*2.-1.;
        vec3 detail=inv*(a*slope.x+b*slope.y);
        // Thin sprays light from their parent crown on both sides. The
        // sampled slope adds relief without turning the snow with the eye.
        // Bare birch (45.0) and snags (46) expose wood, as does the trunk.
        bool leaves=kind>=41 && (kind<45 || (kind==45 && compressed.x>0.));
        if(leaves) n=normalize(terrainNormal+detail*.48);
        else n=normalize(n+detail*.8);
        albedo=paint.rgb*colour*(surfaceDetail.w*tone);
        materialRoughness=clamp(grain.b,.52,.95);
        if(kind>=41){
            // The mask already encodes exposed branch tips. Use local
            // inclination on sprays, its mean on full rotating crowns.
            float hold=particleInfo.x>0. ? .36 : .18+.36*normalize(terrainNormal).y;
            float snow=smoothstep(.40,.76,grain.a)*hold;
            if(seasonal) snow*=foliageSnow>=0. ? foliageSnow : min(1.,surfaceWeather(world.xz).y);
            albedo=mix(albedo,vec3(.80,.87,.91)*surfaceDetail.w,snow);
            transmission=.27*(1.-snow);
            albedo*=vec3(.96,1.04,1.02);
        }
    }
    float nd=dot(n,keyDirection());
    transmission*=max(0.,-nd);
    // A transmitting leaf receives light on its back. Use that face for
    // the shadow slope and incidence, retaining a single visibility test.
    bool backlit=transmission>0.;
    float lit=nightCaster.y>0. && lunar.w<=0. ? 1. :
        visibility(world,receiver,backlit ? -nd : nd,false);
    if(lit>0. && volumeData[0].w>0.) lit*=cloudShadow(world);
    // Decode display-referred colours once. Bounce and sunlight add in linear light.
    vec3 ambient=indirect(n);
    if(kind==0 || kind==2)
        ambient*=1.-filmDetail.x-.16*smoothstep(0.,.45,filmDetail.y);
    // glTF factors are linear and colour textures have sRGB image views.
    vec3 base=(kind==5 || site) ? albedo : linearColour(albedo);
    vec3 viewDir=normalize(view);
    vec3 c=base*(ambient+transmission*keyLight()*lit)+reflectance(base,n,viewDir,keyDirection())*keyLight()*lit;
    for(int i=0;i<lampCount;++i){
        vec3 lampLeft=lampData[i*3].xyz,lampRight=lampData[i*3+1].xyz,lampAxis=lampData[i*3+2].xyz;
        vec3 profile=vec3(lampData[i*3].w,lampData[i*3+1].w,lampData[i*3+2].w);
        vec3 delta=world-(lampLeft+lampRight)*.5;
        if(dot(delta,delta)>2916.) continue;
        // Both outer angles are below 90 degrees. Reject the back half
        // before normalising either beam. Keep the physical lens glow.
        if(kind!=32 && max(dot(world-lampLeft,lampAxis),dot(world-lampRight,lampAxis))<=0.) continue;
        c+=beam(profile,lampAxis,world,lampLeft,base,n,viewDir)+beam(profile,lampAxis,world,lampRight,base,n,viewDir);
        if(kind==32 && dot(n,lampAxis)>.2 && min(distance(world,lampLeft),distance(world,lampRight))<.15)
            c+=vec3(5.,4.,3.);
    }
    if(mode==4) c+=muzzleFlash*vec3(.38,.15,.04);

    // Approximate spill from the six overhead fixtures in each shed.
    vec3 local=world-(world.x<0. ? vec3(-14.,0.,-12.) : vec3(19.,0.,-9.));
    if(shedLamps && abs(local.x)<6.4 && abs(local.z)<6. && world.y<5.){
        vec3 lamp=vec3(sign(local.x)*3.1,4.78,round(local.z/4.)*4.)-local;
        float falloff=max(0.,dot(n,lamp))*inversesqrt(.01+dot(lamp,lamp));
        if(abs(local.z+4.)<1.8 && world.y<2.5) falloff*=.15;
        c+=base*vec3(.65,.63,.53)*falloff/(1.+.055*dot(lamp,lamp));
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
    if(puddle>0.){
        vec3 v=normalize(view);
        // Terrain normals already flatten with immersion. A second
        // flatten here would turn wet grains into a uniform mirror.
        vec3 water=terrain ? n : normalize(mix(n,vec3(0,1,0),kind==39 ? .12 : .94));
        float grazing=1.-clamp(dot(v,water),0.,1.);
        float fresnel=.045+.78*grazing*grazing*grazing*grazing*grazing;
        vec3 ray=reflect(-v,water);
        vec3 reflected;
        if(!terrain) {
            bool movingLake=kind==39 && lakeMotion.z>=0. && surfaceDetail.z>=0.;
            // At a low eye a steep ripple can send the ray back into the
            // lake. Approximate the next surface bounce at the mean plane
            // so the opposite bank never switches to sky below the horizon.
            if(movingLake) ray.y=max(.00001,abs(ray.y));
            reflected=sky(ray);
            if(movingLake){
                // Let shallow bed colour reach the margin even at a low eye.
                float depth=smoothstep(0.,.85,surfaceDetail.x);
                fresnel=(.035+.9*grazing*grazing*grazing)*mix(.50,1.,depth);
            }
            if(kind==39 && lakeCoords.w>0. && surfaceDetail.z>=0. && ray.y>0. && grazing>.25){
                float amount=lakeCoords.w*smoothstep(.25,.5,grazing);
                if(movingLake) amount*=1.-smoothstep(.20,.5,materialRoughness);
                if(amount>0.) reflected=mix(reflected,reflectedBank(world,ray,reflected),amount);
                if(!movingLake) fresnel=mix(fresnel,.035+.90*pow(grazing,3.),amount);
            }
        }
        else {
            // Two adjacent directions cover the sky and the local skyline.
            // No sun disc here: direct GGX already receives shadowed light.
            float a=8.*abs(ray.z)/max(.0001,abs(ray.x)+abs(ray.z));
            if(ray.x<0.) a=16.-a;
            if(ray.z<0.) a=32.-a;
            int k=int(a)&31;
            vec4 strip=mix(canopySky[k],canopySky[(k+1)&31],fract(a));
            float rough=materialRoughness;
            // Reuse the altitude falloff for air and the narrow cloud
            // horizon. A rational fit avoids two exponentials per glint.
            float h=max(0.,ray.y);
            float haze=1./(1.+h*(4.+h*(8.+18.*h)));
            float low=haze*haze;
            float cloud=mix(strip.z,strip.w,smoothstep(.17,.63,h));
            cloud=mix(cloud,.5,smoothstep(.64,1.,h));
            float mu=dot(ray,sun);
            float glow=max(0.,mu);
            glow*=glow; glow*=glow; glow*=glow; glow*=glow;
            vec3 rim=horizon();
            vec3 deck=mix(vec3(.17,.21,.285)*(.12+2.2*cloud*cloud),rim,low);
            deck+=vec3(.48,.25,.11)*glow*low*(1.4-cloud);
            float cloudCover=daylight.w*smoothstep(-.03,.11,sun.y);
            reflected=deck;
            if(cloudCover<1.){
                vec3 air=mix(zenith()*(.75+.75*mu*mu),rim,haze);
                reflected=mix(air,deck,cloudCover);
            }
            float edge=mix(strip.x,strip.y,rough);
            float blur=.012+.24*rough;
            float mask=smoothstep(.01,.12,edge)*(1.-smoothstep(edge-blur,edge+blur,ray.y));
            reflected=mix(reflected,ambient*vec3(.18,.26,.22),mask*wetLook.z);
            reflected=mix(reflected,ambient,rough*rough);
        }
        c=mix(c,reflected,puddle*fresnel);
    }
    if(kind==37) c=mix(c,sky(reflect(-normalize(view),n)),.28);
    if(kind==4) c=mix(c,sky(reflect(-normalize(view),n)),.39);

    for(int i=0;i<lightCount;++i){
        vec3 delta=ignition[i].xyz-world;
        float squared=max(.001,dot(delta,delta));
        float falloff=lightTint[i].w;
        float envelope=max(0.,1.-squared*falloff);
        float attenuation=falloff>0.?envelope*envelope/(1.+8.*squared*falloff):1./(1.+.115*squared);
        if(envelope<=0.) continue;
        vec3 direction=delta*inversesqrt(squared);
        vec3 response=falloff>0.?reflectance(base,n,normalize(view),direction):vec3(max(0.,dot(n,direction)));
        if(i==0 && nightCaster.y>0.) {
            // Approximate diffuse return from the snow under a high flare.
            float direct=visibility(world,receiver,dot(n,nightCaster),true);
            response=response*mix(.22,1.,direct)+base*(.11*(1.-max(n.y,0.)));
        }
        c+=lightTint[i].rgb*ignition[i].w*attenuation*response;
    }
    outputColour=vec4(volumeData[3].w>0. ? c : aerial(world,c,dist),mode==4?0.:1.);
}
