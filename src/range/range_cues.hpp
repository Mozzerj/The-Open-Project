// audio_events.hpp and particles.hpp use this file to classify contact events for the visual and audio consumers.
// It uses contact_view.hpp to expose immutable impact events and track each consumer's progress.
#pragma once
#include "contact_view.hpp"

namespace top::range {
struct WeaponSounds {
    int shots{},emptyClicks{},removals{},insertions{};
    float muzzle=.72f;
};

// Fixture policy. A demonstration contact has no gameplay blast.
enum class Response { dirt, metal, body, blast };
inline Response responseFor(const Impact& hit) {
    if(hit.soldierId) return Response::body;
    if(hit.surface==Surface::demonstration) return Response::blast;
    if(hit.surface==Surface::panel || hit.surface==Surface::steel) return Response::metal;
    return Response::dirt;
}
} // namespace top::range
