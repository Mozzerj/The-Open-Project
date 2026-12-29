// actors.hpp and collapse.hpp use this file to resolve movement and terrain queries against static and live obstacles.
// It uses physical_objects.hpp to represent movable boxes, hinges and their collision tests.
#pragma once
#include "bindings.hpp"
#include "animation.hpp"
#include "physical_objects.hpp"
#include "mission_script.hpp"
#include "traversal.hpp"
#include "forest.hpp"
#include "track_world.hpp"
#include "landmarks.hpp"
#include <span>
#include <vector>

namespace top::range {
struct Terrain {
    float (&node)(int,int);
    float limit;
    Soil* soil{};
    int originX{},originZ{};
    bool streamed{};
    const Landmarks* landmarks{};
    Snapshot snapshot{};
    const SoilMap* surveyBed{};
    const Track* track{};

    template<class F> void nearby(Vec p,F emit,float radius=.32f) const {
        BindingScope scope(snapshot ? snapshot : installed);
        if(landmarks) landmarks->nearby(p,emit);
        if(!surveyBed || !surveyBed->rocks) return;
        if(auto& w=surveyBed->cliff; w && w->contains(p.x,p.z))
            w->spans(p.x,p.z,[&](float a,float b){emit(Box{{p.x,a,p.z},{p.x,b,p.z}});});
        auto& rocks=*surveyBed->rocks;
        float r=24+radius;
        rocks.visit(p.x-r,p.z-r,p.x+r,p.z+r,[&](const RockBlock& b){
            float first=-std::abs(b.tilt),last=b.height+std::abs(b.tilt);
            Vec foot{p.x,b.base.y,p.z},up{0,1,0};
            if(b.clip(rocks.shapes[b.shape],foot,up,first,last,radius))
                emit(Box{foot+up*first,foot+up*last});
        });
    }
    bool contains(float x,float z,float margin=0) const {
        return std::max(std::abs(x+originX),std::abs(z+originZ))+margin<=limit;
    }
    // Match the two triangles emitted per two-metre cell, including negative cells.
    Vec gradient(Vec p,float d=.08f) const {
        return {(ground(p.x+d,p.z)-ground(p.x-d,p.z))/(2*d),0,
                (ground(p.x,p.z+d)-ground(p.x,p.z-d))/(2*d)};
    }
    float ground(float x, float z) const {
        BindingScope scope(snapshot ? snapshot : installed);
        if(track) return track->sample(x,z).y;
        if(surveyBed && surveyBed->cliff && surveyBed->cliff->contains(x,z))
            return surveyBed->cliff->spans(x,z,[](float,float){});
        if(soil && soil->area.contains(x,z)) return soil->ground(x,z);
        int i = int(std::floor(x/2))*2, j = int(std::floor(z/2))*2;
        float a = (x-i)/2, b = (z-j)/2;
        auto l = node(i,j), r = node(i+2,j+2);
        float base=a >= b ? l*(1-a)+node(i+2,j)*(a-b)+r*b
                      : l*(1-b)+node(i,j+2)*(b-a)+r*a;
        if(surveyBed && !surveyBed->bedDetails.empty())
            base+=surveyBed->centreCut(i,j)*SoilMap::centreWeight(x-i,z-j);
        if(surveyBed) base-=surveyBed->initialWear(x,z);
        return soil ? base-soil->depression(x,z) : base;
    }
};
enum class Access { denied,backpack,full };
enum class Subject { hostile,friendly,surrendered,unconscious,dead };
struct EquipmentRules {
    std::array<Access,5> permissions{Access::denied,Access::backpack,Access::full,Access::full,Access::full};
    Access operator()(Subject s) const { return permissions.at(int(s)); }
};
// Idealised solar hours on the range's 100 Hz mission clock.
struct DayCycle {
    float start=12, hoursPerSecond{},azimuth{};
    float sample(std::int64_t tick) const {
        return float(std::fmod(start+double(tick)*.01*hoursPerSecond,24.));
    }
};
namespace nav {struct Atlas;}
// Public mission rules. A missing definition leaves training and campaign
// sessions on their existing lifecycle.
struct Reinforcements {
    std::array<std::vector<Vec>,2> spawns;
    int delay{},retry{},body{},abandoned{},assist{},credit{},kill{},penalty{};
    float exclusion{};
    bool surrender{};
};
// Local mission contract. Coordinates use the same metres as roster and vehicle spawns.
struct ResponsePlan {
    struct Site {
        Vec point;
        std::string label;
        float injury{},bleed{},wetWeight{},nightWeight{};
    };
    std::vector<Site> sites;
    unsigned medic{},patient{},seed{};
    int medicSeat{},patientSeat{},settle{},unload{},interval{};
    Vec base,hospital;
    float padRadius{},fuelRate{},chargeRate{},reach{},spacing{},wait{};
};
struct World {
    std::shared_ptr<const ResponsePlan> response;
    Vec breeze{};
    std::shared_ptr<const Reinforcements> replacements;
    DayCycle daylight{};
    bool preview{};
    std::shared_ptr<const MissionProgram> script;
    std::shared_ptr<const std::string> initialProgress;
    // A small deterministic mission timeline. Only validated actions cross
    // this boundary. No file, process or native access during simulation.
    struct Order {
        enum Target { infantry,simulation } target;
        int tick;
        bool enabled;
    };
    std::shared_ptr<const std::vector<Order>> timeline;
    EquipmentRules equipment;
    std::optional<Vec> supplyAnchor;
    bool vehicles{},externalCamera{},rangeActors=true;
    ControlPolicy control{};
    Forest forest;
    Vec start{0,0,18};
    float heading{};
    Truck initialVehicle{};
    std::shared_ptr<const std::vector<Truck>> spawns;
    std::span<const Truck> otherVehicles{};
    const Truck* truck{};
    bool injuryDrill{};
    bool basicCare=true;
    bool casualty{};
    Terrain terrain;
    SoilArea soilArea;
    const Snapshot& definitions() const {return terrain.snapshot;}
    explicit World(Terrain surface) : terrain(std::move(surface)) {
        if(!terrain.snapshot) terrain.snapshot=installed;
    }
    std::vector<Box> solids;
    std::vector<std::array<Vec,3>> roadMesh;
    // Large immutable terrain stays shared when a tick binds dynamic objects.
    std::shared_ptr<const std::vector<std::array<Vec,3>>> landscape;
    Objects initial;
    std::shared_ptr<const nav::Atlas> navigation;
    ObjectView dynamic{}; // Non-owning, bound only during the simulation tick.
    static bool overlaps(Vec p,const Box& b) {
        float dx=p.x-std::clamp(p.x,b.lo.x,b.hi.x);
        float dz=p.z-std::clamp(p.z,b.lo.z,b.hi.z);
        return length2(dx,dz)<.32f*.32f;
    }
    bool clear(Vec p, float height) const {
        if(truck && truck->touches(p,height)) return false;
        for(auto& v:otherVehicles) if(v.touches(p,height)) return false;
        if (!terrain.contains(p.x,p.z)) return false;
        for(auto& o:dynamic) if(o.touches(p,height)) return false;
        bool blocked=false;
        terrain.nearby(p,[&](const Box& b){
            blocked|=p.y<b.hi.y && p.y+height>b.lo.y && overlaps(p,b);
        });
        if(blocked) return false;
        for (const auto& b : solids)
            if (p.y<b.hi.y && p.y+height>b.lo.y && overlaps(p,b)) return false;
        return true;
    }
    float support(Vec p,float ceiling) const {
        float floor=terrain.ground(p.x,p.z);
        terrain.nearby(p,[&](const Box& b){
            if(b.hi.y>floor && b.hi.y<=ceiling && overlaps(p,b)) floor=b.hi.y;
        });
        for (const auto& b:solids)
            if (b.hi.y>floor && b.hi.y<=ceiling && overlaps(p,b)) floor=b.hi.y;
        for(auto& o:dynamic) {
            float top=o.center.y+o.half.y;
            if(top>floor && top<=ceiling && o.touches({p.x,o.center.y,p.z},.1f)) floor=top;
        }
        return floor;
    }
    // Only a horizontal surface under the fore-end can carry the load.
    bool rifleRest(const Player& p) const {
        if(!p.grounded || length2(p.velocity.x,p.velocity.z)>.01f) return false;
        Vec probe=p.camera()+p.look()*.48f+p.viewRight()*(.16f*p.shoulderSide()*(1-p.aim))
                  -p.viewUp()*(.17f-.10f*p.aim);
        auto fits=[&](float top){ return probe.y>=top+.035f && probe.y<=top+.36f; };
        for(auto& o:dynamic) if(o.sleeping && fits(o.center.y+o.half.y) && o.touches({probe.x,o.center.y,probe.z},.1f,.01f)) return true;
        if(fits(terrain.ground(probe.x,probe.z))) return true;
        for(const auto& b:solids)
            if(probe.x>=b.lo.x && probe.x<=b.hi.x && probe.z>=b.lo.z && probe.z<=b.hi.z && fits(b.hi.y))
                return true;
        return false;
    }
    void updateLean(Player& p,unsigned keys,bool running,std::span<const Box> people={}) const {
        int side=int(bool(keys&leanRight))-int(bool(keys&leanLeft));
        float reach=p.eye<1.f ? .16f : .43f;
        if(!side && !p.rescuing && (keys&(fineLeft|fineRight))) {
            side=int(bool(keys&fineRight))-int(bool(keys&fineLeft));
            reach*=.4f;
        }
        float target=p.grounded && !running ? side*reach : 0;
        float next=p.lean+std::clamp(target-p.lean,-.025f,.025f);
        if (std::abs(next)<.0001f) { p.lean=0; return; }
        // Sweep from the new centre every tick, including turns and stance
        // changes. Testing just the endpoint can put the eye past thin cover.
        Vec origin=p.uprightView(),dir=p.lateral()*(next<0 ? -1.f : 1.f);
        constexpr Vec padding{.18f,.13f,.18f};
        // Invert the arc to intersect the vertical and horizontal
        // intervals. A low sill only blocks once the head dips far enough.
        auto arcDistance=[](float drop) {
            return std::sqrt(drop*(2*Player::pivot-drop));
        };
        float distance=std::abs(next);
        float maxDrop=Player::dip(next);
        auto sweep=[&](const Box& b) {
            float first=origin.y-padding.y-b.hi.y,last=origin.y+padding.y-b.lo.y;
            if (last<0 || first>maxDrop) return;
            float begin=first>0 ? arcDistance(first) : 0;
            float end=last<maxDrop ? std::min(distance,arcDistance(last)) : distance;
            Box bounds{b.lo-padding,b.hi+padding};
            bounds.lo.y=bounds.hi.y=origin.y;
            float entry=boxEntry(bounds,origin,dir,end,begin);
            if (entry>=0) distance=entry;
        };
        terrain.nearby(origin,sweep);
        for(const auto& b:solids) sweep(b);
        for(auto& o:dynamic) {
            float t=o.trace(origin,dir,distance,0,.18f);
            if(t>=0) distance=t;
        }
        for(const auto& b:people) sweep(b);
        p.lean=std::copysign(distance,next);
    }
    bool tick(CharacterMotion& p, Input in,std::span<const Box> people={},float loadKg=0,bool footprints=true) const {
        if (in.keys & ~validKeys) return false;
        if (in.keys&reset) { p=Player{}; p.feet=start; p.yaw=heading; return true; }
        if(p.riding || p.aboard()) return true;
        if(!p.crossing.active()) {
            if(in.selectRifle) p.armed=true;
            if(in.selectOptics) p.armed=false;
        }
        p.observing=in.observing && !p.armed && !in.freeLook && !p.turned();
        const auto& profile=infantry::person().gait;
        float oldYaw=p.yaw;
        const float sensitivity=.0022f/(p.observing ? Player::zoom : p.viewScale());
        if(in.freeLook || p.crossing.active()) {
            p.headYaw=std::clamp(p.headYaw+in.mx*.0022f,-1.72f,1.72f);
            p.headPitch=std::clamp(p.headPitch-in.my*.0022f,-.88f,.88f);
        } else {
            p.headYaw-=std::clamp(p.headYaw,-.105f,.105f);
            p.headPitch-=std::clamp(p.headPitch,-.075f,.075f);
            p.yaw=std::remainder(p.yaw+in.mx*sensitivity,6.2831853f);
            p.pitch=std::clamp(p.pitch-in.my*sensitivity,-1.49f,1.49f);
        }
        // The view turns immediately. Hips catch up within a bounded angle.
        if(profile.turnLimit>0 && p.grounded && !p.crossing.active()) {
            float lag=std::remainder(p.turnLag+p.yaw-oldYaw,6.2831853f);
            float rate=length2(p.velocity.x,p.velocity.z)>.04f ? .09f : .035f;
            p.turnLag=std::clamp(lag-std::clamp(lag,-rate,rate),-profile.turnLimit,profile.turnLimit);
        } else p.turnLag=0;
        auto k=in.keys;
        const auto& limits=p.physical;
        p.impact=0;
        if(p.stumble) { --p.stumble; k=prone; p.recovering=true; }
        if(p.rescuing) { in.traverse=false; k&=~(jump|sprint|prone|leanLeft|leanRight); }
        if(in.traverse && !p.stumble && !p.sliding && !p.crossing.active()) p.crossing=planCrossing(*this,p,loadKg,people);
        if(p.crossing.active()) {
            auto& t=p.crossing;
            auto [at,eye]=t.sample(float(t.tick+1)/t.duration);
            bool anchored=std::abs(support(t.edge,t.edge.y+.01f)-t.edge.y)<.01f;
            bool landing=std::abs(support(t.end,t.end.y+.01f)-t.end.y)<.01f;
            if(anchored && landing && limits.stand() && limits.hands()>=t.hands && passage(*this,p,at,eye,people)) {
                p.velocity={};
                p.grounded=false;
                p.gait={};
                p.stepOffset=p.lean=0;
                p.feet=at;
                p.eye=eye;
                p.observing=false;
                if(++t.tick>=t.duration) {
                    p.feet=t.end;
                    p.grounded=true;
                    t={};
                }
                return true;
            }
            // A new blocker or lost grip releases the last valid pose
            // to the usual fall solver. Never teleport to the far side.
            t={};
            p.grounded=false;
            k=0;
        }
        if(!limits.stand()) {
            k|=prone;
            p.recovering=true;
        }
        if(p.recovering && limits.stand()) k&=~(jump|sprint);
        if(!limits.athletic()) k&=~(jump|sprint);
        // Ctrl alone is momentary. A wheel adjustment persists on release.
        if((k&crouch) || in.stanceSteps) {
            if(in.stanceSteps) p.adjusting=true;
        } else {
            if(p.ctrlHeld && !p.adjusting) p.stance=7;
            p.adjusting=false;
        }
        p.ctrlHeld=(k&crouch)!=0;
        if(in.stanceSteps) p.stance=std::clamp(p.stance+std::clamp(in.stanceSteps,-8,8),0,8);
        if(in.keys&prone) p.stance=7;
        int requested=(k&prone) ? 1 : (k&crouch) && !p.adjusting ? 4 : p.stance;
        if(!limits.athletic()) requested=std::min(requested,7);
        if(p.rescuing) requested=p.lowCarry ? 4 : 7;
        float eye=p.heights[requested];
        // Anticipate a low passage over level ground. Never fold the
        // character just because they are pushing against a wall.
        if(p.grounded && (k&(forward|back|left|right))) {
            Vec travel=p.ahead()*float(int(bool(k&forward))-int(bool(k&back)))+
                       p.lateral()*float(int(bool(k&right))-int(bool(k&left)));
            Vec probe=p.feet+travel*.45f;
            for(auto& b:solids) if(overlaps(probe,b) && b.lo.y-p.feet.y>=.56f &&
                                    b.lo.y-p.feet.y<eye+.14f && support(probe,p.feet.y+.22f)<=p.feet.y+.001f) {
                while(requested>3 && p.heights[requested]+.14f>b.lo.y-p.feet.y) --requested;
                eye=p.heights[requested];
            }
        }
        // Stay low under an obstruction until the next stance fits.
        if (p.eye<.70f && eye>.58f && !clear(p.feet,.96f)) eye=.42f;
        float rise=p.recovering ? .012f : .04f;
        float next_eye=p.eye+std::clamp(eye-p.eye,-.04f,rise);
        if (clear(p.feet,next_eye+.14f)) p.eye=next_eye;
        if(p.eye>=1.68f && limits.stand()) p.recovering=false;
        float f=float(bool(k&forward))-float(bool(k&back));
        float s=float(bool(k&right))-float(bool(k&left));
        bool crawling=requested<=2 || p.eye<.7f;
        if(requested<6) k|=crouch;
        bool running=(k&sprint) && !(k&crouch) && !crawling && p.eye>=1.66f;
        if(k&walkPace) running=false;
        float speed=profile.pace[running ? 2 : (k&walkPace) ? 0 : 1];
        if ((k&crouch) || p.eye<1.05f) speed=std::min(speed,profile.crouched);
        if(!crawling && (s || f<0)) {
            float longitudinal=f<0 ? profile.reverse : 1.f;
            speed*=s && f ? .5f*(longitudinal+profile.strafe) : s ? profile.strafe : longitudinal;
        }
        int bearing=std::cos(6.2831853f*p.stride)>0 ? 1 : 0;
        speed=crawling ? limits.crawlSpeed() : speed*limits.pace(bearing);
        if(p.rescuing) speed=p.rescueSpeed*limits.energy();
        if(p.gripping()) speed*=1.f/(1.f+.036f*p.grasp.load);
        if(!limits.stand() && p.eye>.46f) speed=0;
        if (f && s) speed*=.70710678f;
        float c=std::cos(p.yaw), t=std::sin(p.yaw);
        bool braking=(!s && !f) || p.velocity.x*(t*f+c*s)+p.velocity.z*(t*s-c*f)<0;
        float accel=.01f*(p.grounded ? (braking ? profile.brake : profile.acceleration) : profile.air);
        p.landing*=.85f;
        if(p.landing<.0001f) p.landing=0;
        float supportedKg=infantry::person().massKg+loadKg+p.grasp.load+(p.rescuing ? (p.lowCarry ? .4f : 1.f)*(infantry::person().massKg+6.f) : 0.f);
        ContactPatch footprint{p.feet,p.ahead(),crawling ? .45f : infantry::person().bootLength,crawling ? .32f : infantry::person().bootWidth,
                               supportedKg*9.81f*(running ? 1.43f : 1.f),0,.20f};
        if(terrain.soil && p.grounded && std::abs(p.feet.y-terrain.ground(p.feet.x,p.feet.z))<.055f) {
            auto soil=terrain.soil->profile(p.feet);
            auto contact=Road::sample(p.feet,terrain.soil,footprint.pressure());
            float resistance=contact.resistance;
            if(soil.depth>0 || terrain.soil->weather.layout) speed/=1+resistance*(3.3f+.025f*loadKg+(p.rescuing ? 2.f : 0.f));
            accel*=std::clamp(contact.grip,.18f,1.f);
        }
        auto& v=p.velocity;
        // Limit the horizontal change as one vector. Independent axis limits
        // would rotate the velocity towards the world diagonal during starts.
        const float target_x=(t*f+c*s)*speed, target_z=(t*s-c*f)*speed;
        const float dx=target_x-v.x, dz=target_z-v.z;
        const float delta=std::sqrt(length2(dx,dz));
        if (delta<=accel) {
            v.x=target_x;
            v.z=target_z;
        } else {
            const float fraction=accel/delta;
            v.x+=dx*fraction;
            v.z+=dz*fraction;
        }
        Vec slope{};
        if(p.grounded && p.feet.y<=terrain.ground(p.feet.x,p.feet.z)+.001f)
            slope=terrain.gradient(p.feet);
        float grade=std::sqrt(length2(slope.x,slope.z));
        p.sliding=grade>(p.sliding ? .74f : .94f);
        if(p.sliding) {
            float slide=std::min(5.f,1.5f+2.f*(grade-.74f));
            v.x=-slide*slope.x/grade;
            v.z=-slide*slope.z/grade;
            k&=~jump;
            if(grade>1.35f) p.stumble=45;
        }
        if ((k&jump) && !crawling && !(k&crouch) && p.grounded) { v.y=3.25f/(1.f+.006f*loadKg); p.grounded=false; }
        // A grounded cylinder can step onto a low tread, but must fit
        // both above the old footprint and at the new position.
        constexpr float step=.22f;
        Vec previousFeet=p.feet;
        float start=p.feet.y;
        bool onSolid=start>terrain.ground(p.feet.x,p.feet.z);
        float body=p.eye+.14f;
        for (int axis=0;axis<2;++axis) {
            Vec q=p.feet;
            float& velocity=axis ? v.z : v.x;
            (axis ? q.z : q.x)+=velocity*.01f;
            float floor=support(q,p.grounded ? start+step : q.y);
            if (p.grounded && floor>=start-step && floor<=start+step) q.y=floor;
            Vec raised{p.feet.x,q.y,p.feet.z};
            // People block horizontal movement but never become stairs.
            bool occupied=std::any_of(people.begin(),people.end(),[&](const Box& b) {
                if(q.y>=b.hi.y || q.y+body<=b.lo.y || !overlaps(q,b)) return false;
                // A falling body can expand over a stationary player. Permit
                // escape along either axis without allowing deeper penetration.
                if(!overlaps(p.feet,b)) return true;
                Vec centre=(b.lo+b.hi)*.5f;
                return axis ? std::abs(q.z-centre.z)<std::abs(p.feet.z-centre.z)
                            : std::abs(q.x-centre.x)<std::abs(p.feet.x-centre.x);
            });
            if(q!=p.feet && (p.packed || p.eye<.88f)) {
                auto before=p.clearance(p.feet,p.eye),after=p.clearance(q,p.eye);
                auto newlyBlocked=[&](const Box& b) {
                    return after.intersects(b) && !before.intersects(b);
                };
                terrain.nearby(q,[&](const Box& b){occupied|=newlyBlocked(b);});
                occupied|=std::any_of(solids.begin(),solids.end(),newlyBlocked) ||
                          std::any_of(people.begin(),people.end(),newlyBlocked);
            }
            if (!occupied && clear(q,body) && (q.y<=p.feet.y || clear(raised,body))) p.feet=q;
            else velocity=0;
        }
        if (p.grounded && (onSolid || p.feet.y>terrain.ground(p.feet.x,p.feet.z)))
            p.stepOffset+=start-p.feet.y;
        v.y-=.0981f;
        float floor=support(p.feet,p.feet.y);
        Vec q=p.feet;
        q.y=std::max(floor,q.y+v.y*.01f);
        if (clear(q,body)) p.feet=q;
        else v.y=0;
        p.grounded=p.feet.y<=floor;
        if(p.grounded) {
            // Speed just before contact, with a small load and posture
            // term. Ordinary jumps and stair descent remain harmless.
            float stress=-v.y*(1+.004f*loadKg)*(crawling ? 1.12f : (k&crouch) ? .92f : 1.f);
            if(stress>1.5f) p.landing=saturate((stress-1.5f)/4.f);
            p.impact=saturate((stress-5.9f)/6.f);
            if(p.impact>0) {
                p.stumble=20+int(100*p.impact);
                p.recovering=true;
            }
            v.y=0;
        }
        // Ease the view across discrete risers without changing collision.
        p.stepOffset=std::clamp(p.stepOffset*.75f,-.18f,.18f);
        if (std::abs(p.stepOffset)<.0001f ||
            (p.stepOffset>0 && !clear(p.feet,body+p.stepOffset))) p.stepOffset=0;
        Vec travel=p.feet-previousFeet;
        float distance=std::sqrt(length2(travel.x,travel.z));
        Vec motion{};
        if (p.grounded && distance>0) {
            float cycle=crawling ? .84f : running ? 2.55f : (k&crouch) ? 1.12f : 1.72f;
            auto& gait=infantry::person().gait;
            if(gait.enabled) cycle=gait.sample(gait.cycle,distance*100,infantry::ease((1.68f-p.eye)/.63f),infantry::ease((1.05f-p.eye)/.63f));
            if(!crawling) cycle*=.65f+.35f*limits.support();
            p.stepCycle=cycle;
            float last=p.stride;
            p.stride=std::fmod(p.stride+distance/cycle,1.f);
            if(footprints && terrain.soil && int(last*2)!=int(p.stride*2) &&
               std::abs(p.feet.y-terrain.ground(p.feet.x,p.feet.z))<.045f) {
                Vec foot=p.feet+p.lateral()*(p.stride<.5f ? .108f : -.108f);
                footprint.at=foot;
                terrain.soil->submit(footprint);
            }
            motion=Vec{c*travel.x+t*travel.z,0,t*travel.x-c*travel.z}*
                   (1/std::max(distance,crawling ? .0085f : .018f));
        }
        p.gait=p.gait+(motion-p.gait)*profile.response;
        if (length2(p.gait.x,p.gait.z)<.000001f) p.gait={};
        updateLean(p,k,running,people);
        return true;
    }
};

} // namespace top::range
