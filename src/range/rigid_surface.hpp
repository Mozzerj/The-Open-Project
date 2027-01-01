// Vehicle presentation and both renderers borrow the same UVs and material
// ranges for a rigid section. Damage changes the positions, never the UVs.
#pragma once
#include "../content/model.hpp"

namespace top::range {
struct RigidSurface {
    const model::Asset* asset{};
    struct Span { unsigned first,count; model::Key material; };
    std::vector<Span> spans;
    std::vector<Vec> pattern;
};
// Dented surfaces join the CPU actor stream. Only textured runs need a
// binding there, so ordinary actors remain a single draw.
struct ActorSurface {
    unsigned first,count;
    const model::Asset* asset;
    model::Key material;
};
}
