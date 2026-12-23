#pragma once
#include "world.hpp"

namespace top::range {
struct Vertex { Vec pos, colour; float material; };
using Mesh = std::vector<Vertex>;
namespace infantry {
// Keep material coordinates local to the joint to prevent texture sliding.
struct BodyVertex { Vec pos,colour; float material; Vec pattern; };
}
} // namespace top::range
