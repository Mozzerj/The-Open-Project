// object_view.hpp and presentation.hpp use this file to place worn and dropped objects into the world view.
// It uses gear_models.hpp to supply the same local item geometry to inventory and world views.
#pragma once
#include "gear_models.hpp"

namespace top::range {
using DynamicMesh=std::vector<infantry::BodyVertex>;
// Local cuffs follow the same limb frames through movement and collapse.
inline Mesh support(bool leg,Action action) {
    infantry::Model m;
    float rx=leg ? .091f : .074f,rz=rx+.006f;
    if(action==Action::tourniquet) {
        rx+=.018f;
        rz+=.02f;
        m.shell({},{{-.256f,rx,rz},{-.205f,rx,rz}},0x292921);
        m.box({0,-.23f,rz},{.078f,.032f,.017f},0x46453a);
        m.box({.028f,-.23f,rz+.011f},{.016f,.031f,.005f},0x9f4426);
    } else if(action==Action::splint) {
        m.box({0,-.18f,-rz},{.059f,leg ? .35f : .29f,.016f},0x94784f);
        for(float y:{-.29f,-.09f}) m.shell({},{{y,rx,rz+.012f},{y+.025f,rx,rz+.012f}},0x403d31);
    } else {
        m.shell({},{{-.228f,rx-.009f,rz-.009f},{-.216f,rx,rz},{-.114f,rx+.002f,rz+.002f},
                    {-.105f,rx-.001f,rz-.001f}},0xccc5a7);
        m.shell({},{{-.186f,rx+.003f,rz+.003f},{-.16f,rx+.004f,rz+.004f}},0xafa98d);
    }
    return std::move(m.part.mesh);
}
// The cache belongs to one presentation, never to the authoritative character.
struct WardrobeCache {
    struct Entry {
        infantry::Kit kit;
        model::Look look;
        int owner{};
        std::uint64_t revision{},session{};
    };
    std::vector<Entry> rows;
    model::Look resolve(const infantry::Kit& worn,const Inventory& kit,int host) {
        auto& paths=assets();
        if(paths.identities.empty() || host>=0) return {};
        int owner=host==Store::player ? kit.localHost : host==kit.localHost ? Store::player : host;
        size_t index=size_t(-(owner+1));
        if(index>=paths.identities.size()) return {};
        if(rows.size()<=index) rows.resize(index+1);
        auto& entry=rows[index];
        if(entry.owner==owner && entry.kit==worn && entry.revision==kit.revision &&
           entry.session==installed->revision) return entry.look;
        entry={worn,paths.identities[index],owner,kit.revision,installed->revision};
        auto& look=entry.look;
        for(int id:{worn.shirt,worn.vest,worn.bag,worn.eyes,worn.radio,worn.head,
                    worn.trousers,worn.gloves,worn.boots,worn.facewear}) if(kit.record(id)) {
            auto& item=paths.apparel.at(kit.definition(id));
            if(!item.part) continue;
            look.parts[kit.info(id).socket.slot]=item.part;
            look.covered|=item.covers;
            if(item.underHair) look.parts[Store::facewear+2]=item.underHair;
        }
        return look;
    }
};
inline unsigned outfit(const infantry::Kit& worn,const Inventory& kit) {
    unsigned layers=model::body|model::head|model::hands;
    auto integrated=[&](int id){return id>=0 && !separateGear(kit,id);};
    layers|=!integrated(worn.shirt) ? model::base : kit.kind(worn.shirt)==Item::fieldUniform ? model::field : model::uniform;
    if(integrated(worn.head)) layers|=model::helmet;
    if(integrated(worn.eyes)) layers|=model::glasses;
    if(integrated(worn.vest)) layers|=model::vest;
    if(integrated(worn.radio)) layers|=model::radio;
    if(integrated(worn.bag)) layers|=model::pack;
    return layers;
}
inline void soldierModel(DynamicMesh& out,const infantry::Model& model,const infantry::Body& body,
                         const Inventory& kit,const Mesh& undershirt,bool skinned=false) {
    const auto& p=body.joints;
    const auto& worn=body.kit;
    auto attach=[&](int id,const infantry::Frame& joint) {
        if(id>=0 && (!skinned || id==worn.rifle || separateGear(kit,id))) infantry::appendSection(out,gearModel(kit.kind(id),kit,id),joint);
    };
    if(!skinned) {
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
    }
    for(int id:{worn.shirt,worn.vest,worn.bag}) attach(id,p.chest);
    attach(worn.head,p.head);
    attach(worn.eyes,p.head);
    attach(worn.radio,p.chest.at({-.165f,.35f,.136f}));
    attach(worn.rifle,p.weapon);
    for(int i:{0,1}) for(int leg:{0,1}) {
        Site site=leg ? (i ? Site::leftLeg : Site::rightLeg) : (i ? Site::leftArm : Site::rightArm);
        auto mask=body.applied[int(site)];
        if(!mask) continue;
        static const Mesh cuffs[2][3]{
            {support(false,Action::dress),support(false,Action::tourniquet),support(false,Action::splint)},
            {support(true,Action::dress),support(true,Action::tourniquet),support(true,Action::splint)}};
        auto lower=leg ? p.shin[i] : p.forearm[i];
        if(mask&(infantry::Patient::mark(Action::dress)|infantry::Patient::mark(Action::pressure)))
            infantry::appendSection(out,cuffs[leg][0],lower);
        if(mask&infantry::Patient::mark(Action::tourniquet))
            infantry::appendSection(out,cuffs[leg][1],leg ? p.thigh[i] : p.sleeve[i]);
        if(mask&infantry::Patient::mark(Action::splint)) infantry::appendSection(out,cuffs[leg][2],lower);
    }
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
} // namespace top::range
