#pragma once
#include "gear_models.hpp"
#include "projectiles.hpp"

namespace top::range {
using DynamicMesh=std::vector<infantry::BodyVertex>;
inline void soldierModel(DynamicMesh& out,const infantry::Model& model,const infantry::Body& body,
                         const Inventory& kit,const Mesh& undershirt) {
    const auto& p=body.joints;
    const auto& worn=body.kit;
    auto start=out.size();
    model.baseLayer(p,out);
    if(worn.shirt<0) infantry::appendSection(out,undershirt,p.chest);
    bool field=worn.shirt>=0 && kit.kind(worn.shirt)==Item::fieldUniform;
    for(auto i=start;i<out.size();++i) {
        auto& v=out[i];
        if(v.material!=10 && v.material!=11) continue;
        v.material=worn.shirt<0 ? 0 : field ? 11 : 10;
        v.colour=rgb(worn.shirt<0 ? 0x3f4844 : field ? 0x968362 : 0x747559);
    }
    auto attach=[&](int id,const infantry::Frame& joint) {
        if(id>=0) infantry::appendSection(out,gearModel(kit.kind(id),kit,id),joint);
    };
    for(int id:{worn.shirt,worn.vest,worn.bag}) attach(id,p.chest);
    attach(worn.head,p.head);
    attach(worn.eyes,p.head);
    attach(worn.radio,p.chest.at({-.165f,.35f,.136f}));
    attach(worn.rifle,p.weapon);
}
inline void groundModels(DynamicMesh& out,const Inventory& kit) {
    for(int i=0;i<kit.count();++i) {
        if(kit.where(i)!=Store::ground) continue;
        auto item=kit.kind(i);
        auto& mesh=gearModel(item,kit,i);
        auto orient=[item,socket=kit.info(i).socket](Vec p) {
            if(wearable(socket)) {
                float facing=socket==Store::ruck ? -1.f : 1.f;
                return Vec{p.x,p.z*facing,-p.y*facing};
            }
            return item==Item::rifle || item==Item::mag || item==Item::grip ||
                   item==Item::radio || item==Item::water ? Vec{-p.z,p.x,-p.y} : p;
        };
        Vec lo{10,10,10},hi{-10,-10,-10};
        for(auto& v:mesh) {
            auto p=orient(v.pos);
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
        auto offset=kit.placement(i)-Vec{(lo.x+hi.x)*.5f,lo.y-.003f,(lo.z+hi.z)*.5f};
        for(auto& v:mesh) out.push_back({offset+orient(v.pos),v.colour,14,v.pos});
    }
}
inline void tracerModels(DynamicMesh& out,const Projectiles& flight) {
    for(auto& r:flight.rounds) if(r.ticks && r.ammo==Ammo::tracer) {
        Vec tip=r.position,tail=tip-r.velocity*.003f;
        Vec side=infantry::unit(infantry::cross(r.velocity,{0,1,0}));
        Vec up=infantry::unit(infantry::cross(side,r.velocity));
        auto vertex=[&](Vec p){ out.push_back({p,{1,.43f,.12f},15,{}}); };
        for(Vec axis:{side,up}) {
            vertex(tail); vertex(tip+axis*.026f); vertex(tip-axis*.026f);
        }
        // End cap for a shooter looking almost directly along the path.
        vertex(tip+up*.03f); vertex(tip-up*.025f+side*.03f); vertex(tip-up*.025f-side*.03f);
    }
}
} // namespace top::range
