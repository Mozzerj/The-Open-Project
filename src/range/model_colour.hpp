// Portraits and untextured equipment approximate glTF colours on the CPU.
// Match the sRGB base-colour views in the world renderers, leaving data maps alone.
#pragma once
#include <cmath>

namespace top::range {
inline float modelLinear(float encoded) {
    return encoded<=.04045f ? encoded/12.92f : std::pow((encoded+.055f)/1.055f,2.4f);
}
inline float modelSrgb(float linear) {
    return linear<=.0031308f ? linear*12.92f : 1.055f*std::pow(linear,1.f/2.4f)-.055f;
}
}
