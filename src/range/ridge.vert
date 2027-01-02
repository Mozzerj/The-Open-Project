// Vulkan scene and shadow passes. The build prepends uniforms.glsl for
// per-view transforms, shared lighting and draw selection.
layout(location=0) in vec3 position;
layout(location=1) in vec3 tint;
layout(location=2) in float material;
layout(location=3) in vec3 pattern;
// Fabric coordinates and soil wear vary across a triangle. Face colour,
// material ID and the posed normal stay constant.
layout(location=0) smooth out vec4 surfaceDetail;
layout(location=6) smooth out vec4 compressed;
layout(location=7) smooth out vec4 filmDetail;
layout(location=9) in vec3 faceNormal;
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
layout(location=1) flat out vec3 surfaceNormal;
layout(location=8) smooth out vec3 terrainNormal;

// Skin draws bind the current frame's three affine rows per joint in
// the unused opaque-depth slot. The regular surface stride stays unchanged.
layout(binding=3) uniform sampler2D opaqueDepth;

layout(location=4) in vec3 centre;
layout(location=5) in vec3 variation;
layout(location=6) in vec3 velocity;
layout(location=7) in vec3 extent;
layout(location=8) in vec3 style;
layout(location=2) flat out vec2 particleInfo;
layout(location=3) noperspective out vec3 passCoord;
layout(location=4) flat out vec3 colour;
layout(location=5) flat out int kind;

// Decode the same sparse weather lattice used in the material pass.
// The bed is static. Only significant loose cover raises the visible surface.
vec2 coverAt(ivec2 cell){
    int i=cell.y*12+cell.x;
    int sampleBits=int(seasonData[i/6][(i/2)%3])>>(12*(i%2));
    float v=float((sampleBits>>4)&15);
    return vec2(.01*(v+4.*max(0.,v-9.)),float(sampleBits&15)/15.);
}
vec2 coverState(vec2 pos){
    vec2 uv=clamp((pos+weatherMap.xy)*weatherMap.z+5.5,vec2(0.),vec2(10.9999));
    ivec2 c=ivec2(uv);
    vec2 f=fract(uv);
    return mix(mix(coverAt(c),coverAt(c+ivec2(1,0)),f.x),
               mix(coverAt(c+ivec2(0,1)),coverAt(c+ivec2(1,1)),f.x),f.y);
}
// The same root-relative deformation drives page blades and nearby clumps.
// Contact shadows keep the resting pose. The world buffers stay immutable.
void blade(inout vec3 point,vec2 root,float rise,float upright,float shade){
    vec2 state=weatherMap.z>0. ? coverState(root) : vec2(0.);
    float snow=min(1.,state.x/.09);
    float h=clamp(rise*3.,0.,1.);
    if(mode!=0 && h>0.){
        float gust=.56+.44*sin(dot(root,vec2(.64,.37))-grassMotion.z);
        point.xz+=grassMotion.xy*(gust*h*h*upright*(1.-.38*snow));
    }
    point.y-=rise*(.38*snow);
    surfaceDetail=vec4(h,snow,0.,-1.);
    colour=mix(colour*(1.-.24*state.y),vec3(.63,.52,.32)*shade,snow);
}
// Hash per quad, so both eyes and every refresh see the same particle.
float randomUnit(inout uint s){
    s^=s<<13; s^=s>>17; s^=s<<5;
    return float(s>>8)*(1./16777216.);
}
void project(){
    vec3 up=cross(rightDir,forwardDir);
    vec3 attributes=pattern;
    if(pageLayout==2u) attributes=vec3(0.);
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
        vec2 offset=mix(vec2(-16.,-47.),vec2(340.,47.),corners[gl_VertexIndex]);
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
        int i=gl_VertexIndex%6;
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
        vec2 uv=corners[gl_VertexIndex%6];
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
                bool chip=gl_VertexIndex<72;
                int slot=chip?gl_VertexIndex/12:gl_VertexIndex/6;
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
                    int i=gl_VertexIndex%12;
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
                    uint seed=uint(-style.x)+uint(gl_VertexIndex/6)*2654435761u;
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
        vec2 p=vec2(gl_VertexIndex==1?3.:-1.,gl_VertexIndex==2?3.:-1.);
        passCoord=mode==3 ? vec3(p*vec2(aspect,1.)/min(aspect,1.),0.) : forwardDir+halfFovTan*(p.x*aspect*rightDir+p.y*up);
        gl_Position=vec4(p,.999999,1.);
        return;
    }
    surfaceNormal=faceNormal;
    if(pageLayout!=0u){
        vec2 e=faceNormal.xy;
        surfaceNormal=vec3(e.x,1.-abs(e.x)-abs(e.y),e.y);
        float t=max(0.,-surfaceNormal.y);
        surfaceNormal.xz+=mix(vec2(t),vec2(-t),greaterThanEqual(e,vec2(0.)));
        surfaceNormal=normalize(surfaceNormal);
    }
    colour=tint;
    kind=int(material);
    // Props carry UV0 and a texture flag, cloth and paint carry local XYZ.
    // Other families unpack their own channels below. Skinning replaces the
    // third value (packed joint data) with the material's texture flag.
    bool localPattern=kind==5 || kind==10 || kind==11 || kind==32 || kind==33 || kind==36 || kind==37;
    surfaceDetail=localPattern ? vec4(attributes,0.) : vec4(0.);
    compressed=vec4(fract(material)/.09,attributes);
    filmDetail=vec4(0.);
    // terrainMaterial packs independent compressed snow and signed wear.
    if(kind>=20 && kind<32){
        float data=fract(material)*1024.;
        compressed.x=floor(data)/90.;
        float wear=fract(data);
        surfaceDetail.w=wear>.75 ? wear-1. : wear;
    }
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
    // Spare channels on natural, unpainted ground carry the vertical
    // distance to the wet line. Roads and mineral atlases own theirs.
    if(kind>=20 && kind<32 && tint.g>=0. && tint.r<=1.05 && attributes.z==0.){
        filmDetail.z=attributes.y;
        compressed.z=0.;
    }
    // Packed terrain carries snow/water/soil, no contact occlusion channel.
    if(material==13.5) surfaceDetail=vec4(tint,0.);
    if(kind>=20 && kind<32 && tint.g<0.){
        // RoadPaint uses the two existing channels for finite ends.
        // Keep signed lateral distance through the centre of a drive.
        if(tint.g<=-256.){
            surfaceDetail.xyz=vec3((fract(tint.b)-.5)*256.,floor(tint.b)/256.,(fract(-tint.g)-.5)*256.);
            float span=floor(-tint.g/256.);
            colour.g=span*256.-floor(-tint.g);
            colour.b=(span-2.)/32.;
            if(span>=2.) surfaceDetail.z*=.125;
        } else {
            surfaceDetail.xyz=vec3(tint.z,fract(-tint.g)*10.,0.);
            colour.g=ceil(tint.g-.0001);
            colour.b=-1.;
        }
    }
    if(kind>=20 && kind<32 && tint.g>=2.)
        surfaceDetail.xy=vec2((fract(tint.g)-.125)*2.,tint.b);
    if(mode==0 && (kind==14 || kind==15 || kind==39)){gl_Position=vec4(2.,2.,2.,1.);return;}

    vec3 placed=position;
    if(pageLayout==2u) placed=lattice(position.x);
    if(kind==39 && tint.z>=0. && lakeMotion.z>=0.){
        // Convert the label to weights before interpolation, so the border
        // between gravel and rock cannot invent intermediate materials.
        filmDetail.xy=vec2(tint.z==2.,tint.z==11.);
        int i=int(lakeMotion.x);
        float t=smoothstep(0.,1.,fract(lakeMotion.x));
        float exposure=tint.y;
        if(attributes.x>0.){
            uint code=uint(attributes.x-1.);
            // Fetch looks upwind, opposite the travelling wave.
            int k=i+4;
            float a=float((code>>(3*(k&7)))&7u);
            float b=float((code>>(3*((k+1)&7)))&7u);
            exposure=mix(a,b,t)/7.;
        }
        surfaceDetail.w=exposure;
        if(attributes.y>0. && lakeMotion.z>0. && lakeMotion.w>0. && tint.x>0.){
            vec2 delta=placed.xz-eye.xz;
            float gain=(1.-smoothstep(400.,2304.,dot(delta,delta)))*attributes.y;
            gain*=smoothstep(.05,1.3,tint.x)*min(1.,lakeMotion.z*exposure);
            if(gain>0.){
                vec2 h=mix(sin(wavePhase(placed.xz,waveAxis(i))),sin(wavePhase(placed.xz,waveAxis(i+1))),t);
                float rise=gain*lakeMotion.w*dot(h,vec2(.72,.28));
                placed.y+=rise;
                surfaceDetail.x+=rise;
            }
        }
    }
    if(kind<40 && (mode==0 || mode==1) && style.x<0.){
        mat3 basis=mat3(variation,velocity,extent);
        placed=centre+basis*position;
        surfaceNormal=sign(determinant(basis))*(basis*faceNormal);
    }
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
    } else if(kind==17 && material>=17.25){
        blade(placed,position.xz,(material-17.25)*4.,1.,1.);
    } else if(kind==50){
        mat2 rotation=mat2(variation.y,variation.z,-variation.z,variation.y);
        placed.xz=rotation*placed.xz;
        placed.y*=velocity.x;
        surfaceNormal.xz=rotation*surfaceNormal.xz;
        colour=tint*(.93+.13*variation.y);
        if(material>50.25) blade(placed,centre.xz,placed.y,velocity.x,.95+.16*variation.y);
        placed=centre+variation.x*placed;
        kind=17;
    } else if(kind>=40){
        // Only colour views can be between levels. Both representations
        // use the same whole-pixel origin, tied to the projected tree.
        float fade=velocity.y<0. ? -velocity.y : velocity.y==0. ? velocity.z : 0.;
        passCoord=vec3(0.,0.,fade);
        if(fade!=0.){
            // Anchor near the crown centre so approaching along the
            // sight line does not drag the pattern up from the roots.
            vec3 base=centre-eye;
            base.y+=clamp(-base.y,4.*variation.x,9.*variation.x);
            passCoord.xy=round(lens.xy+vec2(dot(base,rightDir),dot(base,up))*
                (lens.y/(halfFovTan*max(.1,dot(base,forwardDir)))));
        }
        particleInfo=vec2(0.);
        surfaceDetail=vec4(tint.xy,float(kind-40)*2.,abs(tint.z));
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
            particleInfo=vec2(tint.z<0. ? 0. : round(width),fract(centre.x*.117+centre.z*.323));
            filmDetail.xy=vec2(tint.x,velocity.x);
            // Turn the group about its centre so a hillside viewed from
            // above does not resolve into horizontal rows. Single trees
            // still face the camera. The horizontal half extent is unchanged.
            float turn=width>1. ? (particleInfo.y-.5)*1.32 : 0.;
            if(velocity.y!=0.){
                placed.xz=vec2(sqrt(1.-turn*turn),turn)*(placed.x*width);
                placed.z-=placed.y*velocity.z;
            }
            if(kind==45 && material>45.){
                // Patch colour is anchored to the trunk in all colour,
                // shadow and magnified views. Keep the trunk foot fixed.
                float grove=sin(dot(centre.xz,vec2(.053,.086)))+
                            sin(dot(centre.xz,vec2(-.132,.053)));
                float warmth=.5+.17*grove+.30*(particleInfo.y-.5);
                colour*=material>45.375 ? mix(vec3(.58,.95,1.),vec3(1.22,.76,.62),warmth)
                                       : mix(vec3(.65,.78,.98),vec3(1.26,1.17,.81),warmth);
                if(velocity.y!=0.) placed.z-=placed.y*velocity.z*.70;
            }
        }
        placed.xz=rotation*placed.xz;
        placed=centre+variation.x*placed;
        surfaceNormal.xz=rotation*surfaceNormal.xz;
    }
    terrainNormal=surfaceNormal;
    if(kind>=41 && kind<=46){
        // Anchor diffuse light and snow to the crown, keeping the actual
        // plane for receiver bias. Sprays can also carry the birch atlas.
        // A distant group represents many roots, never a single huge dome.
        vec2 outward=kind>=43 && tint.z>=0. ? vec2(0.) :
                     mat2(variation.y,variation.z,-variation.z,variation.y)*position.xz;
        terrainNormal=vec3(outward.x,1.2+.05*position.y,outward.y);
    }
    if(snowLift.z>0. && weatherMap.z>0. && kind>=20 && kind<32 && attributes.z<0. && tint.r>1.05){
        float amount=coverState(placed.xz).x*max(0.,1.+attributes.x);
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

void main(){
    project();
    // Place overlays at fixed depth. Map symmetric clip depth into Vulkan's [0,w].
    gl_Position.z=(mode==1||mode==4||mode==6||mode==7) ? .08 : .5*(gl_Position.z+gl_Position.w);
}
