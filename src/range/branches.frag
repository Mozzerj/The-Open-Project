#version 450
// The shadow pass tests branch opacity using the scene atlas. It cannot
// sample the active shadow attachment.
layout(location=0) in vec4 surfaceDetail;
layout(location=5) flat in int kind;
layout(binding=9) uniform sampler2DArray treeMaps;
void main(){
    if(kind>=41 && texture(treeMaps,surfaceDetail.xyz).a<.5) discard;
}
