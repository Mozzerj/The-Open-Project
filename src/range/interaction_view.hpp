// Presentation projects nearby actions and scroll choices onto the display.
// Session supplies the focused interaction and its world anchor so prompts follow their targets.
#pragma once
#include "session.hpp"

namespace top::range {
// Only the presentation needs a point. The accepted command still names a
// host, site and action and the simulation rechecks the interaction ray.
struct InteractionAnchor {
    Vec point{};
    enum Source { soldier,pack,crate,ground } source=soldier;
};
inline InteractionAnchor interactionAnchor(const InteractionFocus& focus,const Player& player,
                                            const Inventory& kit,const Queries& queries,Action action) {
    if(focus.anchor) return {*focus.anchor,action>=Action::dragPerson ? InteractionAnchor::soldier : InteractionAnchor::crate};
    auto eye=player.camera();
    auto& hit=focus.hit;
    Vec contact=eye+player.gaze()*hit.distance;
    auto& nearby=focus.nearby;
    if(action==Action::equipment && !nearby.hasSource()) {
        if(focus.crate()) {
            auto lid=queries.world.supplyAnchor.value_or(contact);
            Vec delta=lid-eye;
            float distance=infantry::length(delta);
            if(distance>.001f) {
                auto obstruction=queries.trace(eye,delta*(1/distance),distance);
                if(obstruction.distance<0 || obstruction.surface==Surface::crate)
                    return {lid,InteractionAnchor::crate};
            }
            return {contact,InteractionAnchor::crate};
        }
        // The ground panel groups all visible items. Pick the one nearest
        // the viewing axis without changing its order or transfer rights.
        float best=-1;
        Vec point=contact;
        for(int id:nearby.ids) {
            Vec p=kit.placement(id)+Vec{0,.045f,0};
            Vec delta=p-eye;
            float alignment=infantry::dot(player.gaze(),delta)/infantry::length(delta);
            if(alignment>best) { best=alignment; point=p; }
        }
        return {point,InteractionAnchor::ground};
    }
    InteractionAnchor result{contact};
    // A gear preview can refer to nearby ground items while the selected
    // treatment still belongs to a soldier with restricted inventory.
    if(nearby.sharedPack>=0) result.source=InteractionAnchor::pack;
    else if(!nearby.hasSource() && !nearby.ids.empty()) result.source=InteractionAnchor::ground;
    for(auto& body:queries.actors.bodies) if(body.handle==hit.body.target) {
        // Use the posed section centre, even when the reticle drifts across
        // it. Fall back to the visible contact if another part covers it.
        body.sections([&](infantry::Section section) {
            if(section.part!=hit.body.part || section.side!=hit.body.side) return;
            Vec point=section.joint.get().point(section.centre);
            Vec delta=point-eye;
            float distance=infantry::length(delta);
            if(distance<.001f) return;
            auto front=queries.trace(eye,delta*(1/distance),distance).body;
            if(front && front.target==body.handle && front.part==section.part && front.side==section.side)
                result.point=point;
        });
        break;
    }
    return result;
}

// Cached artwork excludes pose, wheel interpolation and progress.
struct InteractionPrompt {
    std::array<Action,5> rows{};
    Site site{};
    InteractionAnchor::Source source{};
    Finding result{};
    bool working{},self{};
    std::string detail{};
    bool operator==(const InteractionPrompt&) const = default;
};
inline InteractionPrompt promptFor(const Selector& selector,const Care& care,InteractionAnchor::Source source) {
    InteractionPrompt prompt;
    prompt.detail=selector.options.detail;
    prompt.site=selector.options.target.site;
    prompt.self=selector.options.target.host==Store::player;
    prompt.source=source;
    prompt.working=care.active();
    if(prompt.working) prompt.rows[2]=care.current.action;
    else {
        for(int i=0;i<5;++i) prompt.rows[i]=selector.relative(i-2);
        if(care.reportTicks && care.current.target==selector.options.target && care.current.action==selector.action())
            prompt.result=care.result;
    }
    return prompt;
}
} // namespace top::range
