// First-person and inventory views share item geometry so equipped and loose items look consistent.
// Inventory identifies each definition. Session assets locate optional model files.
#pragma once
#include "inventory.hpp"
#include "session_assets.hpp"
#include "rigid_asset.hpp"
#include "model_colour.hpp"
#include "infantry.hpp"

namespace top::range {
// The world and inventory sample the same immutable local-space geometry.
inline Mesh looseModel(Item item) {
    infantry::Model m;
    constexpr unsigned web=0x968566,olive=0x696c4e,dark=0x282f30,metal=0x838e8e,glass=0x47767c;
    switch(item) {
    case Item::uniform: case Item::fieldUniform: {
        bool field=item==Item::fieldUniform;
        if(field) { m.fabric=0x968362; m.print=11; }
        m.jacket();
        m.shell({0,.486f,0},{{0,.116f,.088f},{.062f,.105f,.073f},{.062f,.092f,.063f}},field ? web : olive);
        m.box({0,.24f,.142f},{.016f,.42f,.016f},dark);
        for(float side:{-1.f,1.f}) {
            m.box({side*.096f,.32f,.13f},{.11f,.105f,.035f},field ? 0x806e50 : olive);
            m.box({side*.096f,.365f,.152f},{.12f,.034f,.014f},field ? web : 0x50553b);
            m.part.beam({side*.08f,.492f,.072f},{side*.02f,.409f,.152f},.032f,dark);
        }
        break;
    }
    case Item::vest: case Item::fieldVest: {
        auto tint=item==Item::vest ? 0x524e3c : 0x957a51;
        m.vestShell(tint);
        m.vestWebbing(tint);
        break;
    }
    case Item::pack: case Item::fieldPack:
        m.pack(item==Item::pack ? 0x524e3c : 0xa18a62);
        if(item==Item::fieldPack) for(float side:{-1.f,1.f}) {
            m.box({side*.179f,.252f,-.19f},{.072f,.234f,.115f},web);
            m.box({side*.18f,.32f,-.19f},{.08f,.027f,.123f},dark);
        }
        break;
    case Item::ammoBox:
        // Folded carton, overhanging lid, paper band and lot marks.
        m.box({},{.142f,.064f,.087f},0x877453);
        m.box({0,.026f,0},{.144f,.017f,.089f},0xb69c71);
        m.box({-.011f,0,.045f},{.096f,.042f,.002f},0xd4c9a8);
        m.box({-.011f,.035f,0},{.096f,.001f,.086f},0xd4c9a8);
        for(float y:{.011f,.005f,-.009f}) m.box({-.019f,y,.0465f},{.058f,.003f,.001f},dark);
        for(int i=0;i<6;++i) m.box({.013f+i*.003f,0,.0465f},{.0015f,.027f,.001f},dark);
        m.box({.053f,0,.045f},{.009f,.061f,.002f},olive);
        m.box({.053f,.035f,0},{.009f,.001f,.088f},olive);
        break;
    case Item::mag: return magazine();
    case Item::brake: return brakeMesh();
    case Item::grip: return gripMesh();
    case Item::reflex: return reflexMesh();
    case Item::helmet: m.helmet(0x524e3c); break;
    case Item::goggles: m.goggles(0x524e3c); break;
    case Item::radio:
        m.box({},{.08f,.15f,.046f},dark);
        for(float side:{-1.f,1.f}) m.box({side*.038f,0,0},{.009f,.158f,.05f},0x1b201e);
        for(int j=0;j<3;++j) for(int i=-1;i<=1;++i)
            m.box({i*.018f,.004f-j*.012f,.027f},{.014f,.008f,.005f},metal);
        m.box({0,.028f,.024f},{.06f,.038f,.006f},glass);
        m.box({-.026f,.122f,0},{.008f,.11f,.008f},dark);
        m.oval({.02f,.077f,0},{.013f,.018f,.013f},metal);
        for(int i=0;i<4;++i) m.box({0,-.036f-.01f*i,.024f},{.055f,.004f,.004f},olive);
        break;
    case Item::compass:
        m.oval({},{.047f,.015f,.047f},olive);
        m.oval({0,.009f,0},{.038f,.01f,.038f},0xc5c6ad);
        m.part.beam({-.02f,.02f,.02f},{.02f,.02f,-.02f},.006f,dark);
        m.part.beam({0,.021f,0},{.02f,.021f,-.02f},.007f,0xc24e34);
        break;
    case Item::water:
        m.shell({},{{-.1f,0,0},{-.096f,.068f,.046f},{.045f,.07f,.046f},
            {.078f,.049f,.036f},{.091f,.022f,.022f},{.091f,0,0}},olive);
        m.oval({0,.1f,0},{.03f,.019f,.03f},dark);
        for(float y:{-.052f,.025f}) m.oval({0,y,0},{.073f,.007f,.05f},web);
        break;
    case Item::tools:
        m.box({},{.27f,.122f,.15f},olive);
        m.box({0,.035f,0},{.278f,.012f,.155f},dark);
        m.box({0,.078f,0},{.103f,.012f,.023f},dark);
        for(float x:{-.045f,.045f}) m.box({x,.068f,0},{.012f,.025f,.023f},dark);
        for(float x:{-.086f,.086f}) m.box({x,.026f,.079f},{.024f,.04f,.009f},metal);
        break;
    case Item::aid:
        m.shell({},{{-.067f,0,0},{-.057f,.073f,.042f},{.032f,.081f,.047f},
            {.051f,.075f,.043f},{.06f,.066f,.035f},{.065f,0,0}},olive);
        m.oval({0,.044f,0},{.079f,.005f,.048f},dark);
        for(float x:{-.054f,.054f}) m.box({x,0,.034f},{.014f,.119f,.011f},web);
        m.box({0,0,.046f},{.062f,.062f,.006f},0xbab39a);
        for(float w:{.016f,.048f}) m.box({0,0,.05f},{w,.064f-w,.004f},0x823f32);
        break;
    case Item::pressure: case Item::seal:
        m.box({},{.109f,item==Item::seal ? .09f : .065f,item==Item::seal ? .012f : .042f},item==Item::seal ? metal : olive);
        m.box({0,0,item==Item::seal ? .007f : .022f},{.084f,.041f,.002f},0xdad4bd);
        for(float w:{.008f,.027f}) m.box({-.023f,0,item==Item::seal ? .009f : .024f},{w,.035f-w,.001f},0x863933);
        break;
    case Item::tourniquet:
        m.box({},{.04f,.114f,.025f},dark);
        m.box({0,.026f,.015f},{.044f,.023f,.008f},web);
        m.box({0,0,.022f},{.012f,.094f,.012f},0x171d1e);
        m.box({0,-.048f,0},{.04f,.014f,.026f},0xb5452e);
        break;
    case Item::splint:
        for(float x:{-.027f,0.f,.027f}) m.box({x,0,0},{.026f,.16f,.022f},web);
        for(float y:{-.047f,.047f}) m.box({0,y,0},{.085f,.02f,.025f},dark);
        break;
    case Item::dressing:
        m.shell({},{{-.055f,0,0},{-.055f,.032f,.032f},{.055f,.032f,.032f},{.055f,0,0}},0xded8bf);
        m.shell({},{{-.028f,.033f,.033f},{.028f,.033f,.033f}},web);
        break;
    case Item::finder:
        m.box({},{.095f,.04f,.076f},dark);
        for(float x:{-.047f,.047f}) {
            m.oval({x,0,0},{.036f,.039f,.082f},olive);
            for(float z:{-.057f,.057f}) m.oval({x,0,z},{.033f,.033f,.032f},dark);
            m.oval({x,0,.081f},{.024f,.024f,.011f},glass);
        }
        break;
    case Item::generic: m.box({},{.08f,.05f,.10f},olive); break;
    case Item::rifle: case Item::count: break;
    }
    return std::move(m.part.mesh);
}
// The icon and the dropped object share the same indexed wearable in its rest pose.
// Cache the expanded mesh only when a loose item is actually visible.
inline const SessionAssets::Wearable* fittedPart(const Inventory& kit,int id) {
    if(!installed || !kit.record(id)) return nullptr;
    auto& table=assets().apparel;
    auto key=size_t(kit.definition(id));
    return key<table.size() && table[key].part ? &table[key] : nullptr;
}
// An authored rigid item replaces its corresponding integrated clothing layer.
inline bool separateGear(const Inventory& kit,int id) {
    auto def=kit.record(id);
    return def && !def->model.empty() && !fittedPart(kit,id);
}
inline const Mesh& gearModel(Item item,const Inventory& kit,int id=-1) {
    if(id<0 && item==Item::rifle) id=kit.primary();
    if(auto def=kit.record(id);def && !def->model.empty()) {
        thread_local std::map<std::string,Mesh> models;
        thread_local std::uint64_t revision{};
        auto current=installed ? installed->revision : 0;
        if(current!=revision) {models.clear(); revision=current;}
        auto it=models.find(def->model);
        if(it==models.end()) {
            RigidAsset gear(def->model);
            auto& body=gear.parts.at("body").vertices;
            // Loose gear and inventory icons consume a colour-only mesh.
            // Resolve the linear factor before dropping the UV binding.
            if(gear.source) for(auto& v:body) {
                v.colour={modelSrgb(v.colour.x),modelSrgb(v.colour.y),modelSrgb(v.colour.z)};
                v.material=0;
            }
            it=models.emplace(def->model,std::move(body)).first;
        }
        return it->second;
    }
    if(auto part=fittedPart(kit,id)) {
        thread_local std::map<int,Mesh> items;
        thread_local std::uint64_t revision{};
        if(revision!=installed->revision) {items.clear();revision=installed->revision;}
        auto [it,fresh]=items.try_emplace(kit.definition(id));
        if(fresh) {
            auto& asset=*assets().wearer.asset;
            auto tint=rgb(part->tint);
            for(auto& p:asset.levels[0]) if(p.material==part->material)
                for(auto index:p.indices) it->second.push_back({p.vertices[index].position,tint,0});
        }
        return it->second;
    }
    static const auto loose=[] {
        std::array<Mesh,int(Item::count)> out;
        for(int i=0;i<int(Item::count);++i) out[i]=looseModel(Item(i));
        return out;
    }();
    if(item!=Item::rifle || !loose[int(item)].empty()) return loose[int(item)];
    static const auto rifles=[] {
        std::array<Mesh,16> out;
        for(int i=0;i<16;++i) {
            out[i]=carbine(i&1,i&2,true);
            if(i&4) appendMesh(out[i],loose[int(Item::brake)]);
            if(i&8) appendMesh(out[i],loose[int(Item::grip)]);
        }
        return out;
    }();
    if(id<0) id=kit.primary();
    auto f=kit.fittings(id);
    return rifles[(kit.seated(id)>=0)+2*f.reflex+4*f.brake+8*f.grip];
}
} // namespace top::range
