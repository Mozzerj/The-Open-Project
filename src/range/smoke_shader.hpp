// Shared GLSL for Vulkan and GL. Integrate the parabolic density in closed
// form, then add lit turbulence without punching holes in gameplay cover.
#pragma once
namespace top::range {
constexpr auto smoke_source=R"GLSL(
uniform sampler3D curlField;
uniform vec3 flow;
vec4 plume(){
    if(lens.z>0. && length(gl_FragCoord.xy-lens.xy)>lens.z) discard;
    vec3 q=-surfaceNormal/surfaceDetail.xyz;
    vec3 d=passCoord/surfaceDetail.xyz;
    float k=length(d);
    d/=k;
    float mid=-dot(q,d);
    vec3 h=q+mid*d;
    float peak=1.-dot(h,h);
    if(peak<=0.) discard;
    float span=sqrt(peak);
    float depth=linearDepth(texelFetch(opaqueDepth,ivec2(gl_FragCoord.xy),0).r);
    float a=max(-span,-mid),b=min(span,depth*k-mid);
    if(b<=a) discard;
    float tau=surfaceDetail.w*(b-a)*(peak-(a*a+a*b+b*b)/3.)*length(passCoord)/k;
    if(tau<=0.) discard;
    vec3 pos=eye+passCoord*((mid+.5*(a+b))/k);
    vec3 uv=(pos-flow)*.18;
    vec4 roll=textureLod(curlField,uv,0.)-.5;
    float detail=textureLod(curlField,uv*3.7+roll.xyz*.28,0.).r-.5;
    float eddy=particleInfo.x*(roll.w+.48*detail);
    if(particleInfo.x<0.) {
        float tongue=clamp(.62+roll.w+detail*.53-(pos.y-eye.y-surfaceNormal.y)*.34/surfaceDetail.y,0.,1.);
        float alpha=(1.-exp(-tau*tongue))*tongue;
        vec3 fire=colour*vec3(1.,.42+tongue,.22+2.*tongue);
        return vec4(mix(fire,horizon(),particleInfo.y)*alpha,alpha);
    }
    // Curl affects scattered colour only. Sensor and eye opacity agree.
    float opacity=1.-exp(-tau);
    vec3 offset=(pos-eye-surfaceNormal)/surfaceDetail.xyz;
    float cover=max(0.,1.-dot(offset,keyDirection()));
    float direct=exp(-cover*surfaceDetail.w*.67);
    vec3 lit=indirect(vec3(0.,.5,0.))*.7+keyLight()*direct;
    for(int j=0;j<lightCount;++j){
        vec3 delta=ignition[j].xyz-pos;
        float r2=dot(delta,delta);
        float edge=max(0.,1.-r2*lightTint[j].w);
        lit+=lightTint[j].rgb*(.45*ignition[j].w*edge*edge/(1.+r2));
    }
    for(int j=0;j<lampCount;++j){
        vec4 left=lampData[3*j],right=lampData[3*j+1],axis=lampData[3*j+2];
        vec3 delta=pos-.5*(left.xyz+right.xyz);
        float r=dot(delta,delta);
        if(r<2500.) lit+=vec3(1.,.91,.75)*smoothstep(right.w,axis.w,dot(delta,axis.xyz)*inversesqrt(.001+r))*left.w/(9.+r);
    }
    return vec4(mix(colour*lit*(1.+eddy),horizon(),particleInfo.y)*opacity,opacity);
}
)GLSL";
}
