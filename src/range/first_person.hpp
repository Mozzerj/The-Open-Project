// presentation.hpp and range.cpp use this file to draw the player's body and equipment in camera space.
// It uses gear_models.hpp to supply the same local item geometry to inventory and world views.
#pragma once
#include "gear_models.hpp"
#include "player_pose.hpp"

namespace top::range::infantry {
struct FirstPerson {
    Mesh rifle=carbine(false),bare=carbine(false,false),mag=magazine(),brake=brakeMesh(),grip=gripMesh();
    std::array<Mesh,2> gloves;
    Mesh undershirt,leftTrigger;
    explicit FirstPerson(Model& builder) {
        builder.jacket();
        undershirt.swap(builder.part.mesh);
        for(auto& v:undershirt) { v.colour=rgb(0x3f4844); v.material=0; }
        constexpr unsigned leather=0x514b3e,pad=0x302f28,cloth=0x787256,seam=0xa59975;
        for(int i:{0,1}) {
            float s=i ? 1.f : -1.f;
            builder.oval({0,0,-.006f},{.037f,.05f,.073f},leather);
            builder.oval({s*.018f,.002f,-.017f},{.025f,.045f,.052f},cloth);
            builder.oval({s*.012f,-.023f,-.063f},{.054f,.047f,.038f},pad);
            builder.box({s*.036f,-.014f,-.083f},{.041f,.033f,.018f},leather);
            for(int j=0;j<4;++j) {
                float d=(j-1.5f)*.022f;
                Vec knuckle=i ? Vec{.02f,d,.028f} : Vec{-.023f,-.018f,d};
                builder.oval(knuckle,{.021f,.014f,.016f},pad);
                if(i) {
                    builder.oval({-.006f,d,.04f},{.042f,.011f,.016f},leather);
                } else {
                    builder.oval({.037f,-.025f,d},{.06f,.016f,.011f},leather);
                    builder.oval({.083f,-.005f,d},{.014f,.031f,.011f},pad);
                    builder.box({-.037f,.002f,d},{.008f,.032f,.003f},seam);
                }
            }
            builder.oval({-s*.008f,.036f,.001f},{.022f,.02f,.064f},cloth);
            builder.oval({-s*.006f,.049f,.039f},{.019f,.012f,.024f},pad);
            gloves[i].swap(builder.part.mesh);
        }
        leftTrigger=gloves[1];
        for(auto& vertex:leftTrigger) vertex.pos.x=-vertex.pos.x;
    }
    int build(const Model& model,const World& world,const Player& p,float reload,std::vector<BodyVertex>& mesh,
              bool showMagazine=true,Fittings fittings={},const Inventory* kit=nullptr,bool skinned=false) const {
        mesh.clear();
        auto worn=[&](Store socket) {
            int id=kit ? kit->first(socket) : -1;
            return id<0 ? Item::count : kit->kind(id);
        };
        auto jacket=kit ? worn(Store::jacket) : Item::uniform;
        auto append=[&](const Mesh& part,const Frame& f) {
            auto start=mesh.size();
            appendSection(mesh,part,f);
            if(jacket!=Item::uniform) for(auto j=start;j<mesh.size();++j) {
                auto& v=mesh[j];
                if(v.material!=10) continue;
                if(jacket==Item::fieldUniform) { v.material=11; v.colour=rgb(0x968362); }
                else { v.material=0; v.colour=rgb(0x3f4844); }
            }
        };
        Handling h=handling(p,reload,fittings);
        Pose pose=bodyPose(p,h,world);
        const auto& parts=model.sections;
        if(!skinned) {
            append(parts[0],pose.pelvis);
            if(!kit || (jacket==Item::uniform && worn(Store::carrier)==Item::vest && worn(Store::ruck)==Item::pack)) {
                append(parts[1],pose.chest);
            } else {
                if(jacket==Item::count) append(undershirt,pose.chest);
                for(Store slot:{Store::jacket,Store::carrier,Store::ruck}) {
                    int id=kit->first(slot);
                    if(id>=0) append(gearModel(kit->kind(id),*kit),pose.chest);
                }
            }
            for(int i:{0,1}) {
                int k=4+i*6;
                append(parts[k],pose.thigh[i]);
                append(parts[k+1],pose.shin[i]);
                append(parts[k+2],pose.boot[i]);
            }
        }
        if(skinned && kit) for(Store slot:{Store::jacket,Store::carrier,Store::ruck}) {
            int id=kit->first(slot);
            if(separateGear(*kit,id)) append(gearModel(kit->kind(id),*kit,id),pose.chest);
        }
        int lowerCount=int(mesh.size());
        for(int i:{0,1}) {
            int k=4+i*6;
            if(!skinned) {
                append(parts[k+3],pose.sleeve[i]);
                append(parts[k+4],pose.forearm[i]);
            }
            bool holding=p.armed && !p.occupied() && !p.crossing.active() && !p.pulling() && p.physical.grip(1-i);
            auto& glove=!i && p.physical.trigger()==1 ? leftTrigger : gloves[i];
            if(!skinned || (holding && p.physical.hands()==2 && assets().wearer.sections.empty())) append(holding ? glove : parts[k+5],pose.hand[i]);
        }
        if(p.armed && !p.occupied() && !p.crossing.active() && !p.pulling()) {
            append(fittings.reflex ? rifle : bare,h.rifle);
            if(fittings.brake) append(brake,h.rifle);
            if(fittings.grip) append(grip,h.rifle);
            if(showMagazine) append(mag,h.mag);
        }
        if(p.turned()) {
            Vec right=p.viewRight(),up=p.viewUp(),forward=p.look();
            Vec x=p.earAxis(),y=p.gazeUp(),z=p.gaze();
            for(auto& vertex:mesh) {
                auto a=vertex.pos;
                auto v=right*a.x+up*a.y+forward*a.z;
                vertex.pos={dot(v,x),dot(v,y),dot(v,z)};
            }
        }
        return lowerCount;
    }
};
} // namespace top::range::infantry
