#pragma once
#include "infantry.hpp"
#include "rifle.hpp"

namespace top::range::infantry {
// A single camera-space transform drives the weapon, both grips and the
// removable magazine. The sight stays centred at full aim.
struct Handling {
    Frame rifle,mag,left,right;
};
inline Handling handling(const Player& p,const Rifle& gun) {
    float t=1-float(gun.loading)/Rifle::reloadTime;
    auto ramp=[&](float a,float b){ return ease((t-a)/(b-a)); };
    float roll=ramp(.02f,.25f)-ramp(.76f,1);
    float grip=ramp(.07f,.26f)-ramp(.74f,.94f);
    float away=ramp(.26f,.47f)-ramp(.54f,.74f);
    float low=p.lowered*(1-roll),a=-.79f*roll;
    Frame gunFrame=Frame{}.pitch(.73f*low);
    Vec pivot{0,-.07f,.18f};
    gunFrame.o=pivot-gunFrame.point(pivot)
              +Vec{.16f*(1-p.aim)+.065f*low,-.10f*(1-p.aim)-.085f*low,-p.kick*1.3f};
    // Cant about the receiver, exposing the magazine well on the left.
    Vec centre{0,-.09f,.32f};
    Vec fixed=gunFrame.point(centre);
    Vec x=gunFrame.x,y=gunFrame.y;
    gunFrame.x=x*std::cos(a)+y*std::sin(a);
    gunFrame.y=y*std::cos(a)-x*std::sin(a);
    gunFrame=gunFrame.turn(-.59f*roll);
    gunFrame.o=gunFrame.o+(fixed-gunFrame.point(centre))+Vec{-.02f,.114f,.123f}*roll;
    // Small motion around the muzzle leaves the camera and aimed sight still.
    Vec tip{0,-.07f,.72f},muzzle=gunFrame.point(tip);
    float phase=p.stride*2*pi,amount=length(p.gait)*(1-p.aim)*(1-roll);
    gunFrame=gunFrame.turn(.023f*amount*std::sin(phase)).pitch(.016f*amount*std::cos(2*phase));
    gunFrame.o=gunFrame.o+(muzzle-gunFrame.point(tip));
    Frame mag=gunFrame.at({0,-.19f*away,0});
    mag.o=mag.o+Vec{-.13f,-.29f,-.16f}*ease((away-.32f)/.68f);
    Frame left=gunFrame;
    left.o=blend(gunFrame.point({-.044f,-.122f,.47f}),mag.point({-.039f,-.21f,.346f}),grip)
           +Vec{-.057f,-.045f,0}*(4*grip*(1-grip));
    return {gunFrame,mag,left,gunFrame.at({.033f,-.184f,.217f})};
}

// Convert the upright body into view coordinates. Head pitch changes
// the view of the boots, never the orientation of the ground.
inline Frame bodyBase(const Player& p) {
    auto view=[&](Vec v){ return Vec{dot(v,p.viewRight()),dot(v,p.viewUp()),dot(v,p.look())}; };
    Vec side=p.lateral();
    return {view(p.feet-p.camera()),view(side),view({0,1,0}),view({side.z,0,-side.x})};
}
inline Pose bodyPose(const Player& p,const Handling& h) {
    Frame base=bodyBase(p);
    float crawl=ease((1.05f-p.eye)/.63f),bend=ease((1.68f-p.eye)/.63f);
    float phase=2*pi*p.stride,walk=length(p.gait);
    float swing=std::sin(phase), lift=std::cos(phase);
    Pose pose;
    pose.pelvis=base.at({0,.91f-.43f*bend-.29f*crawl,-.155f-.09f*bend-.585f*crawl});
    pose.chest=pose.pelvis.at({.31f*p.lean,.085f,-.15f-.025f*bend+.175f*crawl}).pitch(.18f*bend+1.12f*crawl);
    float leanAngle=p.lean*1.1f;
    pose.chest.y=pose.chest.y*std::cos(leanAngle)+base.x*std::sin(leanAngle);
    pose.chest.x=base.x*std::cos(leanAngle)-base.y*std::sin(leanAngle);
    for(int i:{0,1}) {
        float s=i ? 1.f : -1.f;
        float step=s*swing*(.285f-.09f*bend);
        float up=std::max(0.f,s*lift)*walk;
        Vec foot={s*(.135f+.07f*bend)+p.gait.x*step*.38f,
                  .105f+.112f*up+(p.grounded ? 0.f : .085f),
                  .125f-s*.056f+p.gait.z*step-1.76f*crawl};
        pose.boot[i]=base.at(foot).turn(s*.15f).pitch(.19f*up);
        Vec hip=pose.pelvis.point({s*.104f,0,0});
        // Lower the leading hip on a long stride to keep the foot in reach.
        float reach=length(hip-pose.boot[i].o);
        if(reach>.895f) hip=pose.boot[i].o+(hip-pose.boot[i].o)*(.895f/reach);
        Vec knee=hinge(hip,pose.boot[i].o,base.z+base.x*(s*(.56f-.29f*bend)),.448f);
        pose.thigh[i]=limb(hip,knee,base.x);
        pose.shin[i]=limb(knee,pose.boot[i].o,base.x);
        Vec shoulder=pose.chest.point({s*.2f,.43f,0});
        if (p.armed) {
            pose.hand[i]=i ? h.right : h.left;
            // Shoulders follow the weapon when sighting steeply up or down.
            shoulder={s*.235f,-.23f,-.075f};
        } else {
            Vec relaxed=shoulder+base.x*(s*.121f)-base.y*(.61f-.15f*bend)
                         +base.z*(.196f-.21f*s*swing*walk+.10f*bend);
            Vec reach=base.point({s*.26f,.087f+.08f*up,.31f-.18f*s*swing*walk});
            pose.hand[i]=base;
            pose.hand[i].o=blend(relaxed,reach,crawl);
        }
        Vec wrist=p.armed ? pose.hand[i].point({s*.016f,-.027f,-.055f}) : pose.hand[i].o;
        Vec pole=p.armed ? Vec{s*.5f,-1,.18f} : base.x*(s*.54f)-base.z-base.y*.35f;
        float arm=length(wrist-shoulder);
        if(arm>.687f) shoulder=wrist+(shoulder-wrist)*(.687f/arm);
        Vec elbow=hinge(shoulder,wrist,pole,.344f);
        Vec axis=p.armed ? Vec{1,0,0} : base.x;
        pose.sleeve[i]=limb(shoulder,elbow,axis);
        pose.forearm[i]=limb(elbow,wrist,axis);
    }
    return pose;
}

// Preserve the unposed coordinates so the fabric print stays on each limb.
struct BodyVertex { Vec pos,colour; float fabric; Vec pattern; };
struct FirstPerson {
    Mesh rifle=carbine(false),mag=magazine();
    std::array<Mesh,2> gloves;
    explicit FirstPerson(Model& builder) {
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
    }
    int build(const Model& model,const Player& p,const Rifle& gun,std::vector<BodyVertex>& mesh) const {
        mesh.clear();
        auto append=[&](const Mesh& part,const Frame& f) {
            for(const auto& v:part) {
                float fabric=v.colour==rgb(0x747559) ? 1.f : 0.f;
                mesh.push_back({f.point(v.pos),v.colour,fabric,v.pos});
            }
        };
        Handling h=handling(p,gun);
        Pose pose=bodyPose(p,h);
        const auto& parts=model.sections;
        append(parts[0],pose.pelvis);
        append(parts[1],pose.chest);
        for(int i:{0,1}) {
            int k=4+i*6;
            append(parts[k],pose.thigh[i]);
            append(parts[k+1],pose.shin[i]);
            append(parts[k+2],pose.boot[i]);
        }
        int lowerCount=int(mesh.size());
        for(int i:{0,1}) {
            int k=4+i*6;
            append(parts[k+3],pose.sleeve[i]);
            append(parts[k+4],pose.forearm[i]);
            append(p.armed ? gloves[i] : parts[k+5],pose.hand[i]);
        }
        if(p.armed) {
            append(rifle,h.rifle);
            append(mag,h.mag);
        }
        return lowerCount;
    }
};
} // namespace top::range::infantry
