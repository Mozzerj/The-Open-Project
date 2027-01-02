// renderer.hpp uses this file to supply the shared world, material and lighting shader sources.
// It uses embedded GLSL strings for OpenGL compilation and Vulkan shader extraction.
#pragma once
namespace top::range {
constexpr auto vertex_source = R"GLSL(#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 tint;
layout(location=2) in float material;
layout(location=3) in vec3 pattern;
// Fabric coordinates and soil wear vary across a triangle. Face colour,
// material ID and the posed normal stay constant.
smooth out vec4 surfaceDetail;
smooth out vec4 compressed;
smooth out vec4 filmDetail;
layout(location=9) in vec3 faceNormal;
#ifdef VULKAN
layout(constant_id=1) const uint pageLayout=0u;
layout(push_constant) uniform GridOrigin { vec4 gridOrigin; };
// The regular survey page and four edge skirts share one index pattern.
// The x/z lattice is implicit. Heights, tint and normals stay per corner.
vec3 lattice(float height){
    int q=gl_VertexIndex/4,c=gl_VertexIndex%4,n=int(gridOrigin.w);
    ivec2 cell;
    if(q<n*n) cell=ivec2(q%n,q/n)+ivec2(c==1 || c==2,c==1 || c==3);
    else {
        int edge=(q-n*n)%4,i=(q-n*n)/4;
        bool b=c==1 || c==2;
        if(edge==0) cell=ivec2(i+int(b),0);
        else if(edge==1) cell=ivec2(i+int(!b),n);
        else if(edge==2) cell=ivec2(0,i+int(!b));
        else cell=ivec2(n,i+int(b));
    }
    vec2 xz=gridOrigin.xy+vec2(cell)*gridOrigin.z;
    return vec3(xz.x,height,xz.y);
}
#endif
flat out vec3 surfaceNormal;
smooth out vec3 terrainNormal;

// Skin draws bind the current frame's three affine rows per joint in
// the unused opaque-depth slot. The regular surface stride stays unchanged.
uniform sampler2D opaqueDepth;
uniform bool shedLamps;
uniform bool woodland;
uniform vec3 airProfile;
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
uniform int layer;
noperspective out vec3 passCoord;
flat out vec3 colour;

flat out int kind;
uniform vec3 sun;
uniform vec4 maps[2];
uniform vec4 burstData[4];
uniform float burstTime;
uniform vec3 snowLift;
uniform vec3 grassMotion;
uniform float foliageSnow;
uniform vec3 weatherMap;
uniform vec4 seasonData[24];
// Decode the same sparse weather lattice used in the material pass.
// The bed is static. Only significant loose cover raises the visible surface.
float coverAt(ivec2 cell){
    int i=cell.y*12+cell.x;
    float v=float((int(seasonData[i/6][(i/2)%3])>>(4+12*(i%2)))&15);
    return .01*(v+4.*max(0.,v-9.));
}
float coverDepth(vec2 pos){
    vec2 uv=clamp((pos+weatherMap.xy)*weatherMap.z+5.5,vec2(0.),vec2(10.9999));
    ivec2 c=ivec2(uv);
    vec2 f=fract(uv);
    return mix(mix(coverAt(c),coverAt(c+ivec2(1,0)),f.x),
               mix(coverAt(c+ivec2(0,1)),coverAt(c+ivec2(1,1)),f.x),f.y);
}
// Hash per quad, so both eyes and every refresh see the same particle.
float randomUnit(inout uint s){
    s^=s<<13; s^=s>>17; s^=s<<5;
    return float(s>>8)*(1./16777216.);
}
void main(){
    vec3 up=cross(rightDir,forwardDir);
    vec3 attributes=pattern;
#ifdef VULKAN
    if(pageLayout==2u) attributes=vec3(0.);
#endif
    surfaceDetail=vec4(attributes,1.-tint.r);
    if(mode==14){
        float unit=min(lens.x/800.,lens.y/450.);
        vec3 d=position-vec3(0,.9,0);
        passCoord=vec3(dot(d.xz,anchor.xy*vec2(1,-1)),d.y,dot(d.xz,anchor.yx));
        colour=tint;
        kind=int(material);
        gl_Position=vec4((vec2(scroll.x,0.)+passCoord.xy*scroll.y)*unit/lens.xy,-passCoord.z,1.);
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
        passCoord=vec3(offset,side);
        gl_Position=vec4(centre+offset*vec2(side,-1.)*scale/lens.xy,0.,1.);
        return;
    }
    if(mode==10){
        // Project the conservative box. Near-camera volumes cover the
        // viewport even when the camera crosses the ellipsoid boundary.
        vec3 rel=centre-eye;
        float z=dot(rel,forwardDir),r=max(extent.x,max(extent.y,extent.z));
        if(z+r<=0.) { gl_Position=vec4(2.,2.,2.,1.);return; }
        vec2 xy=vec2(dot(rel,rightDir),dot(rel,up));
        vec2 denom=vec2(aspect,1.)*halfFovTan;
        vec2 lo=min((xy-r)/max(.001,z-r),(xy-r)/(z+r))/denom;
        vec2 hi=max((xy+r)/max(.001,z-r),(xy+r)/(z+r))/denom;
        int i=gl_VertexID%6;
        vec2 p=clamp(vec2(i==0 || i==3 || i==5?lo.x:hi.x,i==0 || i==1 || i==3?lo.y:hi.y),-1.,1.);
        passCoord=forwardDir+halfFovTan*(p.x*aspect*rightDir+p.y*up);
        surfaceNormal=rel;
        surfaceDetail=vec4(max(extent,vec3(.001)),style.y);
        colour=variation;
        particleInfo=vec2(style.z,velocity.x);
        gl_Position=vec4(p,0.,1.);
        return;
    }
    if(mode==6 || mode==7){
        // Six vertices per camera-facing particle, with depth from the scene.
        const vec2 corners[6]=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),
                                     vec2(-1,-1),vec2(1,1),vec2(-1,1));
        vec2 uv=corners[gl_VertexID%6];
        passCoord=vec3(uv,0.);
        vec3 local;
        if(mode==6){
            surfaceDetail.xyz=centre;
            if(style.x==13.){
                // Tangent-plane puncture. Keep the dark centre and chipped edge
                // in world space even when the camera changes projection.
                vec3 n=velocity;
                vec3 x=normalize(cross(abs(n.y)<.95?vec3(0,1,0):vec3(1,0,0),n));
                vec3 d=centre-eye+(x*uv.x+cross(n,x)*uv.y)*extent.x;
                local=vec3(dot(d,rightDir),dot(d,up),dot(d,forwardDir));
                kind=13; colour=variation; passCoord.z=extent.z;
            } else if(style.x>=16.){
                // Six irregular tetrahedra, then the translucent ejecta.
                // Both draws read the same burst and age, including in PiP.
                bool chip=gl_VertexID<72;
                int slot=chip?gl_VertexID/12:gl_VertexID/6;
                uint seed=uint(style.x)+uint(slot)*2654435761u;
                float t=mod(burstTime-style.y,65536.)*.01;
                float life=mix(.53,1.2,randomUnit(seed));
                if(t>=life || (chip?extent.y:extent.x)<=0.){
                    gl_Position=vec4(2.,2.,2.,1.); return;
                }
                float a=randomUnit(seed),b=randomUnit(seed),c=randomUnit(seed);
                uint packedShape=uint(extent.z);
                float speed=float(packedShape>>16)/12.;
                vec3 v=vec3(a,b,c)*2.-1.;
                v+=variation*(.38+.55*b-dot(v,variation));
                v*=speed*mix(.28,.83,randomUnit(seed));
                vec3 p=centre;
                float fade=1.-t/life;
                if(chip){
                    float bounce=float((packedShape>>8)&255u)/255.;
                    float stretch=float(packedShape&255u)/25.;
                    // The nearest floor is sampled once at emission. Settle
                    // after two rebounds without contacts or GPU readback.
                    float dt=t;
                    for(int j=0;j<2;j++){
                        if(p.y+v.y*dt-4.905*dt*dt>=style.z) break;
                        float fall=sqrt(max(0.,v.y*v.y+19.62*(p.y-style.z)));
                        float hit=max(0.,(v.y+fall)/9.81);
                        p.xz+=v.xz*hit;
                        dt-=hit; p.y=style.z;
                        v.y=fall*bounce; v.xz*=bounce;
                    }
                    dt=min(dt,(v.y+sqrt(max(0.,v.y*v.y+19.62*(p.y-style.z))))/9.81);
                    p+=v*dt; p.y-=4.905*dt*dt;
                    const vec3 points[4]=vec3[4](vec3(-1,-.5,-.4),vec3(1,-.4,-.3),
                        vec3(.2,.8,-.2),vec3(-.3,-.1,.7));
                    const int faces[12]=int[12](0,1,2,0,3,1,0,2,3,1,3,2);
                    int i=gl_VertexID%12;
                    float angle=a*6.28+t*(6.+18.*b);
                    float co=cos(angle),si=sin(angle);
                    vec3 x=normalize(vec3(co,c-.5,si)),z=vec3(-si,0,co);
                    mat3 rot=mat3(x*stretch,cross(z,x),z);
                    vec3 offset=rot*points[faces[i]];
                    p+=offset*extent.y*(.45+.8*c)*min(1.,fade*5.);
                    int base=i-i%3;
                    vec3 e=rot*points[faces[base]];
                    vec3 n=normalize(cross(rot*points[faces[base+1]]-e,rot*points[faces[base+2]]-e));
                    colour=velocity*(.15+smoothstep(-.14,.26,sun.y)*(.3+.68*abs(dot(n,sun))));
                    kind=15;
                } else {
                    p+=v*(t/(1.+3.*t));
                    p.xz+=burstData[3].zw*t*t*.42;
                    p.y+=.32*t;
                    p+=(rightDir*uv.x+up*uv.y)*extent.x*(.16+t)*(.6+.8*a);
                    passCoord.z=fade*fade*.52;
                    colour=velocity*(.21+.85*smoothstep(-.14,.26,sun.y));
                    kind=14;
                }
                surfaceDetail.xyz=p;
                vec3 d=p-eye;
                local=vec3(dot(d,rightDir),dot(d,up),dot(d,forwardDir));
            } else
            if(style.x<0. || style.x==11. || style.x==12.){
                // The same clipped, depth-tested capsule renders end-on and side-on.
                vec3 p=centre,segment=velocity,rgb=variation;
                float width=extent.x,halo=extent.y,power=extent.z;
                if(style.x<0.){
                    vec4 shape=burstData[1],motion=burstData[2];
                    float age=(mod(burstTime-style.y,65536.)-burstData[3].y)*.01;
                    uint seed=uint(-style.x)+uint(gl_VertexID/6)*2654435761u;
                    float duration=motion.w*mix(.45,1.,randomUnit(seed));
                    if(age<0. || age>=duration){ gl_Position=vec4(2.,2.,2.,1.); return; }
                    float a=randomUnit(seed),b=randomUnit(seed),c=randomUnit(seed);
                    vec3 v=velocity+(vec3(a,b,c)*2.-1.)*motion.z;
                    v+=variation*max(.12-dot(v,variation),0.);
                    v=normalize(v)*shape.w*mix(.35,1.,randomUnit(seed))*sqrt(max(.05,style.z));
                    v.xz+=extent.yz*burstData[3].x;
                    // Grazing streaks retain tangent velocity through rebounds.
                    p+=v*age;
                    p.y-=.5*motion.x*age*age;
                    float fade=1.-age/duration;
                    if(p.y<extent.x && motion.x>.001){
                        float speed=sqrt(max(0.,v.y*v.y+2.*motion.x*(centre.y-extent.x)));
                        float after=age-(v.y+speed)/motion.x;
                        p.xz-=v.xz*after*.5;
                        p.y=extent.x+after*(speed*motion.y-.5*motion.x*after);
                        speed*=motion.y; v.xz*=.5;
                        fade*=.63;
                        if(p.y<extent.x){
                            after-=2.*speed/motion.x;
                            speed*=motion.y;
                            p.xz-=v.xz*after*.5;
                            v.xz*=.5; fade*=.55;
                            p.y=extent.x+after*(speed-.5*motion.x*after);
                        }
                        if(p.y<extent.x || motion.y==0.){ gl_Position=vec4(2.,2.,2.,1.); return; }
                        v.y=speed-motion.x*after;
                    } else v.y-=motion.x*age;
                    segment=v*min(age,shape.z);
                    rgb=burstData[0].rgb*vec3(1.,fade,fade*fade);
                    width=shape.x; halo=shape.y; power=burstData[0].a*fade;
                }
                vec3 d=p-eye;
                vec3 tip=vec3(dot(d,rightDir),dot(d,up),dot(d,forwardDir));
                vec3 tail=tip-vec3(dot(segment,rightDir),dot(segment,up),dot(segment,forwardDir));
                if(max(tip.z,tail.z)<.081){gl_Position=vec4(2.,2.,2.,1.);return;}
                if(tip.z<.081) tip=mix(tip,tail,(.081-tip.z)/(tail.z-tip.z));
                if(tail.z<.081) tail=mix(tail,tip,(.081-tail.z)/(tip.z-tail.z));
                float depth=.5*(tip.z+tail.z);
                vec2 line=(tip.xy/tip.z-tail.xy/tail.z)*depth;
                float span=length(line);
                vec2 axis=span>.00001?line/span:vec2(0.,1.);
                float radius=max(width,.62*depth*halfFovTan/lens.y);
                float reach=span*.5/radius;
                local=uv.y>0.?tip:tail;
                local.xy+=mat2(axis.y,-axis.x,axis.x,axis.y)*uv*radius*halo*(local.z/depth);
                passCoord=vec3(uv*vec2(halo,halo+reach),power*min(1.,width/radius));
                particleInfo=vec2(reach,halo);
                colour=rgb; kind=style.x==12.?12:11;
            } else {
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
            passCoord.z=extent.z;
            colour=variation;
            particleInfo=style.yz;
            }
        } else {
            local=vec3(.16*deviation.x,-.10,0.)*(1.-pose.x)+vec3(0.,-.07-deviation.y*muzzleDepth,muzzleDepth-pose.y*1.3);
            local.xy+=uv*.129;
        }
        gl_Position=vec4(local.x/(halfFovTan*aspect),local.y/halfFovTan,
                         local.z-.16,local.z);
        return;
    }
    if(mode==4){
        kind=int(material);
        if(kind==91)compressed=vec4(pattern,0.);
        vec3 local=position;
        surfaceNormal=rightDir*faceNormal.x+up*faceNormal.y+forwardDir*faceNormal.z;
        colour=tint;
        gl_Position=vec4(local.x/(halfFovTan*aspect),local.y/halfFovTan,
                         local.z-.16,local.z);
        return;
    }
    if(mode>=2){
        vec2 p=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.);
        passCoord=mode==3 ? vec3(p*vec2(aspect,1.)/min(aspect,1.),0.) : forwardDir+halfFovTan*(p.x*aspect*rightDir+p.y*up);
        gl_Position=vec4(p,.999999,1.);
        return;
    }
    surfaceNormal=faceNormal;
#ifdef VULKAN
    if(pageLayout!=0u){
        vec2 e=faceNormal.xy;
        surfaceNormal=vec3(e.x,1.-abs(e.x)-abs(e.y),e.y);
        float t=max(0.,-surfaceNormal.y);
        surfaceNormal.xz+=mix(vec2(t),vec2(-t),greaterThanEqual(e,vec2(0.)));
        surfaceNormal=normalize(surfaceNormal);
    }
#endif
    colour=tint;
    kind=int(material);
    // Props carry UV0 and a texture flag, cloth and paint carry local XYZ.
    // Other families unpack their own channels below. Skinning replaces the
    // third value (packed joint data) with the material's texture flag.
    bool localPattern=kind==5 || kind==10 || kind==11 || kind==32 || kind==33 || kind==36 || kind==37;
    surfaceDetail=localPattern ? vec4(attributes,0.) : vec4(0.);
    compressed=vec4(fract(material)/.09,attributes);
    filmDetail=vec4(0.);
    // Fixed walls carry sky obstruction and signed height above a local pad.
    if((kind==0 || kind==2) && attributes.z==-2048.) filmDetail.xy=attributes.xy;
    if(kind>=20 && kind<32 && attributes.z<0. && tint.r>1.05 && tint.r<1.99){
        filmDetail.zw=vec2(floor(attributes.y/16384.),mod(floor(attributes.y/128.),128.))/89.;
        surfaceDetail.z=mod(attributes.y,128.)/89.;
        compressed.zw=vec2(0.,-attributes.z);
    } else if(kind>=20 && kind<32){
        float drain=floor(attributes.z/512.);
        float packedDepth=attributes.z-512.*drain;
        filmDetail.xy=vec2(floor(packedDepth*.5),drain/32.);
        if(attributes.y>=512.){
            float packIndex=floor(attributes.y/512.);
            filmDetail.z=(floor(attributes.y)-packIndex*512.-128.)/128.;
            filmDetail.w=1.+(packIndex-1.)/15.;
            compressed.z=(fract(attributes.y)-.5)/.375;
        }
        compressed.w=packedDepth-2.*filmDetail.x;
    }
    // Site faces reuse the existing full-precision mesh channels. The
    // builder supplies local UVs, so raising or rotating a shell keeps its grain.
    if(kind==2 && material>=2.5){
        int data=int((material-2.5)*65536.);
        int rgb=int(tint.x);
        colour=vec3(rgb>>16,(rgb>>8)&255,rgb&255)/255.;
        surfaceDetail=vec4(tint.yz,float(data&7),float(1+((data>>3)&15)));
        compressed.x=float(data>>7)/255.;
    }
    if(kind==39) surfaceDetail.xyz=tint;
    // Packed terrain carries snow/water/soil, no contact occlusion channel.
    if(material==13.5) surfaceDetail=vec4(tint,0.);
    if(kind>=20 && kind<32 && tint.g<0.)
        surfaceDetail.xyz=vec3(tint.z,fract(-tint.g)*10.,floor(-tint.g));
    if(kind>=20 && kind<32 && tint.g>=2.)
        surfaceDetail.xy=vec2((fract(tint.g)-.125)*2.,tint.b);
    if(mode==0 && (kind==14 || kind==15 || kind==39)){gl_Position=vec4(2.,2.,2.,1.);return;}

    vec3 placed=position;
#ifdef VULKAN
    if(pageLayout==2u) placed=lattice(position.x);
    if(kind<40 && (mode==0 || mode==1) && style.x<0.){
        mat3 basis=mat3(variation,velocity,extent);
        placed=centre+basis*position;
        surfaceNormal=sign(determinant(basis))*(basis*faceNormal);
    }
#endif
    // Rigid panels (5.25) already have a world pose. All three paths share UV0.
    if(kind==5 && material!=5.25 && (mode==0 || mode==1)){
        if(material>=5.5){
            uvec4 packedSkin=uvec4(tint,pattern.z);
            colour=vec3(packedSkin.xyz>>16u)/255.;
            colour*=colour; // invert the 8-bit factor packing, retaining precision in dark tints
            surfaceDetail.z=material>5.6 ? 1. : 0.;
            vec4 weights=vec4((packedSkin>>8u)&255u);
            weights/=max(dot(weights,vec4(1.)),1.);
            mat3x4 rows=mat3x4(0.);
            for(int k=0;k<4;k++) if(weights[k]>0.){
                int j=int(packedSkin[k]&255u);
                ivec2 offset=velocity.y>0.5 ? ivec2(3*j,int(velocity.x)) : ivec2(0,j);
                for(int r=0;r<3;r++) rows[r]+=texelFetch(opaqueDepth,offset+ivec2(r,0),0)*weights[k];
            }
            placed=vec4(position,1.)*rows;
            surfaceNormal=normalize(vec4(faceNormal,0.)*rows);
        }
        mat2 rotation=mat2(variation.y,variation.z,-variation.z,variation.y);
        placed.xz=rotation*placed.xz;
        placed=centre+variation.x*placed;
        surfaceNormal.xz=rotation*surfaceNormal.xz;
    }
    if(kind>=51 && kind<=58){
        // The length of the rotation vector carries the radius, leaving
        // room for bed dip in the existing nine-float instance record.
        float radius=length(variation.yz);
        mat2 rotation=mat2(variation.y,variation.z,-variation.z,variation.y)/radius;
        placed.xz=rotation*vec2(position.x*radius,position.z*velocity.y+position.y*velocity.z);
        placed.y=position.y*velocity.x+position.x*variation.x;
        placed+=centre;
        surfaceNormal.z/=velocity.y;
        surfaceNormal.y=(surfaceNormal.y-velocity.z*surfaceNormal.z)/velocity.x;
        surfaceNormal.x=(surfaceNormal.x-variation.x*surfaceNormal.y)/radius;
        surfaceNormal.xz=rotation*surfaceNormal.xz;
        surfaceDetail=vec4(float(kind-51),exp2(4.-12.*fract(material)),0.,1.);
        kind=17;
    } else if(kind==50){
        mat2 rotation=mat2(variation.y,variation.z,-variation.z,variation.y);
        placed.xz=rotation*placed.xz;
        placed.y*=velocity.x;
        surfaceNormal.xz=rotation*surfaceNormal.xz;
        colour=tint*(.93+.13*variation.y);
        if(material>50.25){
            // Bend in world space. A quadratic profile pins both position
            // and tangent at the root. Flattened and buried blades move less.
            float snow=weatherMap.z<=0. ? 0. : foliageSnow;
            if(snow<0.) snow=min(1.,coverDepth(centre.xz)/.09);
            float h=clamp(position.y*3.,0.,1.);
            float upright=velocity.x*(1.-.38*snow);
            // The cached contact shadow represents the resting silhouette.
            if(mode!=0){
                float gust=.56+.44*sin(dot(centre.xz,vec2(.64,.37))-grassMotion.z);
                placed.xz+=grassMotion.xy*(gust*h*h*upright);
            }
            placed.y*=1.-.38*snow;
            surfaceDetail=vec4(h,snow,0.,-1.);
            colour=mix(colour,vec3(.63,.52,.32)*(.95+.16*variation.y),snow);
        }
        placed=centre+variation.x*placed;
        kind=17;
    } else if(kind>=40){
        surfaceDetail=vec4(tint.xy,float(kind-40)*2.,tint.z);
        if(kind>=43) surfaceDetail.x=(.01+.98*tint.x+velocity.x)*.25;
        colour=vec3(variation.x*.09+.91);
        mat2 rotation=mat2(variation.y,variation.z,-variation.z,variation.y);
        if(kind>=43) {
            // A regional card stands in for several crowns. Keep one quad
            // and one pair of texture reads, varying the repeated trees by
            // world root so they stay stable when the camera turns.
            float width=max(1.,velocity.y);
            // Reuse the flat pair for card constants. Interpolating a seed
            // by even one ULP can change a lane's hash when moving.
            particleInfo=vec2(round(width),fract(centre.x*.117+centre.z*.323));
            filmDetail.xy=vec2(tint.x,velocity.x);
            // Turn the group about its centre so a hillside viewed from
            // above does not resolve into horizontal rows. Single trees
            // still face the camera. The horizontal half extent is unchanged.
            float turn=width>1. ? (particleInfo.y-.5)*1.32 : 0.;
            if(velocity.y>0.) placed.xz=vec2(sqrt(1.-turn*turn),turn)*(placed.x*width);
            placed.z-=placed.y*velocity.z;
            if(kind==45 && material>45.){
                // Patch colour is anchored to the trunk in all colour,
                // shadow and magnified views. Keep the trunk foot fixed.
                float grove=sin(dot(centre.xz,vec2(.053,.086)))+
                            sin(dot(centre.xz,vec2(-.132,.053)));
                float warmth=.5+.17*grove+.30*(particleInfo.y-.5);
                colour*=material>45.375 ? mix(vec3(.58,.95,1.),vec3(1.22,.76,.62),warmth)
                                       : mix(vec3(.65,.78,.98),vec3(1.26,1.17,.81),warmth);
                placed.z-=placed.y*velocity.z*.70;
            }
        }
        placed.xz=rotation*placed.xz;
        placed=centre+variation.x*placed;
        surfaceNormal.xz=rotation*surfaceNormal.xz;
    }
    terrainNormal=surfaceNormal;
    if(snowLift.z>0. && weatherMap.z>0. && kind>=20 && kind<32 && attributes.z<0. && tint.r>1.05){
        float amount=coverDepth(placed.xz)*max(0.,1.+attributes.x);
        placed.y+=min(amount,snowLift.y)*snowLift.z*smoothstep(snowLift.x,snowLift.y,amount);
    }
    vec3 sx=normalize(cross(vec3(0,1,0),sun));
    vec3 sy=cross(sun,sx);
    if(mode==0){
        vec2 uv=vec2(dot(placed,sx),dot(placed,sy));
        gl_Position=vec4((uv-maps[layer].xy)/maps[layer].z,(maps[layer].w-dot(placed,sun))/600.,1.);
        return;
    }
    vec3 d=placed-eye;
    float depth=dot(d,forwardDir);
    gl_Position=vec4(dot(d,rightDir)/(halfFovTan*aspect),dot(d,up)/halfFovTan,
                     depth-.16,depth);
}
)GLSL";

constexpr auto fragment_source = R"GLSL(#version 330 core
noperspective in vec3 passCoord;
uniform vec3 rightDir,forwardDir;
flat in vec3 colour;

flat in int kind;
flat in vec2 particleInfo;
smooth in vec4 surfaceDetail;
smooth in vec4 compressed;
smooth in vec4 filmDetail;
flat in vec3 surfaceNormal;
smooth in vec3 terrainNormal;

uniform vec3 eye;
uniform int mode;
uniform vec3 pose;
uniform float lowReady;
uniform float muzzleFlash;
uniform sampler2D radiance;
uniform vec4 hotZone;
uniform float heatTime;
uniform sampler2DArrayShadow shadowMap;
uniform sampler2DArray terrainMaps;
uniform sampler2DArray stoneMaps;
uniform vec3 scanRange;
uniform vec3 scanSteps;
uniform vec3 scanSnow;
uniform sampler2DArray treeMaps;
out vec4 outputColour;
uniform vec3 sun;
uniform vec4 maps[2];
uniform bool shedLamps;
uniform bool woodland;
uniform vec3 airProfile;
uniform float sceneExposure;
uniform vec3 weatherMap;
uniform float foliageSnow;
uniform vec3 reliefDepth;
uniform vec3 stoneProfile;
uniform vec3 stoneRanges;
uniform vec3 wetLook;
uniform float rutFill;
uniform float grainStrength;
uniform vec4 canopySky[32];
uniform vec4 volumeData[4];
uniform vec4 daylight;
uniform vec4 lunar;
uniform vec4 phaseSun;
uniform vec3 waves;
uniform sampler2D lakeMap;
uniform vec4 lakeCoords,lakeHeights;
uniform vec4 seasonData[24];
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
uniform vec3 nightCaster;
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
uniform vec3 instrument;
uniform vec3 status;
uniform int hitCount;
uniform vec3 hits[80];
uniform sampler2D sheet;
uniform sampler2D opaqueDepth;
float linearDepth(float depth){
#ifdef VULKAN
    return .08/max(depth,1.e-9);
#else
    return .08/max(1.-depth,1.e-9);
#endif
}
uniform sampler2D turbulence;
vec2 eddy(vec2 p){
    vec2 f=fract(p);
    return textureLod(turbulence,(floor(p)+f*f*(3.-2.*f)+.5)/128.,0.).rg;
}
uniform int lightCount;
uniform vec4 ignition[4];
uniform vec4 lightTint[4];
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
// Use the same world-space footprint for adjacent material IDs. Keep
// derivatives outside per-material branches, including at tile seams.
vec3 groundMap(vec2 p,vec2 dx,vec2 dy,float scale,float layer){
    float stepSize=scale*1.8;
    return textureGrad(terrainMaps,vec3(p*scale,layer),dx*stepSize,dy*stepSize).rgb;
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
float bankHeight(vec4 field) {
    return lakeHeights.x+lakeHeights.y*dot(field.rg,vec2(256.,1.)/257.);
}
vec3 reflectedBank(vec3 world,vec3 ray,vec3 air) {
    vec2 base=(world.xz+lakeCoords.xy)*lakeCoords.z;
    // Distances are horizontal metres. Limit the step to 11 survey taps
    // to retain distant summits. Steep rays leave through the height bound.
    ray/=max(.001,length(ray.xz));
    vec2 dir=ray.xz*lakeCoords.z;
    float stride=lakeHeights.z;
    float lo=0.,hi=stride;
    for(int i=0;i<32;i++){
        vec2 q=base+dir*hi;
        float y=world.y+hi*ray.y;
        if(any(lessThan(q,vec2(0.))) || any(greaterThan(q,vec2(1.))) || y>lakeHeights.x+lakeHeights.y) break;
        vec4 field=textureLod(lakeMap,q,0.);
        if(bankHeight(field)>y){
            for(int j=0;j<4;j++){
                float t=.5*(lo+hi);
                vec4 next=textureLod(lakeMap,base+dir*t,0.);
                if(bankHeight(next)>world.y+ray.y*t){hi=t; field=next;}
                else lo=t;
            }
            q=base+dir*hi;
            float h=bankHeight(field);
            vec2 tap=vec2(lakeHeights.w,0.);
            vec3 n=normalize(vec3(h-bankHeight(textureLod(lakeMap,q+tap,0.)),lakeHeights.z,
                                  h-bankHeight(textureLod(lakeMap,q+tap.yx,0.))));
            float cover=smoothstep(.04,.6,field.b);
            vec3 crown=field.a>.5 ? vec3(.64,.45,.12) : vec3(.24,.41,.15);
            vec3 leaf=mix(vec3(.10,.20,.14),crown,abs(2.*field.a-1.));
            vec3 rock=mix(vec3(.43,.39,.34),vec3(.54,.48,.42),1.-smoothstep(.51,.96,n.y));
            vec3 albedo=mix(rock,leaf,cover);
            vec3 lit=linearColour(albedo)*(indirect(n)+keyLight()*max(0.,dot(n,keyDirection())));
            return mix(horizon(),lit,exp(-airProfile.x*hi*.54));
        }
        lo=hi;
        stride=min(stride+2.*lakeHeights.z,11.*lakeHeights.z);
        hi+=stride;
    }
    return air;
}
// All offsets are in fixed world metres. Limit displacement at grazing
// angles and keep the footprint of the unshifted surface throughout the search.
vec3 groundRelief(inout vec2 pos,vec2 dx,vec2 dy,vec3 v,float dist,float layer,float scale,float depth){
    float strength=1.-smoothstep(5.,15.,dist);
    if(strength>0. && depth>0.){
        int steps=int(mix(3.,10.,(1.-abs(v.y))*strength));
        vec2 stride=v.xz*(strength*depth/max(.28,abs(v.y))/float(steps));
        float previous=1.;
        for(int i=0;i<=steps;++i){
            vec3 tap=groundMap(pos,dx,dy,scale,layer);
            float gap=1.-tap.b-float(i)/float(steps);
            if(i==0 && gap<=0.) return tap;
            if(gap<=0.){
                if(i>0) pos+=stride*clamp(-gap/max(previous-gap,.0001),0.,1.);
                break;
            }
            previous=gap;
            pos-=stride;
        }
    }
    return groundMap(pos,dx,dy,scale,layer);
}
// Height only shifts the transition. Preserve both endpoints and a
// complete underlying material even if the two heights are identical.
float bedBlend(float weight,float height){
    return clamp(weight+4.*weight*(1.-weight)*height,0.,1.);
}
float materialRoughness=.8;
float roughness(){
    if(kind>=40 || (kind==2 && surfaceDetail.w>0.)) return materialRoughness;
    if(kind==39) return .12;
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
uniform int lampCount;
uniform vec4 lampData[96];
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
#ifdef VULKAN
layout(constant_id=0) const int family=0;
#else
const int family=0;
#endif
void main(){
    // Specialise the weather work away from ordinary Vulkan draws.
#ifdef VULKAN
    if(family==3){outputColour=mode==10 ? plume() : volumePass(); return;}
#else
    if(mode>=19 && mode<=21){ outputColour=volumePass(); return; }
#endif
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
#ifndef VULKAN
    if(mode==10){ outputColour=plume(); return; }
#endif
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
    bool terrainFace=((kind>=20 && kind<32) || (kind==13 && compressed.x>5.)) && (surfaceNormal.y>0. || (colour.r>1.875 && stoneRanges.x>0.));
    vec3 groundNormal=normalize((terrainFace || kind==5) ? terrainNormal : surfaceNormal);
    vec3 n=groundNormal;
    vec3 view=eye-world;
    if(!terrainFace && dot(n,view)<0.) n=-n;
    float dist=length(view);
    if(kind==15 || kind==92){outputColour=vec4(colour,1.);return;}
    vec3 albedo=family==0 ? surfaceColour() : colour;
    if(kind==5 && surfaceDetail.z>.5) albedo*=texture(sheet,surfaceDetail.xy).rgb;
    // Bias uses the receiver plane before any normal mapping. Derive it
    // in eye-relative coordinates to keep precision on large maps.
    vec3 receiver=normalize(cross(dFdx(relative),dFdy(relative)));
    vec3 worldDx=dFdx(world),worldDy=dFdy(world);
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
        float foam=(1.-smoothstep(.01,.34,depth))*smoothstep(.58,.94,fetch)
                  *smoothstep(.05,1.1,ripple.x+ripple.y)*waves.z;
        albedo=mix(albedo,vec3(.79,.83,.78),foam);
        if(pool) albedo=mix(albedo,vec3(.58,.66,.68),wet.w);
        puddle=1.-foam;
    }
    // Shared bed signal through colour, snow, and liquid coverage.
    float clods=0.,hollow=0.,gritHeight=0.;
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
                               frost ? .68 : (dry>.5 ? .74 : .88),frost ? .009 : .016);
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
        n=normalize(vec3(n.x*.32,1.,n.z*.32));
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
    bool terrain=kind>=20 && kind<32;
    // Use one filtered, world-anchored break line for snow and gravel.
    float margin=0.,slush=0.,pixel=fwidth(surfaceDetail.x);
    if(family!=2 && terrain){
        if(colour.g<0. && compressed.z<0. && compressed.w>0. && dist<64.)
            margin=(groundMap(p,dx,dy,.27,4.).r-.5)*.34*(1.-smoothstep(32.,64.,dist));
        float hold=1.+compressed.y;
        if(colour.g<0. && compressed.z<0.){
            float d=abs(surfaceDetail.x)-1.+margin;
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
            float lane=1.-smoothstep(.045,.14+pixel*.5,abs(abs(surfaceDetail.x)-compressed.w));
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
        float grain=groundMap(p,dx,dy,.68,0.).r;
        albedo=vec3(.82,.88,.94)*(.84+.28*grain);
        if(dist<20.){
            vec3 g=groundRelief(p,dx,dy,normalize(view),dist,9.,1.18,reliefDepth.z);
            if(grainStrength>0. && dist<6.){
                vec3 chips=groundMap(vec2(-p.y,p.x),vec2(-dx.y,dx.x),vec2(-dy.y,dy.x),3.7,9.);
                g+=grainStrength*.55*(1.-smoothstep(1.,6.,dist))*(chips-.5);
            }
            n=normalize(n+vec3(g.r-.5,0.,g.g-.5)*(.57*(1.-smoothstep(8.,20.,dist))));
            albedo*=.90+.18*g.b;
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
        float width=1.+surfaceDetail.y,d=abs(surfaceDetail.x);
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
                int id=int(surfaceDetail.z+.5)-1;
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
                vec3 g=groundRelief(p,dx,dy,normalize(view),dist,layer,1.18,depth);
                float gain=fine*min(1.,depth*50.);
                if(dist<6.){
                    vec3 chips=groundMap(vec2(-p.y,p.x),vec2(-dx.y,dx.x),vec2(-dy.y,dy.x),3.7,layer);
                    float focus=1.-smoothstep(1.,6.,dist);
                    g.rg+=.52*focus*(chips.rg-.5);
                    variation+=.26*gain*focus*(chips.b-.5);
                }
                n=normalize(n+vec3(g.r-.5,0.,g.g-.5)*(.76*gain));
                clods=gain*(g.b-.5);
                variation+=.32*clods;
                if(grainStrength>0. && colour.g<0. && dist<12.) {
                    float grainFade=grainStrength*(1.-smoothstep(4.,12.,dist));
                    vec3 grit=groundMap(p,dx,dy,2.23,10.);
                    n=normalize(n+vec3(grit.x-.5,0.,grit.y-.5)*grainFade*.55);
                    clods+=grainFade*(grit.b-.5);
                    variation+=grainFade*(grit.b-.5)*.56;
                }
            }
        }
        if(colour.g<0.){
            roadWeight=bedBlend(roadWeight,-clods);
            edgeWeight=bedBlend(edgeWeight,-clods);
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
            uv=vec2(bedBlend(uv.x,clods),bedBlend(uv.y,-clods));
            cover=mix(mix(plant.x,plant.y,uv.x),mix(plant.z,plant.w,uv.x),uv.y);
            materialRoughness=mix(mix(finish.x,finish.y,uv.x),mix(finish.z,finish.w,uv.x),uv.y);
            albedo=mix(mix(paint[0],paint[1],uv.x),mix(paint[2],paint[3],uv.x),uv.y);
        } else if(colour.g<0.) {
            int pairId=int(surfaceDetail.z+.5)-1;
            int centre=pairId%16, shoulder=pairId/16;
            // Local compaction and the authored rut share the existing
            // brightness channel. Weather controls whether it holds water.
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
                vec3 mud=groundMap(p,dx,dy,.88,5.);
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
            float group=.58*noise(p*.26)+.27*noise(p*1.1)+.15*noise(p*3.2);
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
        float relief=w.z>0. || w.y>0. ? groundMap(p,dx,dy,.27,4.).r : 0.;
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
        float snow=smoothstep(.04,.81+.78*slush,exposed)*smoothstep(.42,.9,n.y);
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
        vec3 frost=vec3(.82,.88,.94)*(.88+.17*albedo.r);
        if(snow>0. && dist<46.) frost*=.86+.28*groundMap(p,dx,dy,.68,0.).r;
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
        vec4 paint=textureGrad(treeMaps,uv,s,t);
        if(kind>=41 && paint.a<.5) discard;
        vec4 grain=textureGrad(treeMaps,uv+vec3(0,0,1),s,t);
        vec3 a=x*t.y-y*s.y,b=y*s.x-x*t.x;
        float inv=sign(s.x*t.y-s.y*t.x)*inversesqrt(max(1.e-18,max(dot(a,a),dot(b,b))));
        vec2 slope=grain.rg*2.-1.;
        n=normalize(n+inv*(a*slope.x+b*slope.y)*.8);
        albedo=paint.rgb*colour*(surfaceDetail.w*tone);
        materialRoughness=clamp(grain.b,.52,.95);
        if(kind>=41){
            // The outward top surface receives snow. Its underside stays dark.
            float snow=smoothstep(.40,.76,grain.a)*(kind>=43 ? .36 : smoothstep(.16,.8,n.y));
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
            reflected=sky(ray);
            if(kind==39 && lakeCoords.w>0. && surfaceDetail.z>=0. && ray.y>0. && grazing>.25){
                float amount=lakeCoords.w*smoothstep(.25,.5,grazing);
                reflected=mix(reflected,reflectedBank(world,ray,reflected),amount);
                fresnel=mix(fresnel,.035+.90*pow(grazing,3.),amount);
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
)GLSL";
} // namespace top::range
