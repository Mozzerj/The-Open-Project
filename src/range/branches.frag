#version 450
// The shadow pass tests branch opacity using the scene atlas. It cannot
// sample the active shadow attachment.
layout(location=0) in vec4 surfaceDetail;
layout(location=5) flat in int kind;
layout(binding=9) uniform sampler2DArray treeMaps;
void main(){
    if(kind<41) return;
    vec2 s=dFdx(surfaceDetail.xy),t=dFdy(surfaceDetail.xy);
    // Keep all four views distinct, as in the colour pass. The footprint
    // here comes from the light, independent of the viewer's distance.
    if(kind>=43){
        float keep=min(1.,.03125/max(1.e-6,max(length(s),length(t))));
        s*=keep;t*=keep;
    }
    if(textureGrad(treeMaps,surfaceDetail.xyz,s,t).a<.5) discard;
}
