#version 450
// tests/vulkan_shaders.py prepends this to both Ridge stages and checks
// the offsets against Params. Each member starts on a 16-byte boundary.
// Frame arrays are shared across views.
layout(std140,binding=0) uniform Region0 {
    layout(offset=0) vec4 maps[2];
    layout(offset=32) vec4 burstData[4];
    layout(offset=96) vec4 seasonData[24];
    layout(offset=480) vec4 canopySky[32];
    layout(offset=992) vec4 volumeData[4];
    layout(offset=1056) vec3 hits[80];
    layout(offset=2336) vec4 ignition[4];
    layout(offset=2400) vec4 lightTint[4];
    layout(offset=2464) vec4 injuries[6];
    layout(offset=2560) vec4 lampData[96];
};

// View data is reused across batches.
layout(std140,binding=10) uniform Region1 {
    layout(offset=0) bool shedLamps;
    layout(offset=16) bool woodland;
    layout(offset=32) vec3 airProfile;
    layout(offset=48) vec3 eye;
    layout(offset=64) vec3 anchor;
    layout(offset=80) vec3 scroll;
    layout(offset=96) vec3 lens;
    layout(offset=112) vec3 forwardDir;
    layout(offset=128) vec3 rightDir;
    layout(offset=144) float aspect;
    layout(offset=160) float halfFovTan;
    layout(offset=176) vec3 deviation;
    layout(offset=192) vec3 pose;
    layout(offset=208) float lowReady;
    layout(offset=224) float muzzleFlash;
    layout(offset=240) float muzzleDepth;
    layout(offset=256) vec3 sun;
    layout(offset=272) float burstTime;
    layout(offset=288) vec3 snowLift;
    layout(offset=304) vec3 grassMotion;
    layout(offset=320) float foliageSnow;
    layout(offset=336) vec3 weatherMap;
    layout(offset=352) vec4 hotZone;
    layout(offset=368) float heatTime;
    layout(offset=384) vec3 scanRange;
    layout(offset=400) vec3 scanSteps;
    layout(offset=416) vec3 scanSnow;
    layout(offset=432) float sceneExposure;
    layout(offset=448) vec3 reliefDepth;
    layout(offset=464) vec3 stoneProfile;
    layout(offset=480) vec3 stoneRanges;
    layout(offset=496) vec3 wetLook;
    layout(offset=512) float rutFill;
    layout(offset=528) float grainStrength;
    layout(offset=544) vec4 daylight;
    layout(offset=560) vec4 lunar;
    layout(offset=576) vec4 phaseSun;
    layout(offset=592) vec3 waves;
    layout(offset=608) vec4 lakeCoords;
    layout(offset=624) vec4 lakeHeights;
    layout(offset=640) vec3 nightCaster;
    layout(offset=656) vec3 instrument;
    layout(offset=672) vec3 status;
    layout(offset=688) int hitCount;
    layout(offset=704) int lightCount;
    layout(offset=720) int lampCount;
    layout(offset=736) vec3 flow;
    layout(offset=752) vec4 lakeMotion;
};

// Per-draw selectors.
layout(std140,binding=11) uniform Region2 {
    layout(offset=0) int mode;
    layout(offset=16) int layer;
};

// Fixed wave trains stay anchored in world space through a wind turn.
// Both stages interpolate the same pair, including across north-east.
vec2 waveAxis(int i){
    const float q=.70710678;
    const vec2 axis[8]=vec2[8](vec2(1,0),vec2(q,q),vec2(0,1),vec2(-q,q),
                               vec2(-1,0),vec2(-q,-q),vec2(0,-1),vec2(q,-q));
    return axis[i&7];
}
vec2 wavePhase(vec2 p,vec2 d){
    // 14.6 m and 8.6 m. Integer phase rates wrap exactly with the clock.
    return vec2(dot(p,d)*.43,dot(p,.68*d+.26*vec2(-d.y,d.x)))-lakeMotion.y*vec2(21.,27.);
}
