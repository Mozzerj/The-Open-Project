// frame.hpp and shapes.hpp use this file to define static and posed vertices.
// Landscape and SoilView also share the terrain material packing read by ridge.vert.
// It uses math.hpp to share vector operations, bounds and intersection tests.
#pragma once
#include "math.hpp"
#include <cstdint>
#include <vector>

namespace top::range {
struct Vertex { Vec pos, colour; float material; };
using Mesh = std::vector<Vertex>;
// Terrain IDs 20..31 have 19 exact fraction bits in a float. Keep ten for
// compressed snow (mm) and nine for wear, independent of tint and water depth.
// Wear ranges from -0.09 at displaced lips to 0.6464 on packed wheel lines.
inline float terrainMaterial(float id,int snow,float wear) {
    int mark=int(wear*512.f+512.5f)&511; // Negative wear wraps into the top quarter.
    return id+(std::clamp(snow,0,900)*512+mark)*(1.f/524288.f);
}
namespace infantry {
// Keep material coordinates local to the joint to prevent texture sliding.
struct BodyVertex { Vec pos,colour; float material; Vec pattern; };
}
} // namespace top::range
