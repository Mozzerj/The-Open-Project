// actors.hpp and first_person.hpp use this file to transform the shared rig into player and camera poses.
// It uses world.hpp to resolve movement and terrain queries against static and live obstacles.
#pragma once
#include "world.hpp"
#include "animation.hpp"

namespace top::range::infantry {
// A single camera-space transform drives the weapon, both grips and the
// removable magazine. The sight stays centred at full aim.
struct Handling {
    Frame rifle,mag,left,right;
};
inline Frame weaponFrame(const Player& p,float settle,float lowered,const Fittings& parts) {
    const auto& fit=parts.fit;
    // Let the muzzle settle below the sightline. Keep the full low-ready
    // angle when sprinting or beside cover, including during a reload.
    float low=lowered+(1-lowered)*.14f*settle;
    Frame gunFrame=Frame{}.pitch(fit.angle*low);
    Vec pivot=fit.stock;
    gunFrame.o=pivot-gunFrame.point(pivot)
              +Vec{p.shoulderSide()*(fit.side*(1-p.aim)+.018f*low)-fit.sightX*p.aim,
                   -fit.drop*(1-p.aim)-.025f*low-fit.sightY*p.aim,-p.kick*1.3f};
    // Rotate walking sway around the stock. Full aim removes gait motion.
    Vec shoulder=gunFrame.point(pivot);
    float phase=p.stride*2*pi,amount=length(p.gait)*(1-p.aim)*(1-.6f*settle);
    if(amount>0) gunFrame=gunFrame.turn(.023f*amount*std::sin(phase)).pitch(.016f*amount*std::cos(2*phase));
    gunFrame.o=gunFrame.o+(shoulder-gunFrame.point(pivot));
    float sway=p.physical.sway(p.supported);
    if(sway!=0) {
        // Rotate around the eye so the sight tracks the simulated bore.
        Frame axis=Frame{}.pitch(sway);
        gunFrame={axis.point(gunFrame.o),axis.point(gunFrame.x),axis.point(gunFrame.y),axis.point(gunFrame.z)};
    }
    return gunFrame;
}
inline Handling handling(const Player& p,float reload,const Fittings& parts={}) {
    const auto& fit=parts.fit;
    float t=1-reload;
    auto ramp=[&](float a,float b){ return ease((t-a)/(b-a)); };
    float remove=1-.01f*fit.remove,insert=1-.01f*fit.insert;
    float settle=ramp(0,.21f)-ramp(.80f,1);
    float grip=ramp(.27f*remove,remove)-ramp(insert,insert+.77f*(1-insert));
    float away=ramp(remove,.49f)-ramp(.51f,insert);
    auto gunFrame=weaponFrame(p,settle,p.lowered,parts);
    Frame mag=gunFrame.at({0,-.19f*away,0});
    mag.o=mag.o+Vec{-.19f,-.18f,-.12f}*ease((away-.32f)/.68f);
    Frame left=gunFrame;
    auto support=parts.grip ? fit.rail : fit.support;
    left.o=blend(gunFrame.point(support),mag.point({-fit.mag.x,fit.mag.y,fit.mag.z}),grip)
           +Vec{-.103f,-.014f,.018f}*(4*grip*(1-grip));
    auto trigger=gunFrame.at({p.shoulderSide()*fit.trigger.x,fit.trigger.y,fit.trigger.z});
    if(p.physical.hands()==1) {
        trigger.o=blend(trigger.o,mag.point({p.shoulderSide()*fit.mag.x,fit.mag.y,fit.mag.z}),grip);
        if(p.physical.trigger()==1) left=trigger;
    }
    return {gunFrame,mag,left,trigger};
}

// Convert the upright body into view coordinates. Head pitch changes
// the view of the boots, never the orientation of the ground.
inline Frame bodyBase(const Player& p) {
    const Vec right=p.viewRight(),up=p.viewUp(),forward=p.look();
    auto view=[&](Vec v){ return Vec{dot(v,right),dot(v,up),dot(v,forward)}; };
    Vec side=p.lateral();
    return {view(p.feet-p.camera()),view(side),view({0,1,0}),view({side.z,0,-side.x})};
}
// Sample each sole separately. The collision cylinder can already be
// on the next tread while a trailing boot still rests on the lower one.
inline float soleOffset(const World& world,const Player& p,Vec foot,float yaw,float* pitch=nullptr) {
    Vec right=p.lateral(),ahead{right.z,0,-right.x};
    Vec ankle=p.feet+right*foot.x+ahead*foot.z;
    Vec along=ahead*std::cos(yaw)+right*std::sin(yaw);
    float highest=p.feet.y-.20f;
    for(float z:{-.07f,.04f,.15f}) {
        Vec q=ankle+along*z;
        float ground=world.terrain.ground(q.x,q.z);
        highest=std::max(highest,ground);
        if(pitch && z<0) *pitch=ground;
        if(pitch && z>.1f) *pitch=std::atan2(*pitch-ground,.22f);
        for(const auto& b:world.solids)
            if(b.hi.y>highest && b.hi.y<=p.feet.y+.22f &&
               q.x>=b.lo.x && q.x<=b.hi.x && q.z>=b.lo.z && q.z<=b.hi.z)
                highest=b.hi.y;
    }
    return std::min(.22f,highest-p.feet.y);
}
inline Pose bodyPose(const Player& p,const Handling& h,const World& world) {
    Frame base=bodyBase(p);
    float crawl=ease((1.05f-p.eye)/.63f),bend=ease((1.68f-p.eye)/.63f);
    float phase=2*pi*p.stride,walk=length(p.gait);
    const auto& action=p.crossing;
    float progress=action.active() ? float(action.tick)/action.duration : 0;
    float contact=ease((progress-.06f)/.19f)*(1-ease((progress-.44f)/.17f));
    float tuck=ease(progress/.32f)*(1-ease((progress-.58f)/.30f));
    auto local=[&](Vec worldPoint) {
        Vec v=worldPoint-p.camera();
        return Vec{dot(v,p.viewRight()),dot(v,p.viewUp()),dot(v,p.look())};
    };
    float swing=std::sin(phase), lift=std::cos(phase);
    auto& anatomy=person();
    auto& gait=anatomy.gait;
    float legReach=anatomy.leg.reach()-.001f,armReach=anatomy.arm.reach()-.001f;
    float speed=std::sqrt(length2(p.velocity.x,p.velocity.z));
    float cycle=p.stepCycle>0 && walk>0 ? p.stepCycle : gait.sample(gait.cycle,speed,bend,crawl);
    float clearance=gait.sample(gait.clearance,speed,bend,crawl);
    const float upright=gait.enabled && !action.active() && p.grounded && !p.cabin ? 1-bend : 0;
    const float weight=walk*upright;
    Pose pose;
    // Keep the hips behind the eyes by roughly a third of a boot length.
    float centre=std::lerp(-.155f,-.32f*anatomy.bootLength,upright);
    pose.pelvis=base.at({0,.91f-.43f*bend-.29f*crawl,centre-.09f*bend-.585f*crawl});
    pose.pelvis.o=pose.pelvis.o+base.y*(std::max(0.f,p.eye-1.68f)-.09f*ease((.42f-p.eye)/.14f));
    // Rotate the lower layer independently while the shoulders follow aim.
    float lag=p.turnLag*(1-crawl);
    float pivot=gait.turnLimit>0 ? std::abs(lag)/gait.turnLimit*(1-walk) : 0;
    float limp=(1-p.physical.leg[lift>0 ? 1 : 0])*std::abs(lift)*walk*(1-crawl);
    pose.pelvis.o=pose.pelvis.o-base.y*(.084f*limp);
    // Transfer weight towards the supporting boot. Keep the camera and
    // collision cylinder independent of this local adjustment.
    pose.pelvis.o=pose.pelvis.o-base.x*(gait.shift*weight*lift);
    pose.chest=pose.pelvis.at({.31f*p.lean,.085f+.04f*upright,-.15f-.025f*bend+.175f*crawl}).pitch(.18f*bend+1.12f*crawl);
    if(gait.enabled && !action.active()) {
        // The camera represents the eyes. Bring the shoulders under the
        // head when upright while leaving space for the rifle and stock.
        pose.chest.o=pose.chest.o+base.z*(.105f*(1-crawl));
        pose.chest=pose.chest.pitch(.135f*(1-crawl));
    }
    if(action.active()) {
        // Move the shoulders towards the supporting palm before the
        // trailing leg swings through. Leave the view horizon level.
        pose.chest=pose.chest.pitch(.37f*tuck);
        pose.chest.o=pose.chest.o+base.z*(.11f*tuck)-base.y*(.10f*tuck);
    }
    if(p.rescuing) pose.chest=pose.chest.pitch(p.lowCarry ? .27f : .14f);
    float leanAngle=p.lean*1.1f;
    pose.chest.y=pose.chest.y*std::cos(leanAngle)+base.x*std::sin(leanAngle);
    pose.chest.x=base.x*std::cos(leanAngle)-base.y*std::sin(leanAngle);
    if(gait.enabled && !action.active()){
        float brace=p.armed && !p.occupied() ? gait.brace*p.shoulderSide()*(1-bend) : 0;
        pose.chest=pose.chest.turn(brace+gait.twist*swing*walk*(1-p.aim)*(1-crawl));
    }
    pose.pelvis=pose.pelvis.turn(-lag-gait.hipTurn*weight*swing);
    float lower=0;
    for(int i:{0,1}) {
        float s=i ? 1.f : -1.f;
        float step=s*swing*(.285f-.09f*bend);
        float use=crawl>0 ? p.physical.leg[1-i] : .65f+.35f*p.physical.support();
        step*=use;
        float up=std::max(0.f,s*lift)*walk*use;
        // The support interval travels backwards at walking speed. Swing
        // returns the boot smoothly. One continuous direction handles diagonals.
        if(gait.enabled) {
            float phase01=p.stride+(i?.25f:.75f);
            phase01-=std::floor(phase01);
            float distance=std::min(cycle*.25f,.49f);
            step=distance*(phase01<.5f ? 2*ease(2*phase01)-1 : 3-4*phase01)*use;
        }
        Vec foot={s*(.135f+.07f*bend)+p.gait.x*step*(gait.enabled?.71f+.29f*gait.plant:.38f),
                  .105f+(gait.enabled?clearance:.112f)*up+(p.grounded ? 0.f : .085f),
                  .125f-s*.056f+p.gait.z*step-1.76f*crawl};
        if(upright>0){
            // Neutral feet share the hip centre. On the support half of the
            // cycle cancel forward travel even at the slow walk pace.
            float scale=1/std::max(walk,.8f);
            foot.x=std::lerp(foot.x,s*.5f*anatomy.stanceWidth+p.gait.x*step*scale,upright);
            foot.z=std::lerp(foot.z,centre+p.gait.z*step*scale,upright);
        }
        float yaw=s*.15f-lag;
        if(pivot>0 && !action.active()) {
            foot.z+=s*std::sin(lag)*.14f;
            if(s*lag>0) foot.y+=clearance*pivot*(1-pivot)*2;
        }
        float slope=0;
        if(p.grounded && crawl<1 && !p.cabin) {
            float rise=soleOffset(world,p,foot,yaw,&slope);
            if(!action.active()) lower=std::min(lower,rise*(1-up)*(1-crawl)*gait.plant);
            slope=gait.enabled ? std::clamp(slope,-gait.slope,gait.slope)*(1-up)*(1-crawl) : 0;
            foot.y+=rise*(1-crawl)-std::abs(std::sin(slope))*(slope>0?.07f:.15f);
        }
        pose.boot[i]=base.at(foot).turn(yaw).pitch(slope-.22f*s*swing*up);
        if(upright>0){
            Vec delta=pose.pelvis.point({s*anatomy.hipHalf,0,0})-pose.boot[i].o;
            float height=dot(delta,base.y);
            float available=legReach*legReach-dot(delta,delta)+height*height;
            if(available<height*height)
                lower=std::min(lower,(std::sqrt(std::max(0.f,available))-height)*upright);
        }
        if(action.active()) {
            float rise=ease((progress-(i ? .26f : .12f))/.21f);
            float release=ease((progress-(i ? .62f : .49f))/.18f);
            Vec plant=action.start+p.lateral()*(s*.14f)+Vec{0,.105f,0};
            Vec edge=action.edge+p.lateral()*(s*.14f)+action.direction*.085f+Vec{0,.11f,0};
            Vec ankle=blend(plant,edge,rise);
            ankle.y+=.12f*std::sin(pi*rise);
            if(action.kind!=Crossing::descend) {
                Vec contactFoot=blend(local(ankle),pose.boot[i].o,release);
                pose.boot[i].o=blend(pose.boot[i].o,contactFoot,ease(progress/.09f));
            }
        }
        if(p.boarding.portal>=0) {
            float t=float(p.boarding.ticks)/(p.boarding.portal>=2 ? 160 : 95);
            float phaseOffset=(p.boarding.leaving ? 1-t : t)-i*.12f;
            float weight=ease((phaseOffset-.14f)*5)*(1-ease((phaseOffset-.58f)*5));
            pose.boot[i].o=blend(pose.boot[i].o,local(p.boarding.step)+base.x*(s*.105f),weight);
        }
    }
    // Move both hips together before resolving either knee. Never drag the eye down.
    Vec offset=base.y*std::max(-.12f,lower);
    pose.pelvis.o=pose.pelvis.o+offset;
    pose.chest.o=pose.chest.o+offset;
    for(int i:{0,1}) {
        float s=i ? 1.f : -1.f;
        Vec hip=pose.pelvis.point({s*anatomy.hipHalf,0,0});
        // Exceptional poses such as climbing can still exceed anatomical reach.
        float reach=length(hip-pose.boot[i].o);
        if(reach>legReach) hip=pose.boot[i].o+(hip-pose.boot[i].o)*(legReach/reach);
        solveLeg(pose,i,hip,base.z+base.x*(s*(.56f-.29f*bend)),base.x);
        Vec shoulder=pose.chest.point({s*anatomy.shoulderHalf,.43f,0});
        bool holding=p.armed && !p.occupied() && !action.active() && !p.pulling() && p.physical.grip(1-i);
        if (holding) {
            pose.hand[i]=i ? h.right : h.left;
            // Let the clavicle follow steep sight lines. At walking pitch
            // both arms originate on the moving chest.
            float follow=ease((std::abs(p.pitch)-.35f)/.8f);
            shoulder=blend(shoulder,{s*(anatomy.shoulderHalf+.033f),-.23f,-.075f},follow);
        } else {
            Vec relaxed=shoulder+base.x*(s*.121f)-base.y*(.89f*armReach-.15f*bend)
                         +base.z*(.196f-.21f*s*swing*walk+.10f*bend);
            float reach=p.pulling() ? .62f : .31f;
            Vec crawlTarget=base.point({s*.26f,.087f+.08f*std::max(0.f,s*lift)*walk,reach-.18f*s*swing*walk});
            pose.hand[i]=base;
            if(!p.physical.grip(1-i))
                crawlTarget=base.point({s*.3f,.085f,-.54f});
            pose.hand[i].o=blend(relaxed,crawlTarget,crawl);
        }
        if(action.hands && p.physical.grip(1-i) && (action.hands==2 || 1-i==p.physical.trigger())) {
            Vec lip=action.edge+p.lateral()*(s*.21f)+action.direction*.055f+Vec{0,.052f,0};
            pose.hand[i].o=blend(pose.hand[i].o,local(lip),contact);
            pose.hand[i]=pose.hand[i].pitch(1.25f*contact);
        }
        if(p.boarding.portal>=0 && p.physical.grip(1-i)) {
            Vec reach=local(p.gripPoints[i])-shoulder;
            pose.hand[i].o=shoulder+reach*std::min(1.f,armReach/std::max(.001f,length(reach)));
        }
        if(p.rescuing || (p.gripping() && (p.grasp.hands==2 || 1-i==p.physical.trigger()))) {
            Vec reach=local(p.rescuing ? p.gripPoints[1-i] : p.grasp.point[1-i])-shoulder;
            pose.hand[i].o=shoulder+reach*(armReach/std::max(armReach,length(reach)));
        }
        Vec wrist=holding ? pose.hand[i].point({s*.016f,-.027f,-.055f}) : pose.hand[i].o;
        Vec pole=holding ? Vec{s*.5f,-1,.18f} : base.x*(s*.54f)-base.z-base.y*.35f;
        float arm=length(wrist-shoulder);
        if(arm>armReach) shoulder=wrist+(shoulder-wrist)*(armReach/arm);
        solveArm(pose,i,shoulder,wrist,pole,holding ? Vec{1,0,0} : base.x);
    }
    pose.weapon=p.armed && !p.occupied() && !action.active() && !p.pulling() ? h.rifle : pose.chest.at({.185f,.31f,-.23f}).pitch(1.52f);
    fracturePose(pose,p.physical,true);
    return pose;
}

// Convert the same movement rig to world joints for collision and
// other observers. Camera X is the opposite anatomical side.
inline Pose worldPose(const CharacterMotion& p,const World& world,float reload=0,const Fittings& parts={}) {
    if(p.seated) {
        Pose seated;
        auto head=Frame{p.camera()}.turn(pi-p.yaw+p.seatLook);
        seated.head=head.turn(-p.seatLook).pitch(-p.pitch);
        seated.pelvis=head.at({0,-.615f,-.08f});
        seated.chest=seated.pelvis.at({0,.07f,0});
        seated.weapon=seated.chest.at({.14f,.15f,.16f}).pitch(1.5f);
        for(int i=0;i<2;++i) {
            float side=i==0 ? 1.f : -1.f;
            seated.boot[i]=head.at({side*.15f,-.78f,.41f});
            solveLeg(seated,i,seated.pelvis.point({side*.10f,0,0}),head.z,head.x);
            seated.hand[i]=head.at({side*.15f,-.39f,.23f});
            solveArm(seated,i,seated.chest.point({side*.2f,.43f,0}),seated.hand[i].o,head.y*(-1),head.x);
        }
        return seated;
    }
    auto hands=handling(p,reload,parts);
    auto pose=bodyPose(p,hands,world);
    pose.head=Frame{};
    // Reuse the same view basis across all joints and axes.
    const Vec eye=p.camera(),right=p.viewRight(),up=p.viewUp(),forward=p.look();
    auto vector=[&](Vec v){ return right*v.x+up*v.y+forward*v.z; };
    auto convert=[&](Frame& f){
        f={eye+vector(f.o),vector(f.x)*(-1),vector(f.y),vector(f.z)};
    };
    for(auto* f:{&pose.head,&pose.chest,&pose.pelvis,&pose.weapon}) convert(*f);
    for(auto* pair:{&pose.thigh,&pose.shin,&pose.boot,&pose.sleeve,&pose.forearm,&pose.hand}) {
        std::swap((*pair)[0],(*pair)[1]);
        for(auto& f:*pair) convert(f);
    }
    if(p.turned()) pose.head={p.camera(),p.earAxis()*(-1),p.gazeUp(),p.gaze()};
    return pose;
}
} // namespace top::range::infantry
