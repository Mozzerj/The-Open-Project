// frame.hpp and shapes.hpp use this file to define static and posed vertices for both renderers.
// It uses math.hpp to share vector operations, bounds and intersection tests.
#pragma once
#include "math.hpp"
#include <cstdint>
#include <vector>

namespace top::range {
struct Vertex { Vec pos, colour; float material; };
using Mesh = std::vector<Vertex>;
namespace infantry {
// Keep material coordinates local to the joint to prevent texture sliding.
struct BodyVertex { Vec pos,colour; float material; Vec pattern; };
}
} // namespace top::range
