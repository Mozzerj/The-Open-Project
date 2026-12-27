// The Windows launcher and automated suite use this to detect gameplay regressions.
// It exercises the shared range simulation and replay without opening a window.
#include "../src/range/interaction_view.hpp"
#include "../src/range/scene.hpp"
#include "../src/range/first_person.hpp"
#include "../src/range/audio_events.hpp"
#include "../src/range/weapon_view.hpp"
#include "../src/range/effects.hpp"
#include "../src/range/smoke.hpp"
#include "../src/range/inventory_menu.hpp"
#include <chrono>
#include <tuple>
#include <iostream>
#include <stdexcept>

using namespace top::range;
using namespace std::chrono_literals;
// The Windows launcher redirects stderr to Windows-Test.log. Include
// the call site even for checks compiled from the included suites.
[[noreturn]] static void rangeFailure(const char* file,int line,const char* expression) {
    throw std::runtime_error(std::string(file)+":"+std::to_string(line)+": "+expression);
}
#define CHECK(e) do { if (!(e)) rangeFailure(__FILE__,__LINE__,#e); } while (false)
#include "../src/range/benchmark.hpp"
#include "vehicles.hpp"
#include "island.hpp"
#include "soil.hpp"

void checkLocomotion() {
    namespace rig=top::range::infantry;
    Scene lane(Scene::Layout::grid,false);
    auto& level=lane.world;
    World flat{gridTerrain};
    auto advance=[](const World& world,CharacterMotion& p,Input in,int n) {
        while(n--) CHECK(world.tick(p,in));
    };
    CharacterMotion p;
    for(int i=0;i<9;++i) {
        Input adjust{crouch};
        adjust.stanceSteps=i ? 1 : -7;
        advance(flat,p,adjust,1);
        advance(flat,p,{},40);
        CHECK(p.eye==p.heights[i]);
    }
    Player looking;
    looking.armed=true;
    Input side{forward,520,55};
    side.freeLook=true;
    auto bore=looking.look();
    advance(flat,looking,side,1);
    CHECK(looking.look()==bore && looking.gaze()!=bore && looking.feet.x==0);
    CHECK(std::abs(rig::dot(looking.gaze(),looking.earAxis()))<.00001f);
    advance(flat,looking,{},20);
    CHECK(looking.gaze()==bore);
    World tunnel=flat;
    tunnel.solids.push_back({{-2,1.38f,12},{2,2,16}});
    Player duck;
    advance(tunnel,duck,{forward},100);
    CHECK(duck.feet.z<16 && duck.eye<1.25f);
    for(auto [x,z,kind]:{std::tuple{-6.f,10.f,Crossing::step},{-8.1f,10.f,Crossing::vault},
                         {-14.1f,10.f,Crossing::vault},{-6.f,4.f,Crossing::window},
                         {6.5f,9.f,Crossing::mount}}) {
        Player mover;
        mover.packed=true;
        mover.feet={x,0,z+(x>0 ? 1.25f : .86f)};
        auto t=planCrossing(level,mover,12);
        if(t.kind!=kind) std::cerr<<"Unexpected crossing "<<int(t.kind)<<" at "<<x<<","<<z<<"\n";
        CHECK(t.kind==kind);
        Input climb;
        climb.traverse=true;
        advance(level,mover,climb,1);
        CHECK(mover.crossing.active());
        for(int i=1;i<t.duration;++i) {
            advance(level,mover,{},1);
            CHECK(level.clear(mover.feet,mover.eye+.14f));
            if(i==t.duration/3 && t.hands) {
                auto pose=rig::worldPose(mover,level);
                CHECK(rig::length(pose.hand[0].o-t.edge)<.28f);
            }
        }
        CHECK(mover.feet==t.end && !mover.crossing.active() && mover.grounded);
        if(kind==Crossing::mount) {
            mover.yaw=rig::pi;
            auto descent=planCrossing(level,mover,12);
            CHECK(descent.kind==Crossing::descend);
            advance(level,mover,climb,1);
            advance(level,mover,{},100);
            CHECK(mover.feet.y==0 && !mover.stumble);
        }
    }
    // Compare clearance with and without a pack, then remove the sill.
    World aperture=flat;
    aperture.solids={{{-1,0,17},{1,.86f,17.4f}},{{-1,1.97f,17},{1,3,17.4f}}};
    Player unloaded;
    auto opening=planCrossing(aperture,unloaded,0);
    CHECK(opening.kind==Crossing::window);
    unloaded.packed=true;
    CHECK(!planCrossing(aperture,unloaded,12).active());
    unloaded.packed=false;
    unloaded.crossing=opening;
    advance(aperture,unloaded,{},5);
    aperture.solids.clear();
    advance(aperture,unloaded,{},1);
    CHECK(!unloaded.crossing.active() && unloaded.feet.z>17.4f);

    Player at;
    at.feet={-14.1f,0,10.86f};
    CHECK(!planCrossing(level,at,80).active());
    at.physical.arm[0]=0;
    CHECK(!planCrossing(level,at,0).active());
    at.physical.arm[0]=1;
    auto t=planCrossing(level,at,0);
    Box occupied{t.end-Vec{.3f,0,.3f},t.end+Vec{.3f,1.8f,.3f}};
    CHECK(!planCrossing(level,at,0,{&occupied,1}).active());
    at.crossing=t;
    advance(level,at,{},12);
    at.physical.arm[0]=0;
    advance(level,at,{},70);
    CHECK(!at.crossing.active() && at.grounded && at.feet.z>10);
    World rail=flat;
    rail.solids.push_back({{-3,0,8},{-1.7f,.86f,8.25f}});
    rig::Actors cast;
    Player observer;
    bool crossed=false;
    for(int i=0;i<300;++i) {
        CHECK(cast.tick(rail,observer,{}));
        auto& patrol=cast.get(rig::patrolId);
        crossed|=patrol.motion && patrol.motion->crossing.active();
    }
    CHECK(crossed && cast.get(rig::patrolId).feet().z>8.6f);
    Input stance{crouch};
    rig::MotionOrder order{cast.handle(rig::guardId),stance};
    for(int i=0;i<30;++i) CHECK(cast.tick(rail,observer,{},0,nullptr,{&order,1}));
    CHECK(cast.get(rig::guardId).motion->eye==1.05f);
    Player hill;
    hill.feet={-26,1.6f,5};
    advance(level,hill,{},1);
    CHECK(hill.sliding && hill.feet.z<5 && hill.stumble);
    RangeState fall;
    fall.player.feet.y=4;
    fall.player.grounded=false;
    for(int i=0;i<95;++i) CHECK(fall.tick(level,lane.collision,{}));
    CHECK(fall.player.grounded && fall.player.stumble && !fall.health.wounds.empty());
    // Batched hold, blocked trigger, release without an extra jump.
    World testBay=flat;
    testBay.solids.push_back({{-1,0,17},{1,.8f,17.35f}});
    Simulation test(testBay,lane.collision,Capture::diagnostic);
    Input vault;
    vault.vDown=true;
    vault.selectRifle=true;
    for(int i=0;i<3;++i) CHECK(test.pump(60ms,vault));
    CHECK(test.player().crossing.active());
    vault.fire=true;
    CHECK(test.pump(50ms,vault) && !test.weapon().shots);
    vault.fire=false;
    for(int i=0;i<20;++i) CHECK(test.pump(60ms,vault));
    vault.vReleased=true;
    vault.vDown=false;
    CHECK(test.pump(10ms,vault) && test.player().grounded && test.player().feet.z<17);
    CHECK(test.verify());
    Simulation sim(level,lane.collision,Capture::diagnostic);
    Input tap;
    tap.vReleased=true;
    CHECK(sim.pump(10ms,tap) && !sim.player().grounded);
    tap.keys=reset;
    CHECK(sim.pump(10ms,tap));
    Input hold;
    hold.vDown=true;
    for(int i=0;i<25;++i) CHECK(sim.pump(10ms,hold));
    hold.vDown=false;
    hold.vReleased=true;
    CHECK(sim.pump(10ms,hold) && sim.player().grounded && sim.verify());
}

void checkAnimation() {
    namespace rig=top::range::infantry;
    for(auto actor:{rig::Role::patrol,rig::Role::guard}) {
        auto last=rig::animate(actor,1599);
        for(int tick=0;tick<1600;++tick) {
            auto p=rig::animate(actor,tick);
            CHECK(rig::length(p.pelvis.o-last.pelvis.o)<.04f);
            CHECK(rig::length(p.head.z-last.head.z)<.07f);
            if(actor==rig::Role::patrol) CHECK(rig::length(p.boot[tick/50%2].o-rig::footprint(tick/50).o)<.00001f);
            for(int i:{0,1}) {
                CHECK(rig::length(p.boot[i].o-last.boot[i].o)<(actor==rig::Role::patrol ? .055f : .00001f));
                CHECK(rig::length(p.boot[i].z-last.boot[i].z)<.08f);
                for(float z:{-.096f,.178f}) CHECK(p.boot[i].point({0,-.105f,z}).y>=-.0001f);
                CHECK(std::abs(rig::length(p.thigh[i].o-p.shin[i].o)-.448f)<.0001f);
                CHECK(std::abs(rig::length(p.shin[i].o-p.boot[i].o)-.448f)<.0001f);
                CHECK(std::abs(rig::length(p.sleeve[i].o-p.forearm[i].o)-.344f)<.0001f);
                CHECK(std::abs(rig::length(p.forearm[i].o-p.hand[i].o)-.344f)<.0001f);
            }
            last=p;
        }
    }
    CHECK(rig::animate(rig::Role::guard,0).head.o.y-rig::animate(rig::Role::guard,400).head.o.y>.3f);
    CHECK(rig::animate(rig::Role::guard,230).weapon.o.y-rig::animate(rig::Role::guard,0).weapon.o.y>.14f);
}

void checkFirstPerson() {
    namespace rig=top::range::infantry;
    World flat{ridgeTerrain};
    Player p;
    flat.solids.push_back({{-1,0,16},{1,2,17}});
    for(int i=0;i<80;++i) CHECK(flat.tick(p,{forward}));
    CHECK(p.stride>0 && p.gait==Vec{});
    float stopped=p.stride;
    CHECK(flat.tick(p,{forward}) && p.stride==stopped);
    CHECK(flat.tick(p,{reset}) && p==Player{});
    for(int i=0;i<20;++i) CHECK(flat.tick(p,{right}));
    CHECK(p.gait.x>.9f && p.gait.z==0);
    p.armed=true;
    p.aim=1;
    auto sight=rig::handling(p,{});
    CHECK(rig::length(sight.rifle.o)<.00001f);
    p.aim=0;
    Inventory kit;
    Rifle gun;
    Player stationary;
    stationary.armed=true;
    auto start=rig::handling(p,weaponView(gun,kit).reload);
    auto previous=start;
    for(int i=0;i<=Rifle{}.reloadTime;++i) {
        gun.loading=Rifle{}.reloadTime-i;
        auto h=rig::handling(p,weaponView(gun,kit).reload);
        for(float low:{0.f,1.f}) {
            stationary.lowered=low;
            auto rest=rig::handling(stationary,{}).rifle;
            auto loading=rig::handling(stationary,weaponView(gun,kit).reload).rifle;
            CHECK(loading.point({0,-.07f,.72f}).y<=rest.point({0,-.07f,.72f}).y+.00001f);
            CHECK(loading.point({0,0,.324f}).y<=rest.point({0,0,.324f}).y+.00001f);
        }
        CHECK(rig::length(h.left.o-previous.left.o)<.06f);
        CHECK(rig::length(h.right.o-h.rifle.point({.033f,-.184f,.217f}))<.00001f);
        if(i>=40 && i<=110) CHECK(rig::length(h.left.o-h.mag.point({-.039f,-.21f,.346f}))<.00001f);
        if(i==75) CHECK(rig::length(h.mag.o-h.rifle.o)>.3f);
        previous=h;
    }
    CHECK(previous.left.o==start.left.o && previous.mag.o==start.mag.o);
    World ledge{ridgeTerrain};
    ledge.solids.push_back({{0,0,17},{1,.18f,19}});
    Player straddle;
    straddle.feet.y=.18f;
    auto stancePose=rig::bodyPose(straddle,{},ledge);
    CHECK(std::abs(rig::dot(stancePose.boot[1].o-stancePose.boot[0].o,rig::bodyBase(straddle).y)-.18f)<.001f);
    for(unsigned stance:{unsigned(crouch),unsigned(prone),0u}) {
        for(int i=0;i<34;++i) {
            CHECK(flat.tick(p,{stance|back}));
            p.pitch=-1.49f;
            auto pose=rig::bodyPose(p,rig::handling(p,{}),flat);
            for(int side:{0,1}) {
                CHECK(std::abs(rig::length(pose.thigh[side].o-pose.shin[side].o)-.448f)<.0001f);
                CHECK(std::abs(rig::length(pose.shin[side].o-pose.boot[side].o)-.448f)<.0001f);
            }
        }
    }
}

void checkDepot(const World& world,const Sight& ridge) {
    namespace rig=top::range::infantry;
    RangeState state;
    auto& p=state.player;
    auto& d=state.actors;
    int steps=0;
    for(int i=0;i<1600;++i) {
        int previous=d.footPhase();
        CHECK(d.tick(world,p,{}));
        CHECK(!d.get(rig::patrolId).waiting);
        footfalls(previous,d.footPhase(),[&](Cue cue,float gain,Vec source) {
            CHECK(cue==Cue::step && gain>0 && source==rig::footprint(d.get(rig::patrolId).phase/50).o);
            ++steps;
        });
    }
    CHECK(steps==32 && d==rig::Actors{});
    p.feet={-2.35f,0,10};
    for(int i=0;i<600;++i) {
        CHECK(d.tick(world,p,{}));
        CHECK(!World::overlaps(p.feet,d.get(rig::patrolId).hull()));
    }
    CHECK(d.get(rig::patrolId).waiting && d.get(rig::guardId).phase==600);
    int held=d.get(rig::patrolId).phase;
    CHECK(held%50==0);
    World barricade{ridgeTerrain};
    barricade.solids.push_back({{-3,0,8},{-2,2,9}});
    Player away;
    rig::Actors stopped;
    for(int i=0;i<300;++i) CHECK(stopped.tick(barricade,away,{}));
    CHECK(stopped.get(rig::patrolId).waiting && stopped.get(rig::patrolId).feet().z<8);
    barricade.solids.clear();
    CHECK(stopped.tick(barricade,away,{}) && !stopped.get(rig::patrolId).waiting);
    for(int i=0;i<40;++i) CHECK(d.tick(world,p,{right}));
    CHECK(!d.get(rig::patrolId).waiting && d.get(rig::patrolId).phase>held);
    // A frozen guard remains solid. Never silently restore inside the player.
    d.restart();
    d.frozen=true;
    p=Player{};
    p.feet.x=2.35f;
    for(int i=0;i<150;++i) CHECK(d.tick(world,p,{forward|sprint}));
    CHECK(p.feet.z>=14.18f && p.feet.z<14.27f && p.feet.y==0);
    Input toggle;
    toggle.toggleInfantry=true;
    CHECK(d.tick(world,p,toggle) && !d.active);
    for(int i=0;i<17;++i) CHECK(d.tick(world,p,{forward}));
    CHECK(World::overlaps(p.feet,d.get(rig::guardId).hull()));
    CHECK(d.tick(world,p,toggle) && d.pending && !d.active);
    CHECK(d.view().trace({2.35f,1,17},{0,0,-1},5).distance<0);
    for(int i=0;i<36;++i) CHECK(d.tick(world,p,{back}));
    CHECK(d.active && !d.pending && d.frozen);
    p.feet={1.68f,0,13.55f};
    for(int i=0;i<30;++i) CHECK(d.tick(world,p,{leanRight}));
    CHECK(p.lean>0 && p.lean<.20f);
    // The same ray clears the head once the guard crouches.
    Vec origin{2.35f,1.64f,16},dir{0,0,-1};
    auto hit=d.view().trace(origin,dir,4);
    CHECK(hit.target==d.handle(rig::guardId) && hit.region==rig::Region::head && hit.distance>2);
    CHECK(d.view().trace(origin,dir,hit.distance-.01f).distance<0);
    d.frozen=false;
    for(int i=0;i<430;++i) CHECK(d.tick(world,p,{}));
    CHECK(d.view().trace(origin,dir,4).distance<0);
    d.restart();
    auto guard=d.handle(rig::guardId);
    CHECK(guard.slot==hit.target.slot && guard!=hit.target);
    CHECK(!d.record(hit,origin,dir*420));
    rig::Actors other;
    hit.target=other.handle(rig::guardId);
    CHECK(!d.record(hit,origin,dir*420) && d.get(rig::guardId).contacts==0);
    d.frozen=true;
    auto front=rig::Frame{}.turn(-.48f).z;
    CHECK(d.view().trace(Vec{2.35f,.12f,13.55f}+front*2,front*(-1),4).distance<0);
    // Intercept a fast round crossing the whole body in one step. Cover
    // must win when closer, and a soldier cannot add to panel scores.
    Scene wall(Scene::Empty{});
    wall.box(2.35f,0,15,2,2,.1f,0xcccccc);
    const auto& cover=wall.collision;
    p=Player{};
    p.feet={2.35f,0,16};
    CHECK(d.view().trace(p.camera(),p.look(),cover.measure(p),.08f).distance<0);
    CHECK(d.view().trace(p.camera(),p.look(),ridge.measure(p),.08f).target==d.handle(rig::guardId));
    auto& gun=state.weapon;
    auto& score=state.score;
    auto& strikes=state.contacts;
    state.flight.rounds[0]={origin,dir*420,3};
    state.fireStep(world,cover,{});
    CHECK(strikes.entries.size()==1 && !strikes.entries[0].soldierId && d.get(rig::guardId).contacts==0);
    state.flight.rounds[0]={origin,dir*420,3};
    state.fireStep(world,ridge,{});
    CHECK(strikes.entries.size()==2 && strikes.entries[1].soldierId==2 && d.get(rig::guardId).contacts==1);
    CHECK(responseFor(strikes.entries[1])==Response::body && !state.flight.rounds[0].ticks && !score.count && d.get(rig::guardId).reaction.region==rig::Region::head);
    p.feet.z=14.22f;
    p.armed=true;
    p.aim=1;
    Input aim;
    aim.observing=aim.fire=true;
    state.fireStep(world,ridge,aim);
    CHECK(gun.blocked && !gun.shots);
    // Live input, including a multi-tick freeze and a real aimed shot.
    Simulation sim(world,ridge,Capture::diagnostic);
    Input focus;
    focus.selectRifle=focus.observing=focus.toggleFreeze=true;
    focus.mx=221;
    focus.my=15;
    for(int i=0;i<3;++i) CHECK(sim.pump(80ms,focus));
    CHECK(sim.actors().frozen && !focus.toggleFreeze);
    focus.fire=true;
    CHECK(sim.pump(30ms,focus));
    CHECK(sim.actors().get(rig::guardId).contacts==1 && sim.contacts().entries[0].soldierId==2);
    focus.toggleFreeze=true;
    CHECK(sim.pump(70ms,focus));
    CHECK(!sim.actors().frozen && sim.actors().get(rig::guardId).reaction.remaining==38);
    CHECK(sim.pump(50ms,toggle) && !sim.actors().active);
    Input resetAll{reset};
    CHECK(sim.pump(10ms,resetAll) && sim.actors()==rig::Actors{} && sim.contacts().entries.empty() && sim.verify());
}

void checkInteractionAnchor() {
    namespace rig=top::range::infantry;
    Scene scene(Scene::Empty{});
    Inventory kit;
    Player player;
    player.pitch=0;
    // Isolate a forearm. Keep the camera fixed on its edge while the joint moves.
    rig::Body body{};
    rig::BodyView actors{{&body,1}};
    auto& joint=body.joints.forearm[0];
    Queries queries{scene.world,scene.collision,actors};
    auto track=[&](float offset) {
        joint.o=player.camera()+Vec{offset,.17f,-1};
        InteractionFocus focus;
        focus.hit=queries.trace(player.camera(),player.look(),2.15f);
        CHECK(focus.hit.body && focus.hit.body.part==rig::Part::forearm);
        return interactionAnchor(focus,player,kit,queries,Action::dress).point;
    };
    CHECK(track(-.05f).x==-.05f);
    CHECK(track(.05f).x==.05f);
    // A thin obstruction hides the centre but leaves the aimed edge visible.
    scene.box(.025f,0,17.5f,.02f,2,.02f,0,true);
    CHECK(track(.05f).x==0);
    scene.box(0,0,17.6f,.2f,2,.02f,0,true);
    CHECK(!queries.trace(player.camera(),player.look(),2.15f).body);
}

void checkPhysicalConsequences() {
    namespace rig=top::range::infantry;
    using rig::Part;
    Scene lane(Scene::Layout::grid,false);
    auto tick=[&](RangeState& state,Input in={},int n=1) {
        for(int i=0;i<n;++i) CHECK(state.tick(lane.world,lane.collision,in));
    };
    auto fracture=[](Part part,int sign,float severity=1.f) {
        return rig::Wound{part,sign,{},{},rig::bone,severity,.0001f};
    };
    for(int sign:{-1,1}) {
        int side=sign>0;
        RangeState state;
        state.health.add(fracture(Part::forearm,sign));
        Input press;
        press.fire=press.selectRifle=true;
        tick(state,press);
        auto& p=state.player;
        CHECK(p.physical.trigger()==1-side && state.weapon.shots==1);
        CHECK(!p.physical.reach(sign>0 ? Site::rightArm : Site::leftArm));
        CHECK(p.physical.reach(sign>0 ? Site::leftArm : Site::rightArm));
        auto h=rig::handling(p,0);
        CHECK((h.rifle.o.x<0)==(side==0));
        CHECK(p.physical.instability(true)<p.physical.instability(false));
        Input load;
        load.reload=true;
        tick(state,load);
        CHECK(!state.weapon.loading);
        auto replacement=state.inventory.replacement();
        Input drag;
        drag.transfer={replacement,state.inventory.where(replacement),Store::well};
        tick(state,drag);
        CHECK(!state.weapon.loading && state.lastTransfer==Result::busy);
        tick(state,{prone},45);
        CHECK(p.supported);
        load.keys=prone;
        drag.keys=prone;
        tick(state,side ? load : drag);
        CHECK(state.weapon.loading);
        int elapsed=0;
        while(state.weapon.loading && elapsed<500) { tick(state,{prone}); ++elapsed; }
        CHECK(elapsed>=299 && elapsed<500 && state.weapon.removals==1 && state.weapon.insertions==1);
        CHECK(state.inventory.seated()==replacement);
        drag.transfer={0,state.inventory.where(0),Store::well};
        tick(state,drag);
        tick(state,{prone},80);
        CHECK(state.inventory.seated()<0 && state.weapon.loading);
        tick(state,{prone|forward});
        CHECK(!state.weapon.loading && state.inventory.seated()<0);
        CHECK(state.inventory.carried()+state.weapon.ammo(state.inventory)==79);
        // Losing both grips interrupts manual work without removing the weapon.
        state.health.vitals.pain=0;
        state.health.add(fracture(Part::upperArm,-sign));
        Input move;
        move.transfer={4,Store::head,contentsOf(21)};
        tick(state,move);
        CHECK(state.inventory.where(4)==Store::head && state.inventory.hasRifle());
        tick(state,press);
        CHECK(!p.armed && state.weapon.shots==1 && p.physical.conscious);
        tick(state,{reset});
        CHECK(p.physical==rig::PhysicalCapabilities{});

        // Repeat an actual wound path on each controller, including the
        // stationary guard and moving patrol. Check recovery from a splint.
        auto id=side ? rig::patrolId : rig::guardId;
        auto& cast=state.actors;
        auto body=cast.view().bodies[side ? 0 : 1];
        auto joint=body.joints.shin[side];
        auto ray=joint.z*(-1);
        CHECK(cast.record({0,body.handle,rig::Region::leg,sign},joint.point({0,-.2f,.08f}),
                          ray*420,0,ray,.16f)==id);
        auto& condition=cast.condition(id);
        CHECK(condition.fall.active() && condition.patient.vitals.awake());
        for(auto w:condition.patient.wounds) state.health.add(w);
        tick(state);
        CHECK(p.physical==condition.patient.vitals.capabilities());
        CHECK(!p.physical.stand() && p.physical.crawl());
        tick(state,{sprint|jump},300);
        CHECK(p.eye==.42f && p.grounded && condition.fall.settled);
        if(side) CHECK(cast.get(id).phase>0);
        auto before=p.feet;
        Input crawl{forward|sprint|jump};
        crawl.mx=1;
        tick(state,crawl,60);
        CHECK(p.grounded && p.eye==.42f && p.yaw!=0 && p.feet.z<before.z);
        crawl.selectRifle=crawl.fire=true;
        tick(state,crawl);
        CHECK(p.pulling() && !state.weapon.shots);
        tick(state,{},15);
        tick(state,press);
        CHECK(!p.pulling() && state.weapon.shots==1);
        Site site=side ? Site::leftLeg : Site::rightLeg;
        int wound=state.health.candidate(site,Action::splint);
        CHECK(wound>=0);
        auto supply=supplyFor(state.inventory,body.host,Item::splint);
        CHECK(supply>=0);
        CHECK(cast.treat({{body.host,site},Action::splint},wound,state.inventory,supply,state.inventory.where(supply)));
        state.health.apply(site,Action::splint,wound);
        CHECK(state.health.vitals.leg[side]==0);
        tick(state,{jump},125);
        CHECK(p.eye==1.68f && p.grounded && !condition.fall.active());
        CHECK(p.physical.stand() && !p.physical.athletic());
        CHECK(condition.patient.vitals.capabilities().support()==p.physical.support());
        CHECK(p.physical.legBend[side]==rig::Fracture{});
    }
    rig::Patient patient;
    patient.add(fracture(Part::shin,-1,.45f));
    auto limp=patient.vitals.capabilities();
    CHECK(limp.stand() && !limp.athletic() && limp.pace(0)<limp.pace(1));
    auto pose=rig::animate(rig::Role::patrol,23);
    auto original=pose;
    rig::fracturePose(pose,limp,false);
    CHECK(pose.shin[0]!=original.shin[0] && pose.shin[1]==original.shin[1] && pose.boot==original.boot);
    CHECK(std::abs(rig::length(pose.shin[0].o-pose.thigh[0].o)-.448f)<.001f);
    patient.add({Part::chest,0,{},{},rig::spine,.7f});
    patient.apply(Site::rightLeg,Action::splint,0);
    CHECK(!patient.vitals.capabilities().stand());
    rig::Patient nerve;
    nerve.add({Part::forearm,1,{},{},rig::bone|rig::nerve,.9f});
    nerve.apply(Site::leftArm,Action::splint,0);
    CHECK(nerve.vitals.capabilities().hands()==1);
    rig::Patient lung;
    lung.add({Part::chest,0,{},{},rig::leftLung,.8f});
    auto resting=lung;
    for(int i=0;i<650;++i) { lung.vitals.tick(1); resting.vitals.tick(); }
    auto strained=lung.vitals.capabilities();
    CHECK(strained.winded && !strained.athletic() && strained.sway(false)!=0);
    CHECK(strained.pace(0)<resting.vitals.capabilities().pace(0));
    lung.apply(Site::torso,Action::seal,0);
    CHECK(lung.vitals.breathing>resting.vitals.breathing && lung.vitals.breathing<1);
    for(int i=0;i<900;++i) lung.vitals.tick();
    CHECK(!lung.vitals.winded);
    // A supported one-arm reload works on a ledge, never in midair.
    Player ledge;
    CHECK(!lane.world.rifleRest(ledge));
    auto world=lane.world;
    world.solids.push_back({{-.4f,0,17.2f},{.4f,1.4f,17.6f}});
    CHECK(world.rifleRest(ledge));
    ledge.grounded=false;
    CHECK(!world.rifleRest(ledge));

    // Exercise the range drill through the real self-care timer and replay.
    Simulation drill(lane.world,lane.collision,Capture::diagnostic);
    auto step=[&](Input in,int n=1) { while(n--) CHECK(drill.pump(10ms,in)); };
    Input hit;
    hit.testInjury=true;
    step(hit);
    step(hit);
    step({},45);
    CHECK(drill.player().eye==.42f && drill.player().physical.hands()==1);
    Input splint;
    splint.use={{Store::player,Site::rightLeg},Action::splint,drill.inventory().revision};
    step(splint);
    CHECK(drill.care().active());
    step({},drill.care().remaining+120);
    CHECK(drill.player().physical.stand() && !drill.player().physical.athletic());
    CHECK(drill.player().eye==1.68f && drill.verify());
    RangeState still;
    still.health.add({Part::neck,0,{},{},rig::spine,.7f});
    tick(still,{forward},100);
    CHECK(still.player.eye==.42f && still.player.feet.z==18 && still.player.physical.conscious);
}

void checkSelfCare() {
    Scene level(Scene::Layout::grid,false);
    Simulation sim(level.world,level.collision,Capture::diagnostic);
    auto step=[&](Input in={},int ticks=1) {
        for(int i=0;i<ticks;++i) CHECK(sim.pump(10ms,in));
    };
    Input injury;
    injury.testInjury=true;
    step(injury,10);
    auto& patient=sim.health();
    CHECK(patient.wounds.size()==1 && infantry::siteOf(patient.wounds.front())==Site::leftArm);
    CHECK(patient.vitals.arm[1]<.25f && patient.vitals.arm[0]==1 && patient.vitals.blood<1);
    CHECK(!sim.selfOptions(Site::rightArm).size && !sim.selfOptions(Site::none).size);
    auto opts=sim.selfOptions(Site::leftArm);
    CHECK(opts.index(Action::pressure)>=0 && opts.index(Action::response)<0);
    auto& stock=sim.inventory();
    int supply=supplyFor(stock,Store::player,Item::pressure);
    CHECK(supply>=0 && stock.kind(stock.where(supply).host)==Item::aid);
    InventoryMenu menu;
    menu.open=true;
    menu.sync(stock,false,false,Result::ok,false);
    auto& view=menu.self;
    view.sync(sim,.01f);
    auto centre=inspectionPose().forearm[1].point({0,-.17f,0});
    int x=int(std::lround(800+view.centre+centre.x*view.scale));
    int y=int(std::lround(450+(.9f-centre.y)*view.scale));
    menu.pointer(x,y,1600,900);
    CHECK(view.hover==Site::leftArm && view.choice.action()==Action::dress);
    menu.scroll(-60);
    CHECK(view.choice.action()==Action::dress);
    menu.scroll(-60);
    CHECK(view.choice.action()==Action::pressure);
    Input click;
    menu.press();
    menu.pointer(x+1,y,1600,900);
    menu.release(click);
    CHECK(click.use.action==Action::pressure && click.use.target.host==Store::player && click.transfer.id==-1);
    auto stale=click;
    --stale.use.revision;
    step(stale);
    CHECK(!sim.care().active());
    step(click,8);
    CHECK(sim.care().active() && sim.care().supply==supply);
    view.sync(sim,.01f);
    menu.pointer(900,400,1600,900);
    CHECK(view.busy && view.choice.action()==Action::pressure);
    Input cancel;
    cancel.cancelWork=true;
    step(cancel);
    CHECK(!sim.care().active() && stock.where(supply)!=Store::none);
    view.sync(sim,.01f);
    menu.pointer(x,y,1600,900);
    menu.press();
    menu.pointer(x+242,y,1600,900);
    Input drag;
    menu.release(drag);
    CHECK(drag.use.action==Action::none && std::abs(view.yaw)>3);
    menu.pointer(int(std::lround(800+view.centre+infantry::dot(view.camera().x,centre)*view.scale)),y,1600,900);
    CHECK(view.hover==Site::leftArm);
    step(click);
    CHECK(sim.care().active());
    step({},sim.care().remaining-1);
    CHECK(stock.where(supply)!=Store::none);
    step();
    CHECK(stock.where(supply)==Store::none && patient.wounds.front().compressed);
    CHECK(!sim.care().active() && patient.vitals.bleeding==0 && patient.vitals.arm[1]<.25f);
    step(click);
    CHECK(!sim.care().active());
    step(injury);
    CHECK(sim.selfOptions(Site::rightLeg).index(Action::splint)>=0);
    step({jump});
    CHECK(sim.player().grounded);
    step(injury);
    CHECK(!patient.vitals.awake() && !sim.selfOptions(Site::leftArm).size);
    step(click);
    CHECK(!sim.care().active());
    step({reset});
    CHECK(patient.wounds.empty() && stock.where(supply)!=Store::none && sim.verify());

    RangeState test(nullptr,true);
    auto& health=test.health;
    health.add(infantry::Wound{infantry::Part::forearm,1,{},{},0,.1f,.001f});
    health.vitals.arm[0]=0;
    CHECK(test.selfOptions(level.world,Site::leftArm).index(Action::dress)<0);
    health.vitals.arm[0]=1;
    level.world.basicCare=false;
    CHECK(!test.selfOptions(level.world,Site::leftArm).size);
    level.world.injuryDrill=false;
    CHECK(test.tick(level.world,level.collision,injury) && health.wounds.size()==1);
    auto head=test.player.camera();
    Scene wall(Scene::Empty{});
    wall.box(0,0,17.5f,2,2,.15f,0,true);
    CHECK(!test.incoming(level.world,wall.collision,head+Vec{0,0,-1},{0,0,420},2));
    test.flight.launch(head+Vec{0,0,-1},{0,0,600},Ammo::ball,RoundSource::incoming);
    test.fireStep(level.world,level.collision,{});
    CHECK(!test.flight.rounds[0].ticks);
    CHECK(health.vitals.life==infantry::Life::dead);
}

void checkCare() {
    namespace rig=top::range::infantry;
    Scene level(Scene::Layout::grid,false);
    RangeState state(nullptr,true);
    auto& cast=state.actors;
    auto& kit=state.inventory;
    cast.frozen=true;
    auto body=cast.view().bodies[1];
    auto arm=body.joints.forearm[0];
    auto ray=arm.z*(-1);
    auto point=arm.point({0,-.16f,.064f});
    CHECK(cast.record({0,body.handle,rig::Region::arm,-1},point,ray*420,0,ray,.125f)==rig::guardId);
    auto options=[&] { return state.options(level.world,level.collision); };
    auto step=[&](Input in={}) { CHECK(state.tick(level.world,level.collision,in)); };
    auto& player=state.player;
    for(int i=0;i<32;++i) {
        player.feet={point.x+std::cos(i*.2f),0,point.z+std::sin(i*.2f)};
        Vec d=point-player.camera();
        player.yaw=std::atan2(d.x,-d.z);
        player.pitch=std::asin(d.y/rig::length(d));
        if(options().target.site==Site::rightArm) break;
    }
    CHECK(options().target.site==Site::rightArm);
    CHECK(options().index(Action::pressure)>=0 && options().index(Action::tourniquet)>=0);
    CHECK(options().index(Action::seal)<0);
    Selector choice;
    choice.sync(options(),kit.revision);
    CHECK(choice.action()==Action::dress);
    CHECK(choice.relative(-1)==Action::pulse && choice.relative(1)==Action::pressure);
    auto preview=promptFor(choice,{},InteractionAnchor::soldier);
    CHECK(preview.rows[1]==Action::pulse && preview.rows[2]==Action::dress && preview.rows[3]==Action::pressure);
    choice.wheel(-60);
    CHECK(choice.action()==Action::dress && !choice.slide);
    choice.wheel(-60);
    CHECK(choice.action()==Action::pressure);
    CHECK(choice.action()==preview.rows[3] && choice.slide==1);
    choice.advance(.0625f);
    CHECK(choice.slide==.5f);
    choice.advance(.1f);
    CHECK(choice.slide==0);
    auto reduced=options();
    reduced.entries[0]=Action::pressure;
    reduced.size=1;
    choice.sync(reduced,kit.revision);
    CHECK(choice.relative(-1)==Action::none && choice.relative(1)==Action::none);
    choice.sync(options(),kit.revision);
    CHECK(choice.action()==Action::pressure);
    reduced.target.site=Site::leftArm;
    choice.sync(reduced,kit.revision);
    choice.sync(options(),kit.revision);
    CHECK(choice.action()==Action::dress);
    choice.wheel(120);
    CHECK(choice.action()==preview.rows[1] && choice.slide==-1);
    Input in;
    in.use=choice.request();
    step(in);
    CHECK(state.care.active());
    while(state.care.active()) step();
    CHECK(state.care.result!=Finding::none);
    choice.wheel(-240);
    CHECK(choice.action()==Action::pressure);
    in.use=choice.request();
    int supply=supplyFor(kit,body.host,Item::pressure);
    auto origin=kit.where(supply);
    CHECK(kit.parent(origin).host==body.host && kit.kind(origin.host)==Item::aid);
    step(in);
    CHECK(state.care.active() && state.care.supply==supply);
    Input cancel;
    cancel.cancelWork=true;
    step(cancel);
    CHECK(!state.care.active() && kit.where(supply)==origin);
    step(in);
    player.yaw+=3;
    step();
    CHECK(!state.care.active() && kit.where(supply)==origin);
    player.yaw-=3;
    level.world.basicCare=false;
    step(in);
    CHECK(!state.care.active() && !options().size);
    level.world.basicCare=true;
    auto& patient=*cast.patient(body.host);
    auto bleeding=patient.vitals.bleeding;
    step(in);
    CHECK(state.care.active());
    while(state.care.remaining>1) step();
    CHECK(kit.where(supply)==origin);
    step();
    CHECK(kit.where(supply)==Store::none && patient.vitals.bleeding<bleeding);
    CHECK(cast.view().bodies[1].applied[int(Site::rightArm)]&rig::Patient::mark(Action::pressure));
    CHECK(kit.parent(kit.where(supplyFor(kit,body.host,Item::pressure))).host==Store::player);
    step(in);
    CHECK(!state.care.active());
    step({reset});
    CHECK(!state.care.active() && kit.where(supply)==origin);
}

void checkMedical() {
    namespace rig=top::range::infantry;
    using rig::Life;
    using rig::Part;
    using rig::Patient;
    using rig::Wound;
    Scene level(Scene::Layout::grid,false);
    // Sweep both directions over standing, crouching, walking and turning.
    for(auto role:{rig::Role::guard,rig::Role::patrol}) for(int phase=0;phase<1600;phase+=10) {
        auto base=rig::animate(role,phase);
        for(int sign:{-1,1}) {
            rig::Collapse fall;
            fall.start(base,base.chest.z*float(sign));
            for(int tick=0;tick<300 && !fall.settled;++tick) {
                fall.tick(level.world,false,true);
                auto pose=fall.pose(base);
                for(int i:{0,1}) {
                    CHECK(pose.shin[i].o.y>.06f && pose.forearm[i].o.y>.06f);
                    CHECK(std::abs(rig::length(pose.thigh[i].o-pose.shin[i].o)-.448f)<.0001f);
                    CHECK(std::abs(rig::length(pose.forearm[i].o-pose.hand[i].o)-.344f)<.0001f);
                }
            }
            CHECK(fall.settled);
        }
    }
    rig::Actors actors;
    auto body=actors.view().bodies[1];
    auto chest=body.joints.chest;
    auto shot=[&](const rig::Body& target,Vec start,Vec direction,float speed=420.f,float limit=2.f) {
        Patient patient;
        target.strike(patient,start,direction,speed,37,limit);
        return patient;
    };
    // Trace the identical local segment through a rotating posed target.
    auto through=[&](const rig::Body& target,float y,float x) {
        auto frame=target.joints.chest;
        return shot(target,frame.point({x,y,-.42f}),frame.z);
    };
    auto lung=through(body,.36f,.108f);
    CHECK(!lung.wounds.empty() && lung.vitals.lung[0]<1 && lung.vitals.lung[1]==1);
    CHECK(lung.wounds.front().tick==37 && lung.wounds.front().has(rig::leftLung));
    CHECK(through(body,.36f,-.108f).vitals.lung[1]<1);
    CHECK(through(body,.16f,-.11f).wounds.front().has(rig::liver));
    CHECK(through(body,.16f,.132f).wounds.front().has(rig::spleen));
    CHECK(through(body,.10f,.108f).wounds.front().has(rig::kidney));
    CHECK(through(body,.045f,.08f).wounds.front().has(rig::abdomen));
    auto spine=through(body,.31f,0);
    CHECK(!spine.vitals.leg[0] && !spine.vitals.leg[1]);
    CHECK(spine.wounds.front().has(rig::heart) && spine.wounds.front().has(rig::vessel));
    CHECK(spine.vitals.cardiac<1);
    auto bare=body;
    bare.kit.vest=bare.kit.bag=bare.kit.rifle=-1;
    bare.kit.seated=false;
    auto front=chest.point({.10f,.23f,.24f});
    auto dir=chest.z*(-1);
    CHECK(shot(body,front,dir,180).wounds.empty());
    CHECK(!shot(bare,front,dir,180).wounds.empty());
    CHECK(shot(body,front,dir,420,.06f).wounds.empty());
    CHECK(shot(body,chest.point({.12f,.19f,.24f}),chest.x).wounds.empty());
    for(int i:{0,1}) {
        auto frame=body.joints.shin[i];
        auto hit=shot(body,frame.point({0,-.21f,.15f}),frame.z*(-1));
        CHECK(!hit.wounds.empty() && hit.wounds[0].part==Part::shin && hit.wounds[0].has(rig::bone));
        CHECK(hit.vitals.leg[i]==0 && hit.vitals.leg[1-i]==1 && hit.vitals.awake());
    }
    // Separately exercise gradual collapse, irreversible failure and recovery.
    Patient gradual;
    gradual.add(Wound{Part::thigh,1,{},{},rig::vessel,.6f,.012f,0});
    CHECK(gradual.vitals.awake() && gradual.vitals.blood==1);
    bool unconscious=false,arrest=false;
    for(int i=0;i<12000;++i) {
        gradual.vitals.tick();
        unconscious|=gradual.vitals.life==Life::unconscious;
        arrest|=gradual.vitals.life==Life::arrest;
    }
    CHECK(unconscious && arrest && gradual.vitals.life==Life::dead && !gradual.vitals.pulse);
    auto dead=gradual.vitals;
    gradual.vitals.tick();
    CHECK(gradual.vitals==dead);
    Patient faint;
    for(int i=0;i<2;++i) faint.add(Wound{Part::forearm,1,{},{},rig::bone,.86f,.0005f,i});
    CHECK(!faint.vitals.awake());
    for(int i=0;i<1500;++i) faint.vitals.tick();
    CHECK(faint.vitals.awake() && !faint.vitals.arm[1] && faint.vitals.blood<1);

    // Severe pain can interrupt consciousness without erasing affiliation.
    Player observer;
    for(int i=0;i<2;++i) {
        auto current=actors.view().bodies[1];
        auto arm=current.joints.forearm[0];
        auto ray=arm.z*(-1);
        auto point=arm.point({0,-.16f,.064f});
        CHECK(actors.record({0,current.handle,rig::Region::arm,-1},point,ray*420,i,ray,.125f)==rig::guardId);
    }
    auto& injured=actors.condition(rig::guardId);
    CHECK(injured.patient.vitals.life==Life::unconscious);
    CHECK(actors.view().bodies[1].subject==Subject::unconscious);
    for(int i=0;i<1600;++i) CHECK(actors.tick(level.world,observer,{}));
    CHECK(injured.patient.vitals.awake() && !injured.fall.active());
    CHECK(injured.patient.vitals.arm[0]==0 && !injured.patient.wounds.empty());
    CHECK(actors.view().bodies[1].subject==Subject::hostile);
    // A body that falls across the player's former position cannot trap them.
    Box expanded{{-.5f,0,17.3f},{.5f,.4f,18.5f}};
    Player escape;
    for(int i=0;i<90;++i) CHECK(level.world.tick(escape,{right},{&expanded,1}));
    CHECK(!World::overlaps(escape.feet,expanded));

    // Fire through the real flight loop. Keep the same host and all contents.
    RangeState state(nullptr,true);
    auto& cast=state.actors;
    auto& medical=cast.condition(rig::guardId);
    auto target=cast.view().bodies[1];
    auto head=target.joints.head;
    auto start=head.point({0,.02f,1});
    auto stock=state.inventory;
    state.flight.launch(start,head.z*(-420));
    state.fireStep(level.world,level.collision,{});
    CHECK(medical.patient.vitals.life==Life::dead && medical.patient.wounds.front().has(rig::brain));
    CHECK(cast.view().bodies[1].subject==Subject::dead && cast.handle(rig::guardId)==target.handle);
    for(int i=0;i<240;++i) CHECK(state.tick(level.world,level.collision,{}));
    auto down=cast.view().bodies[1];
    CHECK(medical.fall.settled && down.hull.hi.y<1 && down.joints.head.o.y<.55f);
    auto settled=down.joints;
    for(int i=0;i<20;++i) CHECK(state.tick(level.world,level.collision,{}));
    CHECK(cast.view().bodies[1].joints==settled);
    CHECK(state.inventory==stock && down.host==target.host);
    state.player.feet=down.joints.chest.o+Vec{0,-down.joints.chest.o.y,1};
    state.player.pitch=-.94f;
    Nearby nearby;
    state.focus(level.world,level.collision,nearby);
    CHECK(nearby.soldier==target.host);
    int gun=target.kit.rifle;
    Input take;
    take.transfer={gun,{Store::primary,target.host},Store::primary};
    CHECK(state.tick(level.world,level.collision,take));
    CHECK(state.lastTransfer==Result::ok && state.inventory.primary()==gun);
    CHECK(state.tick(level.world,level.collision,{reset}));
    CHECK(medical.patient.wounds.empty() && !medical.fall.active() && state.inventory==stock);
}

void checkResponses() {
    namespace rig=top::range::infantry;
    using rig::Region;
    rig::Soldier guard{rig::Role::guard};
    auto base=guard.pose();
    auto pose=[&](Region region,int side,Vec velocity) {
        auto soldier=guard;
        soldier.record({0,{},region,side},base.chest.point({side*.2f,.36f,0}),velocity,base.chest);
        soldier.reaction.remaining=34;
        auto hit=soldier.pose();
        soldier.reaction.remaining=0;
        CHECK(soldier.pose().head.o==base.head.o);
        for(int i:{0,1}) {
            CHECK(hit.boot[i].o==base.boot[i].o);
            CHECK(std::abs(rig::length(hit.shin[i].o-hit.boot[i].o)-.448f)<.0001f);
            CHECK(std::abs(rig::length(hit.forearm[i].o-hit.hand[i].o)-.344f)<.0001f);
        }
        return hit;
    };
    Vec shot=base.chest.z*(-420.f);
    auto leg=pose(Region::leg,1,shot),torso=pose(Region::torso,1,shot);
    CHECK(leg.pelvis.o.y<torso.pelvis.o.y-.06f);
    CHECK(rig::length(torso.chest.z-pose(Region::torso,-1,shot).chest.z)>.3f);
    CHECK(rig::length(pose(Region::arm,1,shot).forearm[1].o-pose(Region::arm,-1,shot).forearm[1].o)>.04f);
    CHECK(rig::length(pose(Region::head,0,shot).head.z-pose(Region::torso,0,shot).head.z)>.06f);
    auto a=pose(Region::torso,0,shot),b=pose(Region::torso,0,shot*(-1.f));
    CHECK(rig::length(a.head.o-b.head.o)>.18f);
    CHECK(rig::length(a.head.o-base.head.o)>rig::length(pose(Region::torso,0,shot*.5f).head.o-base.head.o));
}

void checkConsumers() {
    Contacts contacts;
    Effects visuals;
    ContactReader sound;
    for(int i=0;i<96;++i) contacts.add({float(i),0,0},Surface::ordinary);
    CHECK(visuals.update(contacts.view()).debris.size()==96 && visuals.update(contacts.view()).particles.size()==96);
    CHECK(visuals.update(contacts.view()).debris.size()==96 && visuals.update(contacts.view()).particles.size()==96);
    CHECK(sound.read(contacts.view()).size()==96 && sound.read(contacts.view()).empty());
    contacts.tick=120;
    CHECK(visuals.update(contacts.view()).particles.empty());
    contacts.add({1,0,0},Surface::demonstration);
    contacts.add({2,0,0},Surface::demonstration);
    const auto& frame=visuals.update(contacts.view());
    CHECK(frame.lights.size()==2 && frame.lights[0].point.x==1 && frame.lights[1].point.x==2);
    CHECK(sound.read(contacts.view()).size()==2);
    contacts.tick+=25;
    CHECK(visuals.update(contacts.view()).lights.empty() && frame.particles.size()==2*264);
    contacts.reset();
    contacts.add({},Surface::ordinary,2);
    CHECK(visuals.update(contacts.view()).particles.empty());
    CHECK(sound.read(contacts.view()).size()==1);

    // Equal-length streams in different worlds must not share cursors.
    Contacts another;
    another.add({4,0,0},Surface::steel);
    CHECK(sound.read(another.view()).size()==1);
    const auto& replacement=visuals.update(another.view());
    CHECK(replacement.particles.size()==1 && replacement.bursts.size()==1);
    auto stable=replacement.bursts;
    CHECK(visuals.update(another.view()).bursts==stable);
    another.tick=26;
    CHECK(visuals.update(another.view()).bursts==stable);
    another.tick=27;
    CHECK(visuals.update(another.view()).bursts.empty());
    // A paused consumer may wake on the same low 16 bits of a later clock.
    another.tick=65534;
    another.add({},Surface::panel,0,{0,0,400},{0,0,-1});
    CHECK(visuals.update(another.view()).bursts.size()==1);
    another.tick=65539;
    CHECK(visuals.update(another.view()).bursts.size()==1);
    another.tick+=65536;
    CHECK(visuals.update(another.view()).bursts.empty());
    for(int i=0;i<520;++i) another.add({},Surface::steel);
    CHECK(visuals.update(another.view()).bursts.size()==512 && replacement.overflow==8);
    Projectiles tracers;
    tracers.launch({0,1,0},{0,0,-420},Ammo::tracer);
    tracers.launch({0,1,0},{0,0,-420},Ammo::ball);
    int seen=0;
    tracers.streaks([&](Streak t){++seen;CHECK(t.segment==Vec{});});
    CHECK(seen==1);
    tracers.rounds.front().ticks-=2;
    for(int i=0;i<3;++i) tracers.streaks([&](Streak t){++seen; CHECK(std::abs(t.segment.z+1.26f)<.001f);});
    tracers.rounds.front().ticks=0;
    tracers.streaks([&](Streak){++seen;});
    CHECK(seen==4);
    Contacts shorter;
    CHECK(sound.read(shorter.view()).empty());
    CHECK(visuals.update(shorter.view()).particles.empty());

    Mixer mixer;
    RangeAudio audio;
    Sight empty;
    Player listener;
    Mixer::Block block{};
    auto silent=[&] {
        mixer.mix(listener,block);
        return std::all_of(block.begin(),block.end(),[](auto sample){return sample==0;});
    };
    audio.update(mixer,false,empty,listener,{}, {},contacts.view());
    audio.update(mixer,true,empty,listener,{}, {},contacts.view());
    CHECK(silent());
    contacts.add(listener.camera(),Surface::steel);
    audio.update(mixer,true,empty,listener,{}, {},contacts.view());
    CHECK(!silent());
    Contacts replacementLog;
    audio.update(mixer,true,empty,listener,{}, {},replacementLog.view());
    CHECK(silent());
    contacts.add(listener.camera(),Surface::steel);
    audio.update(mixer,true,empty,listener,{}, {},contacts.view());
    CHECK(!silent());
    contacts.reset();
    audio.update(mixer,true,empty,listener,{}, {},contacts.view());
    CHECK(silent());
    for(int i=0;i<32;++i) CHECK(mixer.start(Cue::thud,1,{},listener));
    CHECK(!mixer.start(Cue::thud,1,{},listener) && mixer.droppedVoices()==1);
}

void checkBlasts() {
    Contacts hits;
    Effects early,late;
    hits.add({1,1,0},Surface::demonstration,0,{3,-1,-4});
    auto first=early.update(hits.view());
    CHECK(first.lights.size()==1 && first.particles.size()==284);
    SmokeGrid grid;
    grid.build(first.particles);
    CHECK(grid.sprites.size()==172 && grid.cells.size()==48*48*48);
    auto smoke=first.particles.front();
    std::array parcels{smoke,smoke};
    grid.build({parcels.data(),1});
    constexpr int mid=SmokeGrid::side/2;
    constexpr auto centre=SmokeGrid::index(mid,mid,mid);
    float density=grid.cells[centre].smoke;
    CHECK(density>0 && grid.cells[SmokeGrid::index(mid,mid,0)].smoke==0);
    grid.build(parcels);
    CHECK(grid.cells[centre].smoke==2*density && grid.sprites.empty());
    parcels[0].style.z=0;
    grid.build({parcels.data(),1});
    CHECK(grid.cells.empty() && grid.sprites.size()==1);
    CHECK(smoke.style.x==float(ParticleKind::smoke));
    CHECK(first.particles.back().style.x==float(ParticleKind::flash));
    CHECK(std::abs(smoke.point.x-(1-.36f*.6f))<.0001f && std::abs(smoke.point.z-.36f*.8f)<.0001f);
    hits.add({1,1,0},Surface::demonstration,0,{-3,0,4});
    auto both=early.update(hits.view());
    CHECK(both.particles.size()==568 && both.particles[284].point.z<0);
    CHECK(both.particles[284].variation!=smoke.variation);
    hits.tick=5;
    auto pair=early.update(hits.view());
    CHECK(pair.lights.size()==2 && pair.particles.size()>=528);
    CHECK(pair.lights[0].intensity<first.lights.front().intensity);
    CHECK(pair.particles.front().point!=smoke.point);
    CHECK(pair.particles.front().velocity!=smoke.velocity);
    CHECK(early.update(hits.view()).particles==pair.particles);
    // A different wind after emission must affect the same live particles.
    Effects gust;
    CHECK(gust.update(hits.view()).particles==pair.particles);
    hits.tick=25;
    const auto& caughtUp=late.update(hits.view());
    const auto& current=early.update(hits.view());
    CHECK(caughtUp.lights.empty() && current.lights.empty());
    CHECK(current.particles.size()==528 && caughtUp.particles==current.particles);
    CHECK(current.particles.front().style.y==.25f);
    SmokeGrid delayed;
    grid.build(current.particles);
    delayed.build(caughtUp.particles);
    CHECK(grid.cells==delayed.cells && current.flow==caughtUp.flow);
    auto blown=gust.update(hits.view(),nullptr,{-4,0,0});
    CHECK(blown.particles.front().point.x<current.particles.front().point.x);
    hits.tick=350;
    hits.add({},Surface::demonstration);
    const auto& mixed=early.update(hits.view());
    CHECK(mixed.lights.size()==1 && mixed.particles.size()==2*48+284);
    hits.tick=600;
    CHECK(early.update(hits.view()).particles.size()==late.update(hits.view()).particles.size());
    CHECK(!early.update(hits.view()).particles.empty());
    hits.tick=950;
    CHECK(early.update(hits.view()).particles.empty());
    CHECK(late.update(hits.view()).particles.empty());
    CHECK(hits.entries.size()==3);

    Particle clod{ParticleKind::clod,{0,.03f,0},{1,-3,0},{},.02f,0,0,-9.81f,.5f,1,200};
    CHECK(clod.step({},&ridgeTerrain) && clod.bounced && clod.velocity.y>0);
    CHECK(clod.position.y>=0 && clod.velocity.x<1);
    CHECK(!clod.advance(60,{},&ridgeTerrain));
}

void checkReplayReset() {
    World world{ridgeTerrain};
    Sight wall;
    auto build=[&](Surface tag) {
        wall=Sight{};
        wall.triangle({-5,0,14},{5,0,14},{0,6,14},tag);
    };
    for(bool alter:{false,true}) {
        build(Surface::ordinary);
        Simulation sim(world,wall,Capture::diagnostic);
        for(int i=0;i<2;++i) {
            Input shot{};
            shot.selectRifle=shot.fire=true;
            CHECK(sim.pump(40ms,shot) && sim.contacts().entries.size()==1);
            Input restart{reset};
            CHECK(sim.pump(10ms,restart) && sim.contacts().entries.empty());
        }
        // Change only the material. Counts and final state are identical.
        if(alter) build(Surface::steel);
        CHECK(sim.verify()==!alter);
    }
}

void checkHeadless() {
    Scene visible(Scene::Layout::range),headless(Scene::Layout::range,false);
    CHECK(!visible.mesh.empty() && headless.mesh.empty());
    RangeState a,b;
    Effects effects;
    for(int i=0;i<200;++i) {
        Input action;
        action.observing=true;
        action.selectRifle=i==0;
        action.mx=i==0 ? 155 : 0;
        action.my=i==0 ? -14 : 0;
        action.fire=i>=20 && i%20==0;
        CHECK(a.tick(visible.world,visible.collision,action));
        CHECK(b.tick(headless.world,headless.collision,action));
        if(i%3==0) effects.update(a.contacts.view());
        CHECK(a==b);
    }
    CHECK(!a.contacts.entries.empty());
    CHECK(a.contacts.entries.front().surface==Surface::demonstration);
    CHECK(a.contacts.entries.front().incident.z<0);
    CHECK(!a.score.count);
    // Actual plate and synthetic contact must select the same recipe.
    Contacts synthetic;
    synthetic.add(a.contacts.entries.front().point,Surface::demonstration);
    Effects fixture;
    const auto& demo=fixture.update(synthetic.view());
    const auto& live=effects.update(a.contacts.view());
    CHECK(demo.particles.size()==284 && !live.particles.empty());
    CHECK(demo.soft && live.soft && demo.particles.front().style.x==live.particles.front().style.x);
    // A plate with the same paint and an ordinary contact tag stays ordinary.
    Scene painted(Scene::Empty{});
    painted.box(0,0,10,2,2,.1f,0x252622,true,12);
    RangeState ordinary;
    ordinary.flight.launch({0,1,11},{0,0,-200});
    ordinary.fireStep(painted.world,painted.collision,{});
    CHECK(ordinary.contacts.entries.size()==1 && !ordinary.score.count);
    CHECK(responseFor(ordinary.contacts.entries.front())==Response::dirt);
}

float levelSurface(int,int) { return 2.f; }

void checkPublication(const World& world,const Sight& geometry) {
    namespace rig=top::range::infantry;
    top::Batch workers(2,2);
    RangeState serial,parallel(&workers);
    Simulation session(world,geometry,Capture::diagnostic,&workers);
    for(int tick=0;tick<200;++tick) {
        Input in{};
        in.observing=true;
        if(!tick) {
            in.selectRifle=true;
            in.mx=221;
            in.my=15;
        }
        in.toggleFreeze=tick==0 || tick==27;
        in.fire=tick==24;
        in.toggleInfantry=tick==72 || tick==87;
        if(tick==150) in.keys=reset;
        auto revision=serial.actors.view().revision;
        CHECK(serial.tick(world,geometry,in) && parallel.tick(world,geometry,in));
        CHECK(session.pump(10ms,in));
        CHECK(serial==parallel && session.actors()==serial.actors);
        auto a=serial.actors.view(),b=parallel.actors.view();
        CHECK(a.revision==b.revision && a.bodies.size()==b.bodies.size());
        if(tick<24) CHECK(a.revision==revision);
        if(tick==26) CHECK(serial.actors.get(rig::guardId).contacts==1);
        for(std::size_t i=0;i<a.bodies.size();++i) {
            auto& x=a.bodies[i];
            auto& y=b.bodies[i];
            CHECK(x.handle!=y.handle && x.role==y.role && x.joints==y.joints);
            auto id=rig::roster[i].id;
            CHECK(x.joints==serial.actors.condition(id).pose(serial.actors.get(id)));
        }
    }
    CHECK(session.verify());
    top::Batch small(1,1);
    rig::Actors inlineGroup(&small);
    CHECK(inlineGroup.view().bodies.size()==2);
}

void checkSoldierAccess() {
    namespace rig=top::range::infantry;
    Scene level(Scene::Layout::grid,false);
    auto& rules=level.world.equipment;
    CHECK(rules(Subject::dead)==Access::full && rules(Subject::unconscious)==Access::full &&
          rules(Subject::surrendered)==Access::full && rules(Subject::friendly)==Access::backpack &&
          rules(Subject::hostile)==Access::denied);
    top::Batch pool(2,2);
    Simulation sim(level.world,level.collision,Capture::diagnostic,&pool);
    auto step=[&](Input in={},int ticks=1) {
        while(ticks--) CHECK(sim.pump(10ms,in));
    };
    auto move=[&](Transfer t,Result expected=Result::ok) {
        Input in;
        in.transfer=t;
        step(in);
        CHECK(sim.lastTransfer()==expected);
    };
    auto& kit=sim.inventory();
    auto initial=kit;
    auto dead=sim.actors().get(rig::casualtyId);
    int host=dead.host;
    int rifle=dead.kit.rifle;
    int spare=kit.first(contentsOf(dead.kit.vest));
    auto gunSlot=Store{Store::primary,host};
    Transfer take{rifle,gunSlot,Store::primary};
    move(take,Result::unreachable);
    step({right},32);
    step({},24);
    step({0,420,405});
    CHECK(sim.nearby().soldier==host);
    CHECK(kit.carried()==60 && kit.where(rifle)==gunSlot);
    CHECK(kit.chamber(rifle)!=kit.chamber() && kit.loaded(rifle)==19);
    move({sim.actors().get(rig::guardId).kit.rifle,{Store::primary,sim.actors().get(rig::guardId).host},Store::primary},Result::unreachable);
    auto oldRequest=kit.request(take);
    move(oldRequest);
    CHECK(kit.primary()==rifle && kit.chamber()==initial.chamber(rifle) && kit.seated()==initial.seated(rifle));
    CHECK(kit.chamber(17)==20 && kit.seated(17)==0 && kit.where(17)==gunSlot);
    move({17,gunSlot,Store::primary});
    CHECK(kit==initial);
    move(oldRequest,Result::stale);
    move({spare,contentsOf(dead.kit.vest),contentsOf(21)});
    CHECK(kit.carried()==80 && kit.ammoStore(spare)==initial.ammoStore(spare));
    move({spare,contentsOf(dead.kit.vest),contentsOf(21)},Result::stale);
    move({dead.kit.bag,{Store::ruck,host},Store::ruck});
    CHECK(kit.first({Store::ruck,host})==21 && kit.where(spare)==contentsOf(21) && kit.carried()==60);
    move({dead.kit.head,{Store::head,host},contentsOf(dead.kit.bag)});
    CHECK(sim.actors().get(rig::casualtyId).kit.head<0);
    Input hide;
    hide.toggleInfantry=true;
    step(hide);
    CHECK(!sim.nearby().hasSource());
    move(take,Result::unreachable);
    step(hide);
    CHECK(sim.nearby().soldier==host && sim.actors().get(rig::casualtyId).kit.head<0);
    move({15,contentsOf(21),Store::muzzle});
    step({0,-900,0});
    CHECK(!kit.work.active() && sim.lastTransfer()==Result::unreachable);
    step({0,900,0});
    step({},175);
    CHECK(!kit.work.active() && !kit.fittings().brake && kit.where(15)==contentsOf(21));
    step({reset});
    CHECK(kit==initial && sim.actors().get(rig::casualtyId).kit.head>=0 && sim.verify());

    RangeState range(nullptr,true);
    auto aim=[&](int id) {
        auto& s=range.actors.get(id);
        range.player.feet=s.feet()+Vec{0,0,1.2f};
        range.player.pitch=-.32f;
        Nearby access;
        range.focus(level.world,level.collision,access);
        return access;
    };
    CHECK(!aim(rig::guardId).hasSource());
    auto friendly=aim(rig::patrolId);
    auto& ally=range.actors.get(rig::patrolId);
    CHECK(friendly.sharedPack==ally.kit.bag && !friendly.soldier);
    auto& stock=range.inventory;
    auto hit=range.interactionHit(level.world,level.collision);
    auto anchor=interactionAnchor({hit,friendly,{}},range.player,stock,
        {level.world,level.collision,range.actors.view()},Action::equipment);
    CHECK(anchor.source==InteractionAnchor::pack);
    auto pack=contentsOf(friendly.sharedPack);
    CHECK(stock.check({ally.kit.bag,{Store::ruck,ally.host},Store::ruck},false,friendly)==Result::unreachable);
    CHECK(stock.check({ally.kit.rifle,{Store::primary,ally.host},Store::primary},false,friendly)==Result::unreachable);
    CHECK(stock.check({stock.first(pack),pack,contentsOf(21)},false,friendly)==Result::ok);
    InventoryMenu menu;
    menu.sync(stock,false,false,Result::ok,false,friendly);
    CHECK(menu.state.total(0)==2 && menu.state.storage(0)==pack);
    rules.permissions[int(Subject::friendly)]=Access::denied;
    CHECK(!aim(rig::patrolId).hasSource());
    rules.permissions[int(Subject::friendly)]=Access::full;
    CHECK(aim(rig::patrolId).soldier==ally.host);
    Scene obstruction(Scene::Empty{});
    auto p=range.player.feet;
    obstruction.box(p.x,0,p.z-.5f,3,3,.1f,0,true);
    Nearby blocked;
    range.focus(level.world,obstruction.collision,blocked);
    CHECK(!blocked.hasSource());
}

void checkComponents() {
    Inventory kit;
    auto original=kit;
    int pack=kit.add(Item::pack,Store::crate);
    CHECK(pack>=0 && kit.owner(contentsOf(pack))==pack);
    int aid=kit.add(Item::aid,contentsOf(pack));
    CHECK(aid>=0 && kit.used(contentsOf(pack))==9 && kit.used(contentsOf(21))==18);
    CHECK(kit.load()==original.load());
    auto take=kit.request({pack,Store::crate,Store::ruck});
    CHECK(kit.move(take,false)==Result::unreachable);
    CHECK(kit.move(take,true)==Result::ok && kit.where(21)==Store::crate);
    CHECK(kit.where(aid)==contentsOf(pack) && kit.where(9)==contentsOf(21));
    CHECK(kit.move({pack,Store::ruck,contentsOf(pack)},true)==Result::incompatible);
    CHECK(kit.move({21,Store::crate,contentsOf(pack)},true)==Result::incompatible);
    CHECK(kit.move({21,Store::crate,Store::ruck},true)==Result::ok);
    auto returned=kit;
    CHECK(kit.move(take,true)==Result::stale && kit==returned);
    CHECK(kit.move({aid,contentsOf(pack),contentsOf(21)},false)==Result::unreachable);
    CHECK(kit.move({aid,contentsOf(pack),contentsOf(21)},true)==Result::ok);
    CHECK(kit.used(contentsOf(pack))==0 && kit.used(contentsOf(21))==27);
    CHECK(kit.move({21,Store::ruck,Store::crate},true)==Result::ok);
    InventoryMenu menu;
    menu.sync(kit,true,false,Result::ok,false);
    CHECK(menu.state.quantity(21)==1 && menu.state.quantity(pack)==1);
    CHECK(menu.state.visible(0,pack) && menu.state.visible(0,21));

    // Explicit host capabilities, independent of a soldier or vehicle type.
    Inventory stock(loadout,{0,60,true});
    int rack=stock.addHost({bit(Store::primary)});
    int bin=stock.addHost({0,6,false});
    CHECK(stock.add(Item::pack,{Store::crate,bin})==-1);
    CHECK(stock.add(Item::radio,{Store::radio,rack})==-1);
    int med=stock.add(Item::dressing,{Store::crate,bin});
    CHECK(med>=0 && stock.add(Item::water,{Store::crate,bin})==-1);
    Transfer withdraw{med,{Store::crate,bin},Store::crate};
    CHECK(stock.move(withdraw,true)==Result::unreachable);
    GroundAccess access;
    access.nearby.add(bin);
    CHECK(stock.move(withdraw,true,access)==Result::ok);
    int a=stock.add(Item::rifle,Store::primary);
    int b=stock.add(Item::rifle,{Store::primary,rack});
    int x=stock.add(Item::mag,{Store::well,a});
    int y=stock.add(Item::mag,{Store::well,b});
    CHECK(a>=0 && b>=0 && x>=0 && y>=0);
    CHECK(stock.add(Item::mag,{Store::well,a})==-1);
    CHECK(stock.add(Item::brake,{Store::optic,b})==-1);
    CHECK(stock.add(Item::brake,{Store::muzzle,b})>=0);
    CHECK(stock.add(Item::reflex,{Store::optic,a})>=0);
    stock.ammoStore(x).order={1,2};
    stock.ammoStore(y).order={61,62};
    stock.ammoStore(x).count=stock.ammoStore(y).count=2;
    stock.cycle();
    CHECK(stock.chamber(a)==2 && !stock.chamber(b) && stock.loaded(a)==1 && stock.loaded(b)==2);
    CHECK(stock.fittings().reflex && !stock.fittings().brake);
    access.placement=Vec{0,0,17};
    CHECK(stock.move({a,Store::primary,Store::ground},false,access)==Result::ok);
    CHECK(!stock.hasRifle() && !stock.load());
    access.nearby.add(rack);
    CHECK(stock.move({b,{Store::primary,rack},Store::primary},false,access)==Result::ok);
    stock.cycle();
    CHECK(stock.chamber()==62 && stock.seated()==y && stock.fittings().brake && !stock.fittings().reflex);
    CHECK(stock.move({b,Store::primary,{Store::primary,rack}},false,access)==Result::ok);
    access.nearby.add(a);
    CHECK(stock.move({a,Store::ground,Store::primary},false,access)==Result::ok);
    CHECK(stock.chamber()==2 && stock.seated()==x && stock.fittings().reflex && !stock.fittings().brake);
    CHECK(stock.chamber(b)==62 && stock.seated(b)==y && stock.ammoStore(y).order[0]==61);

    Scene scene(Scene::Layout::grid,false);
    Player viewer;
    viewer.pitch=-1.04f;
    Inventory large(loadout,{0,600,true});
    for(int i=0;i<70;++i) CHECK(large.add(Item::dressing,Store::crate)==i);
    GroundItems loose{viewer,large,{scene.world,scene.collision}};
    Transfer drop{69,Store::crate,Store::ground};
    CHECK(large.move(drop,true,loose.access(drop))==Result::ok && loose.nearby().contains(69));
    Transfer bad{69,Store::ground,contentsOf(99999)};
    CHECK(large.move(bad,false,loose.access(bad))==Result::unreachable);
    CHECK(large.where(69)==Store::ground);
    auto old=original.request({1,contentsOf(20),contentsOf(21)});
    original.resetStock();
    CHECK(original.move(old,false)==Result::stale);
}

void checkAmmoBoxes() {
    Scene level(Scene::Layout::grid,false);
    Simulation sim(level.world,level.collision,Capture::diagnostic);
    auto step=[&](Input in={},int ticks=1) {
        while(ticks--) CHECK(sim.pump(10ms,in));
    };
    auto move=[&](Transfer t,Result expected=Result::ok) {
        Input in;
        in.transfer=t;
        step(in);
        CHECK(sim.lastTransfer()==expected);
    };
    const auto& kit=sim.inventory();
    const auto initial=kit;
    int ball=-1,tracer=-1;
    for(auto& a:kit.ammunition) if(kit.kind(a.id)==Item::ammoBox) {
        CHECK(kit.where(a.id)==Store::crate && !kit.magazine(a.id));
        if(kit.nextRound(a.id)==Ammo::ball) ball=a.id;
        if(kit.nextRound(a.id)==Ammo::tracer) tracer=a.id;
    }
    CHECK(ball>=0 && tracer>=0 && kit.rounds(ball)==60 && kit.rounds(tracer)==20);
    auto conserved=[&] {
        std::array<bool,336> seen{};
        auto add=[&](Cartridge token) {
            CHECK(token>0 && token<seen.size() && !seen[token]);
            seen[token]=true;
        };
        for(auto& a:kit.ammunition) {
            CHECK(a.count>=0 && a.count<=kit.info(a.id).rounds);
            for(int i=0;i<a.count;++i) add(a.order[i]);
        }
        for(auto& w:kit.weapons) add(w.chamber);
        for(int i=1;i<336;++i) CHECK(seen[i]==(i<=200 || i>=256));
    };
    conserved();
    auto vest=contentsOf(20),pack=contentsOf(21);
    Transfer fill{ball,Store::crate,Store::crate,tracer};
    move(fill,Result::unreachable);
    step({0,-436,289});
    move({tracer,Store::crate,Store::crate,ball},Result::full);
    move({ball,Store::crate,Store::well,0},Result::incompatible);
    auto old=kit.request(fill);
    move(old);
    step({},25);
    CHECK(kit.rounds(tracer)==21 && kit.nextRound(tracer)==Ammo::ball);
    step({0,436,-289});
    CHECK(!kit.work.active() && sim.lastTransfer()==Result::unreachable);
    step({0,-436,289});
    move(old,Result::stale);
    move(fill);
    step({},39*25);
    CHECK(!kit.work.active() && kit.rounds(ball)==20 && kit.rounds(tracer)==60);
    conserved();
    move({ball,Store::crate,pack});
    CHECK(kit.load()==initial.load()+95+20*12 && kit.carried()==60);
    move({ball,pack,Store::well},Result::incompatible);
    move({tracer,Store::crate,pack});
    CHECK(kit.replacement()==1 && kit.carried()==60);
    move({1,vest,pack,ball});
    step({},100+20*25);
    CHECK(kit.rounds(1)==0 && kit.rounds(ball)==40 && kit.carried()==40);
    move({1,vest,pack,ball},Result::empty);
    move({tracer,pack,vest,1,true});
    step({},125);
    CHECK(!kit.work.active() && kit.rounds(1)==1 && kit.ammoStore(1).order[0]>255);
    CHECK(kit.chamber()==initial.chamber() && kit.load()==initial.load()+190+80*12);
    conserved();
    step({0,436,176});
    move({tracer,pack,Store::ground});
    CHECK(sim.nearby().contains(tracer));
    move({1,vest,Store::ground,tracer,true});
    step({},25);
    CHECK(kit.rounds(1)==0 && kit.rounds(tracer)==60);
    move({tracer,Store::ground,vest,1});
    step({},25);
    Input stop;
    stop.cancelWork=true;
    step(stop);
    move({tracer,Store::ground,pack});
    CHECK(kit.rounds(tracer)==59 && kit.rounds(1)==1);
    conserved();
    // A boxed round must retain all its bits through seating and chambering.
    auto rifle=kit;
    CHECK(rifle.removeMagazine({}) && rifle.insertMagazine(1));
    rifle.cycle();
    CHECK(rifle.chamber()==kit.ammoStore(1).order[0] && rifle.chamber()>255);
    CHECK(ammoType(rifle.chamber())==Ammo::ball);
    step({reset});
    CHECK(kit==initial && sim.verify());
}

void checkInventory() {
    Inventory bag;
    const auto initial=bag;
    InventoryMenu menu;
    menu.sync(initial,true,false,Result::ok,false);
    CHECK(menu.state.total(2)==3 && menu.state.quantity(1)==1);
    auto partial=initial;
    partial.ammoStore(3).order=partial.ammoStore(2).order;
    menu.sync(partial,true,false,Result::ok,false);
    CHECK(menu.state.quantity(2)==1);
    partial.ammoStore(1).order=partial.ammoStore(2).order;
    menu.sync(partial,true,false,Result::ok,false);
    CHECK(menu.state.total(2)==3 && menu.state.quantity(1)==1);
    partial.ammoStore(1).count=9;
    menu.sync(partial,true,false,Result::ok,false);
    CHECK(menu.state.total(2)==3 && menu.state.item(2,1)==2);
    Transfer request;
    menu.point(30,289);
    menu.down();
    menu.up(request);
    CHECK(menu.state.filter==1 && menu.state.total(0)==2 && request.id==-1);
    // The same hit regions work after scaling and letterboxing.
    menu.pointer(408,326,640,720);
    menu.down();
    menu.up(request);
    CHECK(request.id==-1 && menu.state.selected==1);
    menu.pointer(534,405,640,720);
    menu.down();
    menu.up(request);
    CHECK(request.id==1 && request.from==contentsOf(20) && request.to==contentsOf(21));
    menu.point(1250,14);
    CHECK(menu.state.column==Store::none && menu.state.hover<0);

    CHECK(bag.move({-2,contentsOf(20),contentsOf(21)},true)==Result::stale);
    CHECK(bag.move({bag.count(),contentsOf(21),Store::crate},true)==Result::stale);
    CHECK(bag.move({0,Store::well,Store::crate},true)==Result::incompatible);
    CHECK(bag.move({1,contentsOf(20),Store::head},true)==Result::incompatible);
    CHECK(bag.move({11,Store::crate,contentsOf(19)},true)==Result::full);
    CHECK(bag.move({1,contentsOf(20),Store::crate},false)==Result::unreachable);
    CHECK(bag==initial);
    CHECK(bag.move({4,Store::head,contentsOf(21)},false)==Result::ok);
    CHECK(bag.move({4,Store::head,contentsOf(21)},false)==Result::stale);
    CHECK(bag.move({4,contentsOf(21),Store::head},false)==Result::ok && bag==initial);
    Scene lane(Scene::Layout::range,false);
    auto& world=lane.world;
    auto& sight=lane.collision;
    Simulation trial(world,sight,Capture::diagnostic);
    Input input;
    input.transfer={11,Store::crate,contentsOf(21)};
    CHECK(!trial.crateInReach() && trial.pump(10ms,input));
    CHECK(trial.lastTransfer()==Result::unreachable && trial.inventory()==initial);
    input.mx=-436;
    input.my=289;
    CHECK(trial.pump(10ms,input) && trial.crateInReach());
    input.transfer={11,Store::crate,contentsOf(21)};
    CHECK(trial.pump(5ms,input) && input.transfer.id==11);
    CHECK(trial.pump(35ms,input) && input.transfer.id==-1 && trial.lastTransfer()==Result::ok);
    CHECK(trial.inventory().load()==initial.load()+2400);
    input.keys=reset;
    CHECK(trial.pump(10ms,input) && trial.inventory()==initial && trial.verify());

    RangeState light,heavy;
    heavy.inventory=bag;
    CHECK(heavy.inventory.move({11,Store::crate,contentsOf(21)},true)==Result::ok);
    for(int i=0;i<50;++i) CHECK(light.tick(world,sight,{forward}) && heavy.tick(world,sight,{forward}));
    CHECK(light.player.feet==heavy.player.feet && light.player.velocity==heavy.player.velocity);
    CHECK(light.tick(world,sight,{jump}) && heavy.tick(world,sight,{jump}));
    CHECK(light.player.velocity.y>heavy.player.velocity.y && heavy.player.velocity.y>0);

    RangeState slow;
    auto& kit=slow.inventory;
    for(int i:{1,2,3}) CHECK(kit.move({i,contentsOf(20),Store::crate},true)==Result::ok);
    CHECK(kit.carried()==0 && kit.replacement()==Inventory::none);
    CHECK(kit.move({2,Store::crate,contentsOf(21)},true)==Result::ok);
    Input load;
    load.selectRifle=load.reload=true;
    CHECK(slow.tick(world,sight,load) && slow.weapon.fetching==100);
    Input move;
    move.transfer={2,contentsOf(21),contentsOf(20)};
    CHECK(slow.tick(world,sight,move) && slow.lastTransfer==Result::busy);
    for(int i=1;i<250;++i) CHECK(slow.tick(world,sight,{}));
    CHECK(!slow.weapon.loading && kit.seated()==2 && slow.weapon.ammo(kit)==21 && kit.carried()==19);
}

void checkEquipmentWork() {
    Inventory kit;
    const auto original=kit;
    CHECK(kit.move({15,contentsOf(21),Store::optic},false)==Result::incompatible);
    CHECK(kit.move({1,contentsOf(20),Store::well,0},false)==Result::incompatible);
    CHECK(kit.move({1,contentsOf(20),contentsOf(20),2},false)==Result::full);
    CHECK(kit.move({1,contentsOf(20),contentsOf(20),1},false)==Result::stale);
    CHECK(kit.move({1,contentsOf(20),contentsOf(21),9},false)==Result::incompatible);
    CHECK(kit==original);
    CHECK(kit.move({14,Store::optic,Store::crate},true)==Result::ok);
    for(int i=0;i<69;++i) CHECK(kit.advance(true)==Result::ok);
    CHECK(kit.advance(false)==Result::unreachable && kit==original);

    Scene lane(Scene::Layout::range,false);
    Simulation session(lane.world,lane.collision,Capture::diagnostic);
    auto pump=[&](int ticks,Input in={}) {
        while(ticks--) CHECK(session.pump(10ms,in));
    };
    Input select;
    select.selectRifle=true;
    pump(1,select);
    auto shoot=[&](int n) {
        for(int i=0;i<n;++i) {
            Input shot;
            shot.fire=true;
            pump(Rifle{}.interval,shot);
        }
        Input load;
        load.reload=true;
        pump(151,load);
    };
    shoot(5);
    shoot(7);
    const auto& bag=session.inventory();
    CHECK(bag.ammoStore(0).count==14 && bag.ammoStore(1).count==13 && bag.seated()==2);
    auto chamber=session.inventory().chamber();
    auto donor=bag.ammoStore(0).order;
    InventoryMenu menu;
    menu.sync(bag,false,false,Result::ok,false);
    Input pack;
    auto click=[&](int x,int y) {
        menu.point(x,y);
        menu.down();
        menu.up(pack.transfer);
    };
    click(1090,190);
    CHECK(menu.state.selected<0 && menu.state.total(2)==3);
    click(700,365);
    click(700,431);
    CHECK(pack.transfer.id==0 && pack.transfer.target==1);
    pump(25,pack);
    CHECK(bag.work.active() && bag.ammoStore(0).count==14);
    pump(26);
    CHECK(bag.ammoStore(0).count==12 && bag.ammoStore(1).count==15);
    Input cancel;
    cancel.cancelWork=true;
    pump(40,cancel);
    CHECK(!bag.work.active() && bag.ammoStore(1).count==15 && bag.ammoStore(1).order[14]==donor[12]);
    pump(1,pack);
    CHECK(session.lastTransfer()==Result::stale && !bag.work.active());
    pack.transfer=bag.request(pack.transfer);
    pump(126,pack);
    CHECK(bag.ammoStore(1).count==20 && bag.ammoStore(0).count==7 && !bag.work.active());
    for(int i=0;i<7;++i) CHECK(bag.ammoStore(1).order[13+i]==donor[13-i]);
    CHECK(session.inventory().chamber()==chamber);
    std::array<bool,81> seen{};
    seen[chamber]=true;
    for(int i=0;i<4;++i) for(int j=0;j<bag.ammoStore(i).count;++j) {
        auto token=bag.ammoStore(i).order[j];
        CHECK(token>0 && token<=80 && !seen[token]);
        seen[token]=true;
    }
    CHECK(std::count(seen.begin(),seen.end(),true)==68);
    auto fit=[&](int id,Store from,Store to) {
        Input action;
        action.transfer={id,from,to};
        pump(170,action);
        CHECK(bag.work.active() && bag.where(id)==bag.resolve(from));
        pump(1);
        CHECK(!bag.work.active() && bag.where(id)==bag.resolve(to));
    };
    fit(14,Store::optic,contentsOf(21));
    fit(15,contentsOf(21),Store::muzzle);
    fit(16,contentsOf(21),Store::rail);
    auto parts=weaponView(session.weapon(),bag).fittings;
    CHECK(!parts.reflex && parts.grip && parts.brake);
    struct Limit {
        float distance;
        bool obstructed(Vec,Vec,Vec offset,float) const { return -offset.z>distance; }
    };
    Rifle standard,modified;
    Player a,b;
    a.armed=b.armed=true;
    a.pitch=b.pitch=0;
    auto loaded=bag;
    Input fire;
    fire.fire=true;
    CHECK(standard.tick(a,fire,kit,Limit{.76f}));
    CHECK(!modified.tick(b,fire,loaded,Limit{.76f}) && modified.blocked);
    b.lowered=0;
    CHECK(modified.tick(b,fire,loaded,Limit{1.f}) && b.kick<a.kick);
    fit(14,contentsOf(21),Store::optic);
    CHECK(bag.fittings().reflex);
    Input restart;
    restart.keys=reset;
    pump(1,restart);
    CHECK(session.inventory()==original && session.verify());
}

void checkGroundAndLoads() {
    Scene lane(Scene::Layout::range,false);
    Simulation session(lane.world,lane.collision,Capture::diagnostic);
    auto step=[&](Input in={},int ticks=1) {
        while(ticks--) CHECK(session.pump(10ms,in));
    };
    auto move=[&](Transfer t,Result expected=Result::ok) {
        Input in;
        in.transfer=t;
        step(in);
        CHECK(session.lastTransfer()==expected);
    };
    const auto& kit=session.inventory();
    const auto& gun=session.weapon();
    const auto original=kit;
    for(int j=0;j<20;++j) {
        CHECK(kit.nextRound(1,j)==Ammo::ball);
        CHECK(kit.nextRound(2,j)==(j%5 ? Ammo::ball : Ammo::tracer));
        CHECK(kit.nextRound(3,j)==Ammo::tracer);
    }
    InventoryMenu menu;
    menu.sync(kit,false,false,Result::ok,false);
    Input load;
    menu.point(700,431);
    menu.down();
    menu.point(600,100);
    menu.up(load.transfer);
    CHECK(load.transfer.to==Store::well && load.transfer.id==2);
    step(load,151);
    CHECK(kit.seated()==2 && kit.chamber()==20 && session.player().armed);
    for(int j=0;j<7;++j) {
        Input shoot;
        shoot.fire=true;
        step(shoot);
        auto type=j && (j-1)%5==0 ? Ammo::tracer : Ammo::ball;
        CHECK(session.flight().rounds[j].ammo==type && session.flight().rounds[j].ticks);
        step({},11);
    }
    CHECK(gun.shots==7 && kit.chamber()==54);
    Input reload;
    reload.keys=sprint;
    reload.reload=true;
    step(reload,151);
    CHECK(kit.where(2)==Store::ground && kit.ammoStore(2).count==13 && kit.seated()==1);
    CHECK(session.nearby().ids.empty());
    move({2,Store::ground,contentsOf(20)},Result::unreachable);
    step({0,0,465});
    CHECK(session.nearby().ids==std::vector<int>{2});
    move({2,Store::ground,contentsOf(20)});
    CHECK(kit.ammoStore(2).order[12]==53 && session.nearby().ids.empty());
    menu.sync(kit,false,false,Result::ok,false);
    Transfer single;
    auto click=[&](int x,int y,bool shift=false) {
        menu.point(x,y);
        menu.down();
        menu.up(single,shift);
    };
    click(700,497);
    click(700,431,true);
    CHECK(single.id==3 && single.target==2 && single.single);
    move(single);
    step({},25);
    CHECK(kit.ammoStore(3).count==19 && kit.ammoStore(2).count==14 && !kit.work.active());
    CHECK(kit.nextRound(2)==Ammo::tracer && kit.ammoStore(2).order[13]==80);
    auto before=kit;
    move({17,Store::primary,Store::ground});
    CHECK(!kit.hasRifle() && !session.player().armed && kit.load()<before.load());
    move({14,Store::optic,contentsOf(21)},Result::unreachable);
    move({2,contentsOf(20),Store::well},Result::incompatible);
    Input attempt;
    attempt.fire=attempt.selectRifle=true;
    step(attempt);
    CHECK(gun.shots==7 && !session.player().armed);
    move({17,Store::ground,Store::primary});
    CHECK(kit==before && kit.chamber()==54 && session.player().armed);
    move({18,Store::observer,Store::ground});
    Input lens;
    lens.observing=lens.selectOptics=true;
    step(lens);
    CHECK(!session.player().observing);
    move({18,Store::ground,Store::observer});
    move({4,Store::head,Store::ground});
    move({4,Store::ground,contentsOf(19)},Result::full);
    move({4,Store::ground,Store::head});
    CHECK(kit==before);
    move({14,Store::optic,Store::ground});
    step({},70);
    CHECK(kit.where(14)==Store::ground);
    move({14,Store::ground,Store::optic});
    step({0,0,-465},70);
    CHECK(session.lastTransfer()==Result::unreachable && kit.where(14)==Store::ground);
    step({reset});
    CHECK(kit==original && session.verify());

    Scene wall(Scene::Empty{});
    wall.box(0,0,17.5f,4,2,.05f,0,true);
    Player p;
    p.pitch=-1.04f;
    GroundItems loose{p,original,{wall.world,wall.collision}};
    CHECK(!loose.visible({0,0,17},true) && !loose.visible({0,0,21},false));
    CHECK(!loose.place(2));
    Inventory unplaced;
    CHECK(unplaced.move({2,contentsOf(20),Store::ground},false)==Result::blocked && unplaced==original);
}

void checkWearables() {
    Scene level(Scene::Layout::grid,false);
    CHECK(level.mesh.empty());
    for(auto p:{Vec{-95,0,80},Vec{56,0,-66},Vec{0,0,18}}) {
        CHECK(level.world.terrain.ground(p.x,p.z)==0);
        CHECK(level.collision.trace(p+Vec{0,3,0},{0,-1,0},4)==3);
    }
    CHECK(!level.world.clear({-6,0,10},1.8f));
    Simulation s(level.world,level.collision,Capture::diagnostic);
    auto step=[&](Input in) { CHECK(s.pump(10ms,in)); };
    auto move=[&](Transfer t,Result expected=Result::ok) {
        Input in;
        in.transfer=t;
        step(in);
        CHECK(s.lastTransfer()==expected);
    };
    const auto& kit=s.inventory();
    auto initial=kit;
    step({0,-436,289});
    CHECK(s.crateInReach());
    for(auto slot:{Store::jacket,Store::carrier,Store::ruck}) {
        auto pocket=kit.contents(slot);
        int original=kit.first(slot),replacement=original+3;
        CHECK(kit.used(pocket)>0);
        move({replacement,Store::crate,slot});
        CHECK(kit.first(slot)==replacement && kit.where(original)==Store::crate);
        CHECK(kit.limit(kit.contents(slot))>kit.limit(pocket));
        CHECK(kit.used(kit.contents(slot))==0 && kit.used(pocket)==initial.used(pocket));
        int child=kit.first(pocket);
        const auto stored=kit;
        InventoryMenu menu;
        auto sync=[&] { menu.sync(kit,s.crateInReach(),false,s.lastTransfer(),false); };
        auto click=[&](int x,int y) {
            Transfer request;
            menu.point(x,y);
            menu.down();
            menu.up(request);
            CHECK(request.id==-1);
        };
        sync();
        click(275,563);
        CHECK(menu.state.opened==pocket && menu.state.item(0,0)==child);
        click(70,365);
        CHECK(menu.state.selected==child);
        step({0,436,-289});
        sync();
        CHECK(menu.state.selected==-1 && menu.state.opened==Store::none && menu.state.ground);
        move({child,pocket,Store::crate},Result::unreachable);
        move({11,Store::crate,pocket},Result::unreachable);
        move({child,pocket,kit.contents(slot)},Result::unreachable);
        CHECK(kit==stored);
        step({0,-436,289});
        move({child,pocket,Store::crate});
        move({child,Store::crate,kit.contents(slot)});
        CHECK(kit.load()==stored.load()+kit.grams(child));
        move({child,kit.contents(slot),pocket});
        CHECK(kit==stored);
        move({replacement,slot,pocket},Result::incompatible);
        if(slot==Store::jacket) move({11,Store::crate,pocket},Result::full);
        if(slot==Store::carrier) {
            CHECK(kit.carried()==0 && kit.replacement()==-1);
            move({2,pocket,Store::well},Result::incompatible);
            move({2,pocket,pocket,3},Result::full);
            move({2,pocket,contentsOf(21)});
            CHECK(kit.carried()==20 && kit.ammunition==initial.ammunition);
            move({2,contentsOf(21),pocket});
        }
        move({original,Store::crate,slot});
        CHECK(kit==initial);
    }
    move({15,contentsOf(21),contentsOf(24)});
    move({15,contentsOf(24),Store::muzzle});
    for(int i=0;i<169;++i) step({});
    step({0,436,-289});
    CHECK(s.lastTransfer()==Result::unreachable && kit.where(15)==contentsOf(24));
    step({0,-436,289});
    move({15,contentsOf(24),Store::muzzle});
    for(int i=0;i<170;++i) step({});
    CHECK(kit.fittings().brake);
    step({reset});
    step({0,-436,289});
    move({22,Store::crate,Store::ruck},Result::incompatible);
    move({23,Store::crate,contentsOf(21)},Result::incompatible);
    move({23,Store::crate,Store::carrier});
    move({12,Store::crate,contentsOf(23)});
    move({20,Store::crate,Store::carrier});
    step({0,436,176});
    CHECK(!s.crateInReach());
    move({23,Store::crate,Store::carrier},Result::unreachable);
    move({20,Store::carrier,Store::ground});
    auto pos=kit.placement(20);
    CHECK(kit.carried()==0 && kit.returnSlot()==contentsOf(19));
    CHECK(kit.load()==initial.load()-2050 && s.nearby().ids==std::vector<int>{20});
    step({0,-436,-176});
    move({23,Store::crate,Store::carrier});
    CHECK(kit.used(contentsOf(23))==12);
    step({0,436,176});
    move({20,Store::ground,Store::carrier});
    CHECK(kit.placement(23)==pos && kit.where(23)==Store::ground);
    CHECK(kit.carried()==60 && kit.ammunition==initial.ammunition && kit.load()==initial.load());
    move({23,Store::ground,Store::carrier});
    CHECK(kit.used(contentsOf(23))==12 && kit.carried()==0);
    step({reset});
    step({0,0,465});
    for(auto slot:{Store::jacket,Store::carrier,Store::ruck}) {
        int id=kit.first(slot);
        move({id,slot,Store::ground});
        CHECK(kit.contents(slot)==Store::none && !kit.stowed(initial.contents(slot)));
        CHECK(kit.load()<initial.load());
        move({id,Store::ground,slot});
        CHECK(kit==initial);
    }
    for(auto slot:{Store::jacket,Store::carrier,Store::ruck})
        move({kit.first(slot),slot,Store::ground});
    CHECK(kit.carried()==0 && kit.returnSlot()==Store::none && kit.ammunition==initial.ammunition);
    CHECK(kit.placement(19)!=kit.placement(20) && kit.placement(21)!=kit.placement(19) && kit.placement(20)!=kit.placement(21));
    step({reset});
    CHECK(kit==initial && s.verify());
}

void checkGroundPockets() {
    Scene level(Scene::Layout::grid,false);
    Simulation s(level.world,level.collision,Capture::diagnostic);
    const auto& kit=s.inventory();
    const Inventory initial(true);
    auto step=[&](Input in={}) { CHECK(s.pump(10ms,in)); };
    auto move=[&](Transfer t,Result expected=Result::ok) {
        Input in;
        in.transfer=t;
        step(in);
        CHECK(s.lastTransfer()==expected);
    };
    step({0,0,465});
    for(auto slot:{Store::jacket,Store::carrier,Store::ruck}) {
        auto store=kit.contents(slot);
        int id=kit.first(slot),child=kit.first(store);
        auto other=slot==Store::ruck ? contentsOf(20) : contentsOf(21);
        move({id,slot,Store::ground});
        auto before=kit;
        int load=before.load();
        CHECK(!kit.stowed(store) && kit.accessible(store,s.nearby()));
        move({child,store,other});
        CHECK(kit.load()==load+kit.grams(child) && kit.first(slot)==-1);
        move({child,other,store});
        CHECK(kit==before && kit.load()==load);
        move({4,Store::head,store},slot==Store::ruck ? Result::ok : Result::full);
        if(slot==Store::ruck) move({4,store,Store::head});
        if(slot==Store::carrier) {
            CHECK(!kit.carried() && kit.replacement()==-1);
            move({2,store,Store::well},Result::incompatible);
            move({2,store,contentsOf(21)});
            CHECK(kit.carried()==20 && kit.replacement()==2 && kit.ammunition==initial.ammunition);
            move({2,contentsOf(21),store});
            CHECK(kit==before);
        }
        InventoryMenu menu;
        auto sync=[&] { menu.sync(kit,false,false,s.lastTransfer(),false,s.nearby()); };
        Transfer request;
        auto click=[&](int x) {
            menu.point(x,365);
            menu.down();
            menu.up(request);
        };
        sync();
        click(275);
        CHECK(menu.state.opened==store && menu.state.item(0,0)==child && !menu.waiting);
        click(80);
        CHECK(menu.state.selected==child);
        step({0,0,-465});
        sync();
        CHECK(menu.state.opened==Store::none && menu.state.selected==-1 && menu.state.total(0)==0);
        move({child,store,other},Result::unreachable);
        move({4,Store::head,store},Result::unreachable);
        CHECK(kit==before);
        step({0,0,465});
        move({id,Store::ground,slot});
        CHECK(kit==initial);
    }
    move({21,Store::ruck,Store::ground});
    auto dropped=kit;
    move({15,contentsOf(21),Store::muzzle});
    CHECK(kit.work.ticks==170);
    for(int i=0;i<169;++i) step();
    step({0,0,-465});
    CHECK(s.lastTransfer()==Result::unreachable && kit==dropped);
    step({0,0,465});
    move({9,contentsOf(21),Store::ground});
    move({9,Store::ground,contentsOf(21)});
    CHECK(kit==dropped);
    step({reset});
    CHECK(s.verify() && kit==initial);

    // A visible destination cannot authorize a source behind cover.
    Scene wall(Scene::Empty{});
    wall.box(0,0,17.5f,4,2,.05f,0,true);
    Player viewer;
    viewer.pitch=-1.17f;
    Inventory bags;
    CHECK(bags.move({20,Store::carrier,Store::ground},false,{{},Vec{0,0,17}})==Result::ok);
    CHECK(bags.move({21,Store::ruck,Store::ground},false,{{},Vec{0,0,17.65f}})==Result::ok);
    GroundItems loose{viewer,bags,{wall.world,wall.collision}};
    Transfer between{2,contentsOf(20),contentsOf(21)};
    CHECK(loose.nearby().ids==std::vector<int>{21});
    CHECK(bags.move(between,false,loose.access(between))==Result::unreachable);
    GroundItems clear{viewer,bags,{level.world,level.collision}};
    CHECK(bags.move(between,false,clear.access(between))==Result::ok);
    CHECK(bags.carried()==0 && bags.where(2)==contentsOf(21));
    viewer.feet.z+=3;
    Transfer backToVest{2,contentsOf(21),contentsOf(20)};
    CHECK(bags.move(backToVest,false,clear.access(backToVest))==Result::unreachable);
}

void checkObjects() {
    Scene scene(Scene::Layout::grid,false);
    auto& world=scene.world;
    auto& sight=scene.collision;
    RangeState state(nullptr,true);
    auto tick=[&](Input in={},int n=1) {
        while(n--) CHECK(state.tick(world,sight,in));
    };
    auto& p=state.player;
    p.feet={15.5f,0,15};
    p.pitch=-.42f;
    tick();
    CHECK(state.objects.size()==9);
    auto& door=state.objects[1];
    auto use=[&](int id,Action action,bool held=false) {
        Input in;
        in.spaceHeld=held;
        in.use={{objectBase+id},action,state.objects[id].revision};
        return in;
    };
    CHECK(state.interactionHit(world,sight).object==1);
    auto stale=use(1,Action::open);
    tick(stale);
    CHECK(!door.latched && door.driving);
    tick({},120);
    CHECK(door.yaw==door.high && !door.driving && state.interactionHit(world,sight).object<0);
    door.rotate(0);
    door.latched=true;
    tick(stale);
    CHECK(door.latched);
    tick(use(1,Action::open,true));
    Input held;
    held.spaceHeld=true;
    tick(held,20);
    held.my=-5;
    tick(held,15);
    CHECK(door.yaw>.25f && door.yaw<.5f && p.gripping());
    float angle=door.yaw;
    tick();
    CHECK(door.yaw>angle && !p.gripping());
    tick({},100);
    CHECK(door.yaw<1 && !door.latched);
    p.feet={21.25f,0,15};
    tick(use(3,Action::open));
    CHECK(state.objects[3].locked && state.objects[3].yaw==0);
    p.feet={18.4f,0,18};
    p.pitch=-1.f;
    CHECK(state.interactionHit(world,sight).object==6);
    tick(use(6,Action::carry));
    CHECK(p.gripping() && p.grasp.hands==1);
    Input rotate;
    rotate.mx=12;
    rotate.observing=rotate.fire=rotate.reload=true;
    tick(rotate,12);
    auto& item=state.objects[6];
    CHECK(item.yaw<-.2f && p.yaw==0 && !p.observing && !state.weapon.loading);
    tick(use(6,Action::toss));
    CHECK(!p.gripping() && item.velocity.z<0);
    tick({},220);
    CHECK(item.sleeping);
    CHECK(objectOptions(state.objects,state.inventory,p,7).index(Action::carry)<0);
    auto& box=state.objects[4];
    p.physical.arm[0]=0;
    CHECK(objectOptions(state.objects,state.inventory,p,8).size==0);
    p.physical.arm[0]=1;
    CHECK(objectOptions(state.objects,state.inventory,p,8).index(Action::carry)>=0);
    auto& upper=state.objects[5];
    box.center.x+=2;
    tick({},80);
    CHECK(upper.sleeping && std::abs(upper.center.y-upper.half.y)<.001f);
    CHECK(objectMass(state.objects[0],state.inventory)>state.objects[0].kg);
    tick({reset});
    CHECK(state.objects==world.initial);
    // A two-handed load follows the view. Placement ends on support.
    p.feet={15,0,18};
    p.pitch=-1.f;
    p.armed=true;
    tick(use(8,Action::carry));
    CHECK(p.gripping() && p.grasp.hands==2 && p.grasp.load==13);
    tick({0,0,-380});
    tick({},75);
    CHECK(state.objects[8].center.y>1 && state.objects[8].owner==Store::player);
    tick(use(8,Action::place));
    tick({},110);
    CHECK(!p.gripping() && state.objects[8].sleeping);
    CHECK(std::abs(state.objects[8].center.y-.22f)<.001f);
    CHECK(objectOptions(state.objects,state.inventory,p,4).index(Action::carry)<0);
    p.feet={20,0,18.3f};
    p.pitch=-.78f;
    tick(use(7,Action::drag,true));
    CHECK(p.gripping() && p.grasp.action==Action::drag);
    held={};
    held.spaceHeld=true;
    held.keys=back;
    tick(held,30);
    CHECK(state.objects[7].center.z>17.1f);
    tick();
    CHECK(!p.gripping());
    tick({reset});

    World plain{gridTerrain};
    Sight empty;
    // The same rotating panel and post as tests/hinge-probe.sh.
    plain.solids.push_back({{.93f,-.3f,-.01f},{.95f,.3f,.01f}});
    Objects shapes{{{0,.5f,0},{1,.5f,.016f}}};
    auto& panel=shapes.front();
    panel.yaw=-.08f;
    ObjectPhysics physics{shapes,plain,p,{}};
    CHECK(!physics.blocked(panel,panel));
    CHECK(!physics.sweep(panel,{},.16f) && panel.yaw<0);
    plain.solids.clear();
    panel.flags=hinged;
    panel.pivot={-1,.5f,0};
    panel.rotate(0);
    panel.driving=true;
    panel.target=1.5f;
    p.feet={.64f,0,-.51f};
    for(int i=0;i<90;++i) physics.door(panel);
    CHECK(!panel.driving && panel.yaw<.3f && !panel.touches(p.feet,1.82f));

    // The non-player guard operates the same controller through MotionOrder.
    RangeState other;
    auto guard=other.actors.view().bodies[1];
    Player proxy;
    proxy.feet=infantry::anchor(infantry::Role::guard,0);
    proxy.yaw=-.48f;
    PhysicalObject parcel{proxy.camera()+proxy.gaze()*.8f,{.12f,.12f,.12f}};
    parcel.flags=movable|portable|twoHands|droppable;
    plain.initial={parcel};
    infantry::MotionOrder order{guard.handle,{}};
    order.intent.use={{objectBase},Action::carry,0};
    CHECK(other.tick(plain,empty,{},std::span(&order,1)));
    CHECK(other.objects[0].owner==guard.host);
    auto motion=other.actors.snapshot().soldiers[1].motion;
    CHECK(motion && motion->grasp.hands==2);
    order.intent.use={{objectBase},Action::drop,1};
    CHECK(other.tick(plain,empty,{},std::span(&order,1)));
    CHECK(!other.objects[0].owner);
    // Dynamic occlusion, walking pressure, live flight, replay and reset.
    World fixture{gridTerrain};
    PhysicalObject leaf{{0,1.1f,17},{.54f,1.09f,.024f}};
    leaf.flags=hinged;
    leaf.latched=true;
    leaf.pivot={-.54f,1.1f,17};
    fixture.initial={leaf};
    Simulation session(fixture,empty,Capture::diagnostic);
    auto focus=session.interactionFocus(false);
    CHECK(focus.choices.index(Action::open)==0 && focus.anchor==leaf.handle());
    Input tap;
    tap.use={focus.choices.target,Action::open,focus.version};
    CHECK(session.pump(10ms,tap));
    for(int i=0;i<20;++i) CHECK(session.pump(50ms,tap));
    CHECK(session.objects()[0].yaw>1.5f && session.interactionFocus(false).hit.object<0);
    tap.keys=reset;
    CHECK(session.pump(10ms,tap) && session.objects()[0]==leaf && session.verify());
    RangeState shot;
    shot.objects=fixture.initial;
    shot.flight.launch({0,1,18},{0,0,-420});
    shot.fireStep(fixture,empty,{});
    CHECK(shot.contacts.entries.size()==1);
    CHECK(blockedByObject(shot.objects,{0,1,18},{0,0,-1},2));
    shot.objects[0].latched=false;
    Player a,b;
    a.feet={.3f,0,17.36f};
    b.feet={.3f,0,16.64f};
    ObjectPhysics::leanOn(shot.objects,a,{forward});
    CHECK(shot.objects[0].spin>0);
    ObjectPhysics::leanOn(shot.objects,b,{back});
    CHECK(std::abs(shot.objects[0].spin)<.001f);
    shot.objects[0].rotate(1.57f);
    CHECK(!blockedByObject(shot.objects,{0,1,18},{0,0,-1},2));
}

void checkRescue() {
    namespace rig=top::range::infantry;
    Scene scene(Scene::Layout::grid,false);
    auto& world=scene.world;
    auto& sight=scene.collision;
    auto aim=[](Player& m,Vec point) {
        Vec d=point-m.camera();
        m.yaw=std::atan2(d.x,-d.z);
        m.pitch=std::atan2(d.y,std::sqrt(length2(d.x,d.z)));
    };
    for(Action mode:{Action::dragPerson,Action::liftPerson}) {
        RangeState s(nullptr,true);
        auto& m=s.player;
        auto tick=[&](Input in={},int n=1){while(n--) CHECK(s.tick(world,sight,in));};
        int host=s.actors.get(rig::casualtyId).host;
        auto body=[&]{return s.actors.view().bodies[2];};
        m.feet={.78f,0,17.53f};
        m.armed=true;
        aim(m,body().joints.chest.point({0,.27f,0}));
        Input lift;
        lift.use={{host,Site::torso},mode,s.inventory.revision};
        auto stock=s.inventory;
        tick(lift);
        CHECK(m.rescuing && s.rescues.find(host));
        Input attempt;
        attempt.fire=attempt.reload=attempt.traverse=true;
        attempt.keys=jump|sprint;
        tick(attempt,490);
        CHECK(m.rescuing && !m.crossing.active() && !s.weapon.loading && s.inventory==stock);
        CHECK(s.rescues.find(host)->tick==s.rescues.find(host)->duration());
        CHECK((body().joints.pelvis.o.y>1)==(mode==Action::liftPerson));
        auto old=body().joints.pelvis.o;
        tick({back},35);
        CHECK(rig::length(body().joints.pelvis.o-old)>.2f);
        CHECK(s.health.vitals.exertion>0);
        Input release;
        if(mode==Action::liftPerson) release.emergency=true;
        else release.use={{host,Site::torso},Action::setDown,s.inventory.revision};
        tick(release);
        if(release.emergency) CHECK(!m.rescuing);
        tick({},190);
        CHECK(!m.rescuing && !s.rescues.find(host) && s.inventory==stock);
        CHECK(body().joints.pelvis.o.y<.4f);
    }
    // Real order, reversed roles. Require agreement from a conscious player.
    for(bool awake:{false,true}) {
        RangeState s(nullptr,true);
        s.health.add({rig::Part::thigh,1,{},{},0,.25f,.001f});
        if(!awake) {
            s.health.vitals.trauma=.46f;
            s.health.vitals.life=rig::Life::unconscious;
            s.player.eye=.42f;
            s.player.physical=s.health.vitals.capabilities();
        }
        auto h=s.actors.handle(rig::guardId);
        int host=s.actors.get(rig::guardId).host;
        auto m=s.actors.motion(host);
        m.feet={0,0,16.85f};
        auto local=s.rescues.localBody(s.player,world,s.inventory);
        aim(m,local.joints.chest.point({0,.28f,0}));
        s.actors.relocate(host,m,world);
        rig::MotionOrder order{h,{}};
        order.intent.use={{Store::player,Site::torso},Action::liftPerson,s.inventory.revision};
        auto step=[&](Input in={}) {
            CHECK(s.tick(world,sight,in,std::span(&order,1)));
            order.intent.use={};
        };
        step();
        CHECK(s.rescues.find(host));
        if(awake) {
            CHECK(!s.player.riding);
            Input consent;
            consent.use={{host,Site::torso},Action::acceptHelp,s.inventory.revision};
            step(consent);
        }
        CHECK(s.player.riding);
        for(int i=0;i<480;++i) step();
        CHECK(s.player.riding && s.health.vitals.awake() && s.health.vitals.blood<1);
        auto carried=s.rescues.localBody(s.player,world,s.inventory);
        CHECK(carried.joints.pelvis.o.y>1);
        CHECK(s.actors.motion(host).rescuing);
        Input leave;
        leave.emergency=true;
        step(leave);
        for(int i=0;i<160;++i) step();
        CHECK(!s.player.riding && !s.actors.motion(host).rescuing && s.health.wounds.size()==1);
    }
    // F5 sets up a real injured patient. Frozen scripted orders and a second
    // competing rescuer must not displace an existing reservation.
    RangeState s(nullptr,true);
    Input drill;
    drill.rescueDrill=true;
    CHECK(s.tick(world,sight,drill));
    for(int i=0;i<200;++i) CHECK(s.tick(world,sight,{}));
    auto h=s.actors.handle(rig::guardId);
    auto guard=s.actors.view().bodies[h.slot];
    CHECK(guard.subject==Subject::unconscious);
    auto m=s.actors.motion(s.actors.get(rig::patrolId).host);
    m.feet={-5.12f,0,15};
    aim(m,guard.joints.chest.point({0,.24f,0}));
    auto patrol=s.actors.handle(rig::patrolId);
    int helper=s.actors.get(rig::patrolId).host;
    s.actors.relocate(helper,m,world);
    rig::MotionOrder order{patrol,{}};
    order.intent.use={{guard.host,Site::torso},Action::dragPerson,s.inventory.revision};
    CHECK(s.tick(world,sight,{},std::span(&order,1)));
    CHECK(s.rescues.find(helper));
    order.intent={};
    for(int i=0;i<180;++i) CHECK(s.tick(world,sight,{},std::span(&order,1)));
    CHECK(s.rescues.find(helper) && s.actors.motion(helper).rescuing);
    CHECK(s.actors.patient(guard.host)->vitals.blood<1);
    // Another character can dress an accessible limb during a stationary
    // drag. Moving out of reach cancels the procedure without using stock.
    auto& transported=s.rescues.find(helper)->pose;
    auto leg=transported.thigh[1].point({0,-.2f,0});
    s.player.feet=leg+Vec{0,0,1.f};
    s.player.feet.y=0;
    s.player.eye=1.05f;
    aim(s.player,leg);
    auto seen=s.interactionHit(world,sight);
    CHECK(seen.body && seen.body.target==h && rig::siteOf(seen.body.region,seen.body.side)==Site::leftLeg);
    Input dress;
    dress.keys=crouch;
    dress.use={{guard.host,Site::leftLeg},Action::dress,s.inventory.revision};
    CHECK(s.tick(world,sight,dress,std::span(&order,1)) && s.care.active());
    int stock=s.care.supply;
    auto pocket=s.inventory.where(stock);
    s.player.feet.z+=3;
    CHECK(s.tick(world,sight,{},std::span(&order,1)) && !s.care.active() && s.inventory.where(stock)==pocket);
    s.player.feet.z-=3;
    s.player.eye=1.05f;
    CHECK(s.tick(world,sight,dress,std::span(&order,1)) && s.care.active());
    for(int i=0;i<350;++i) CHECK(s.tick(world,sight,{crouch},std::span(&order,1)));
    CHECK(s.actors.patient(guard.host)->wounds.front().dressed);
    order.intent.emergency=true;
    CHECK(s.tick(world,sight,{},std::span(&order,1)));
    CHECK(!s.rescues.find(helper));
    // Selector and command replay use live targets. A stale selector cannot
    // start transport after equipment has changed.
    Simulation session(world,sight,Capture::diagnostic);
    Input walk{right};
    for(int i=0;i<28;++i) CHECK(session.pump(10ms,walk));
    walk={};
    for(int i=0;i<20;++i) CHECK(session.pump(10ms,walk));
    Player face=session.player();
    aim(face,session.actors().view().bodies[2].joints.chest.point({0,.24f,0}));
    walk.mx=int(std::round((face.yaw-session.player().yaw)/.0022f));
    walk.my=int(std::round((session.player().pitch-face.pitch)/.0022f));
    CHECK(session.pump(10ms,walk));
    auto focus=session.interactionFocus(false);
    CHECK(focus.choices.index(Action::liftPerson)>=0);
    walk.use={focus.choices.target,Action::liftPerson,focus.version+1};
    CHECK(session.pump(10ms,walk) && !session.player().rescuing);
    walk.use={focus.choices.target,Action::liftPerson,focus.version};
    CHECK(session.pump(10ms,walk) && session.player().rescuing);
    for(int i=0;i<64;++i) CHECK(session.pump(80ms,walk));
    CHECK(session.player().rescuing && session.interactionFocus(false).choices.index(Action::setDown)>=0);
    walk.emergency=true;
    CHECK(session.pump(10ms,walk) && !session.player().rescuing && !walk.emergency);
    walk.keys=reset;
    CHECK(session.pump(10ms,walk) && session.verify());

    // Both grips required. Interrupt on injury even halfway through a lift.
    RangeState wounded(nullptr,true);
    auto& a=wounded.player;
    a.feet={.78f,0,17.53f};
    auto target=wounded.actors.view().bodies[2];
    aim(a,target.joints.chest.point({0,.27f,0}));
    Input start;
    start.use={{target.host,Site::torso},Action::liftPerson,wounded.inventory.revision};
    CHECK(wounded.tick(world,sight,start) && a.rescuing);
    for(int i=0;i<100;++i) CHECK(wounded.tick(world,sight,{}));
    wounded.health.vitals.arm[0]=0;
    CHECK(wounded.tick(world,sight,{}) && !a.rescuing && wounded.rescues.pairs.empty());

    // A moving load hits a barrier before the helper's own hull does.
    RangeState narrow(nullptr,true);
    narrow.player.feet={.78f,0,17.53f};
    aim(narrow.player,target.joints.chest.point({0,.27f,0}));
    start.use.action=Action::dragPerson;
    CHECK(narrow.tick(world,sight,start));
    for(int i=0;i<155;++i) CHECK(narrow.tick(world,sight,{}));
    World lane=world;
    auto boot=narrow.rescues.pairs.at(0).pose.boot[0].o;
    lane.solids.push_back({{boot.x+.18f,0,boot.z-1},{boot.x+.26f,2,boot.z+1}});
    for(int i=0;i<75;++i) CHECK(narrow.tick(lane,sight,{forward}));
    CHECK(narrow.player.rescuing && narrow.rescues.pairs[0].pose.boot[0].o.x<boot.x+.18f);
}

int main() try {
    const top::range::DayCycle noon{},dusk{17.f,1.f/90};
    CHECK(noon.sample(9000)==12 && dusk.sample(0)==17 && dusk.sample(9000)==18);
    CHECK(std::abs(dusk.sample(72000)-1)<.0001f);
    checkRescue();
    std::cout<<"PASS casualty transport, consent, medical continuity, role reversal and replay\n";
    checkObjects();
    std::cout<<"PASS hinged doors, physical handling, shared controls and object replay\n";
    checkGroundPockets();
    checkWearables();
    checkGroundAndLoads();
    checkEquipmentWork();
    checkAmmoBoxes();
    checkInventory();
    checkComponents();
    checkSoldierAccess();
    checkConsumers();
    checkBlasts();
    checkReplayReset();
    checkHeadless();
    checkMedical();
    checkInteractionAnchor();
    checkCare();
    checkPhysicalConsequences();
    checkSelfCare();
    checkResponses();
    checkFirstPerson();
    checkVehicles();
    checkIsland();
    checkFinland();
    checkSoil();
    checkLocomotion();
    checkAnimation();
    std::vector<Clip> bank;
    for(int i=0;i<int(Cue::count);++i) {
        Clip sample=synthesize(static_cast<Cue>(i));
        CHECK(!sample.empty() && sample==synthesize(static_cast<Cue>(i)));
        CHECK(std::find(bank.begin(),bank.end(),sample)==bank.end());
        int peak=0;
        for(auto value:sample) peak=std::max(peak,std::abs(int(value)));
        CHECK(peak>2000 && peak<=16384 && std::abs(sample.back())<40);
        bank.push_back(std::move(sample));
    }
    auto cues=[](const Rifle& before,const Rifle& after,const Contacts* strikes=nullptr) {
        std::vector<Cue> events;
        soundEvents(weaponSounds(before),weaponSounds(after),{},[&](Cue cue,float gain,Vec) {
            CHECK(gain>0 && gain<=1);
            events.push_back(cue);
        });
        if(strikes) impactSounds(strikes->entries,[&](Cue c,float,Vec){events.push_back(c);});
        return events;
    };
    // Check rendered PCM, including the travel delay and movement of a
    // stationary sound between ears as the player turns mid-clip.
    Player ears;
    ears.pitch=0;
    Vec source=ears.camera()+Vec{8,0,0};
    Mixer mix;
    Mixer::Block pcm{};
    auto energy=[&](int ch) {
        double e=0;
        for(int i=ch;i<int(pcm.size());i+=2) e+=double(pcm[i])*pcm[i];
        return e;
    };
    mix.start(Cue::ring,.6f,source,ears);
    mix.mix(ears,pcm);
    mix.mix(ears,pcm);
    CHECK(energy(0)==0 && energy(1)==0);
    mix.mix(ears,pcm);
    CHECK(energy(1)>energy(0)*4 && energy(0)>0);
    auto onset=[&](int ch) {
        int i=0;
        while(i<Mixer::frames && !pcm[2*i+ch]) ++i;
        return i;
    };
    CHECK(onset(0)>onset(1)+25);
    ears.yaw=3.14159265f;
    mix.mix(ears,pcm);
    mix.mix(ears,pcm);
    CHECK(energy(0)>energy(1)*4 && energy(1)>0);
    mix.clear();
    mix.mix(ears,pcm);
    CHECK(energy(0)==0 && energy(1)==0);
    ears.yaw=0;
    auto front=spatialise(ears,ears.camera()+Vec{0,0,-8},1);
    auto rear=spatialise(ears,ears.camera()+Vec{0,0,8},1);
    auto farAway=spatialise(ears,ears.camera()+Vec{0,0,-50},1);
    CHECK(front.gain[0]==front.gain[1] && front.gain[0]>farAway.gain[0]);
    CHECK(front.filter[0]>rear.filter[0] && front.gain[1]>rear.gain[1]);
    CHECK(spatialise(ears,ears.camera()+Vec{0,-8,0},1).filter[0]<front.filter[0]);
    Scene scene;
    auto& world=scene.world;
    for (int side:{-1,1}) {
        Player tilted;
        tilted.pitch=.4f;
        tilted.yaw=.7f;
        auto direction=tilted.look();
        auto foot=tilted.feet;
        for(int i=0;i<20;++i) CHECK(world.tick(tilted,{side<0 ? leanLeft : leanRight}));
        CHECK(tilted.feet==foot && tilted.look()==direction);
        CHECK(tilted.camera().y<1.60f && tilted.camera().y>1.57f);
        CHECK(tilted.viewRight().y*side<-.22f);
        CHECK(std::abs(dotAudio(tilted.viewRight(),direction))<.0001f);
        CHECK(std::abs(dotAudio(tilted.viewRight(),tilted.viewUp()))<.0001f);
        CHECK(std::abs(distanceTo(tilted.viewUp())-1)<.0001f);
        for(int i=0;i<20;++i) CHECK(world.tick(tilted,{}));
        CHECK(tilted.viewRight()==tilted.lateral() && tilted.camera()==tilted.uprightView());
    }
    World sill{ridgeTerrain};
    sill.solids.push_back({{.36f,0,17},{.55f,1.5f,19}});
    Player atSill;
    for(int i=0;i<30;++i) CHECK(sill.tick(atSill,{leanRight}));
    CHECK(atSill.lean>.31f && atSill.lean<.33f);
    CHECK(std::abs(atSill.camera().y-1.63f)<.0001f);
    const auto steady=atSill.camera();
    for(int i=0;i<100;++i) {
        CHECK(sill.tick(atSill,{leanRight}));
        CHECK(atSill.camera()==steady);
    }
    CHECK(scene.mesh.size()%3==0 && !scene.mesh.empty());
    CHECK(world.clear(Player{}.feet,1.82f));
    // Test each terrain triangle's centroid against the collision surface.
    for (std::size_t i=0;i<scene.mesh.size();i+=3) {
        if (scene.mesh[i].material!=1) continue;
        auto p=(scene.mesh[i].pos+scene.mesh[i+1].pos+scene.mesh[i+2].pos)*(1.f/3);
        CHECK(std::abs(p.y-world.terrain.ground(p.x,p.z))<.0001f);
    }
    CHECK(bearing(0)==0 && bearing(-.001f)==0 && bearing(-1.5707963f)==270);
    CHECK(bearing(1.5707963f)==90 && bearing(-3.1415926f)==180);
    Player observer;
    const auto& ridge=scene.collision;
    checkDepot(world,ridge);
    checkPublication(world,ridge);
    World plateau(Terrain{levelSurface,3.f});
    CHECK(plateau.support({1,2,-1},3)==2 && !plateau.clear({4,2,0},1));
    {
        RangeState pair;
        auto& simultaneous=pair.contacts;
        pair.flight.rounds[0]={{0,1,17},{0,-200,0},3};
        pair.flight.rounds[1]={{1,1,17},{0,-200,0},3};
        pair.fireStep(world,ridge,{});
        CHECK(simultaneous.entries.size()==2);
        int heard=0;
        auto hear=[&](Cue cue,float,Vec source) {
            CHECK(cue==Cue::thud && source.x==float(heard));
            ++heard;
        };
        ContactReader cursor;
        impactSounds(cursor.read(simultaneous.view()),hear);
        impactSounds(cursor.read(simultaneous.view()),hear);
        CHECK(heard==2);
    }
    // Between the container stacks the shot should produce early reflections.
    ears.feet.z=9;
    fireReflections(mix,ears,ridge);
    double reflected=0;
    for (int i=0;i<25;++i) {
        mix.mix(ears,pcm);
        reflected+=energy(0)+energy(1);
    }
    CHECK(reflected>0);
    CHECK(std::abs(ridge.measure(observer)-observer.eye/std::sin(-observer.pitch))<.001f);
    observer.pitch=1.4f;
    CHECK(ridge.measure(observer)<0);
    // A thin, non-colliding surface covers the more distant surface.
    Sight fixture;
    auto surface=[&](float z) {
        fixture.triangle({-2,0,z},{2,0,z},{0,3,z});
    };
    surface(-20);
    for (int i=0;i<32;++i) surface(-40);
    surface(8);
    Sight distant=fixture;
    surface(17.99f); // clipped by the camera
    observer.pitch=0;
    CHECK(fixture.measure(observer)==10);
    observer.feet.x=3;
    CHECK(fixture.measure(observer)<0);
    // A face between the eye and muzzle must prevent firing entirely.
    // The more distant face still stops a moving round on tick three.
    Sight panel(fixture);
    RangeState range;
    range.actors.active=false;
    auto& shooter=range.player;
    auto& kit=range.inventory;
    auto& gun=range.weapon;
    auto& impacts=range.contacts;
    shooter.pitch=0;
    shooter.armed=true;
    shooter.aim=1;
    Input trigger;
    trigger.observing=true;
    trigger.fire=true;
    range.fireStep(world,panel,trigger);
    CHECK(gun.blocked && !gun.shots && impacts.entries.empty() && gun.ammo(kit)==20);
    CHECK(cues({},gun).empty() && weaponView(gun,kit).flash==0);
    CHECK(shooter.kick==0 && shooter.lowered>0);
    shooter.lowered=0;
    gun=Rifle{};
    shooter.kick=0;
    range.fireStep(world,distant,trigger);
    CHECK(gun.shots==1 && impacts.entries.empty() && range.flight.rounds[0].ticks && shooter.kick>0);
    CHECK(cues({},gun)==std::vector{Cue::shot} && weaponView(gun,kit).flash==1);
    CHECK(cues(gun,gun).empty());
    Rifle inFlight=gun;
    float height=range.flight.rounds[0].position.y;
    range.fireStep(world,distant,trigger);
    CHECK(gun.shots==1 && impacts.entries.empty() && range.flight.rounds[0].position.y<height);
    range.fireStep(world,distant,trigger);
    CHECK(impacts.entries.size()==1 && std::abs(impacts.entries[0].point.z-8)<.0001f && !range.flight.rounds[0].ticks);
    CHECK(cues(inFlight,gun,&impacts)==std::vector{Cue::thud});
    Rifle beforeReload=gun;
    Input reload;
    reload.reload=true;
    range.fireStep(world,distant,reload);
    CHECK(cues(beforeReload,gun).empty());
    for(int i=1;i<Rifle{}.reloadTime;++i) {
        Rifle previous=gun;
        range.fireStep(world,distant,trigger);
        CHECK(gun.shots==1 && gun.ammo(kit)+kit.carried()==79);
        if(gun.loading==Rifle{}.removeAt) {
            CHECK(cues(previous,gun)==std::vector{Cue::release});
            CHECK(gun.ammo(kit)==1 && kit.carried()==78);
        } else if(gun.loading==Rifle{}.insertAt) {
            CHECK(cues(previous,gun)==std::vector{Cue::insert});
            CHECK(kit.seated()==1 && kit.ammoStore(0).count==18);
        } else CHECK(cues(previous,gun).empty());
    }
    CHECK(gun.ammo(kit)==21 && kit.carried()==58 && gun.loading==1);
    Rifle finishing=gun;
    auto retained=kit;
    range.fireStep(world,distant,{});
    CHECK(cues(finishing,gun).empty() && cues(finishing,{}).empty());
    CHECK(gun.ammo(kit)==21 && kit.carried()==58 && !gun.loading);
    range.fireStep(world,distant,reload);
    CHECK(!gun.loading && kit==retained);
    kit.weapons.front().chamber=0;
    for(auto& m:kit.ammunition) m.count=m.id==2 ? 3 : 0;
    Rifle emptyMag=gun;
    range.fireStep(world,distant,trigger);
    CHECK(gun.shots==1 && cues(emptyMag,gun)==std::vector{Cue::click});
    range.fireStep(world,distant,reload);
    for(int i=0;i<Rifle{}.reloadTime;++i) range.fireStep(world,distant,{});
    CHECK(gun.ammo(kit)==3 && kit.carried()==0);
    // Retain a partial mag, exhaust the three others and recover it.
    {
        RangeState drill;
        drill.actors.active=false;
        drill.player.armed=true;
        const auto& rifle=drill.weapon;
        const auto& stock=drill.inventory;
        auto step=[&](Input in) {
            drill.fireStep(world,distant,in);
            CHECK(rifle.shots+rifle.ammo(stock)+stock.carried()==80);
        };
        for(int count:{5,21,20,20,14}) {
            CHECK(rifle.ammo(stock)==(count==5 ? 20 : count));
            for(int i=0;i<count;++i) {
                int shots=rifle.shots;
                step(trigger);
                CHECK(rifle.shots==shots+1);
                for(int j=1;j<Rifle{}.interval;++j) step({});
            }
            step(reload);
            if(count==14) CHECK(!rifle.loading);
            for(int i=0;i<Rifle{}.reloadTime;++i) step({});
        }
        step(trigger);
        CHECK(rifle.shots==80 && rifle.emptyClicks==1 && stock.seated()==0);
        CHECK(rifle.removals==4 && rifle.insertions==4);
    }
    // The nearest right-hand panel should stop an aimed shot.
    RangeState panels;
    panels.actors.active=false;
    auto& target=panels.player;
    target.armed=true;
    target.aim=1;
    target.yaw=std::atan2(3.1f,28.5f);
    target.pitch=-.0042f;
    auto& practice=panels.weapon;
    auto& group=panels.contacts;
    panels.fireStep(world,ridge,trigger);
    for(int i=0;i<8;++i) panels.fireStep(world,ridge,{});
    CHECK(responseFor(group.entries[0])==Response::metal && cues({},practice,&group)==(std::vector{Cue::shot,Cue::ring}));
    CHECK(group.entries.size()==1 && std::abs(group.entries[0].point.z+10.4675f)<.002f);
    CHECK(std::abs(group.entries[0].point.x-3.1f)<.02f);
    Score card;
    for(int id=0;id<4;++id) {
        Vec face=Score::centre(id)+Vec{0,0,.0325f};
        // A support post used to protrude through the lower painted face.
        Surface material{};
        float t=ridge.trace(face+Vec{0,-.25f,1},{0,0,-1},2,0,&material);
        CHECK(material==Surface::panel && std::abs(t-1)<.0001f);
        card.record(face);
        card.record(face+Vec{.12f,0,0});
        card.record(face+Vec{0,-.25f,0});
        card.record(face+Vec{.4f,.3f,0});
        CHECK(card.counts[id]==4 && card.scores[id]==22);
    }
    CHECK(card.total==88 && card.count==16);
    card.record(Score::centre(0)); // Side or interior contact is not a face hit.
    card.record({0,1,0});
    CHECK(card.total==88 && card.count==16);
    for(int i=0;i<90;++i) card.record(Score::centre(2)-Vec{0,0,.0325f});
    CHECK(card.count==80 && card.total==728);
    Simulation scored(world,ridge,Capture::diagnostic);
    Input turn{0,49,-15};
    turn.selectRifle=true;
    CHECK(scored.pump(10ms,turn));
    Input raised;
    raised.observing=true;
    for(int i=0;i<4;++i) CHECK(scored.pump(50ms,raised));
    raised.fire=true;
    CHECK(scored.pump(10ms,raised) && scored.score().count==0);
    CHECK(scored.pump(80ms,raised) && scored.score().count==1);
    CHECK(scored.score().total==10 && scored.score().counts[1]==1);
    raised.selectOptics=true;
    CHECK(scored.pump(10ms,raised) && scored.score().total==10);
    raised.keys=reset;
    CHECK(scored.pump(10ms,raised) && scored.score()==Score{} && scored.verify());
    // Switch equipment on either side of each hand-off, then replay
    // through reset. Tick zero starts the reload with one chambered.
    for(int elapsed:{38,39,110,111}) {
        Simulation swap(world,ridge,Capture::diagnostic);
        Input action;
        action.selectRifle=action.reload=true;
        CHECK(swap.pump(10ms,action));
        for(int i=0;i<elapsed;++i) CHECK(swap.pump(10ms,action));
        action.selectOptics=true;
        CHECK(swap.pump(10ms,action));
        const auto& rifle=swap.weapon();
        const auto& stock=swap.inventory();
        CHECK(rifle.loading==0 && rifle.ammo(stock)+stock.carried()==80);
        CHECK(stock.seated()==(elapsed<39 ? 0 : elapsed<111 ? -1 : 1));
        if(elapsed>=39 && elapsed<111) {
            CHECK(!weaponView(rifle,stock).showMagazine && rifle.ammo(stock)==1);
            action.selectRifle=action.fire=true;
            CHECK(swap.pump(10ms,action) && rifle.shots==1 && !stock.chamber());
            for(int i=0;i<Rifle{}.interval;++i) CHECK(swap.pump(10ms,action));
            action.fire=true;
            CHECK(swap.pump(10ms,action) && rifle.emptyClicks==1);
            action.reload=true;
            CHECK(swap.pump(10ms,action) && rifle.loading==Rifle{}.resumeAt);
            for(int i=0;i<Rifle{}.resumeAt;++i) CHECK(swap.pump(10ms,action));
            CHECK(rifle.ammo(stock)==20 && stock.carried()==59 && stock.seated()==1);
            CHECK(rifle.removals==1 && rifle.insertions==1 && weaponView(rifle,stock).showMagazine);
        }
        action.keys=reset;
        CHECK(swap.pump(10ms,action) && rifle==Rifle{} && swap.verify());
    }
    Simulation firing(world,ridge,Capture::diagnostic);
    // Holding aim against a real container must stay stable. Leaning
    // around its corner restores the sight without replaying a blocked click.
    RangeState corner;
    corner.actors.active=false;
    auto& cover=corner.player;
    cover.feet={-4.65f,0,10.65f};
    cover.pitch=0;
    Input aim;
    aim.observing=true;
    aim.selectRifle=true;
    auto& carried=corner.weapon;
    auto advance=[&](int count) {
        for(int i=0;i<count;++i) {
            CHECK(world.tick(cover,aim));
            corner.fireStep(world,ridge,aim);
            aim.selectRifle=aim.fire=false;
        }
    };
    advance(40);
    CHECK(cover.lowered==1 && carried.blocked && cover.sightAlignment()==0);
    aim.fire=true;
    advance(1);
    CHECK(carried.ammo(corner.inventory)==20 && !carried.shots && corner.contacts.entries.empty());
    aim.keys=leanRight;
    advance(40);
    CHECK(!carried.blocked && cover.sightAlignment()==1 && !carried.shots);
    CHECK(cover.yaw==0 && cover.pitch==0 && cover.feet.x==-4.65f);
    aim.keys=0;
    advance(40);
    CHECK(carried.blocked && cover.lowered==1);
    aim.keys=back;
    advance(32);
    CHECK(!carried.blocked && cover.lowered==0 && cover.sightAlignment()==1);
    aim.fire=true;
    advance(1);
    CHECK(carried.ammo(corner.inventory)==19 && corner.contacts.entries.size()==1);
    // A side edge can touch the gun even when the centre ray misses.
    Sight empty;
    World edge{ridgeTerrain};
    edge.solids.push_back({{.03f,1.5f,17.4f},{.3f,2,17.6f}});
    Player side;
    side.armed=true;
    side.aim=1;
    Rifle atEdge;
    atEdge.tick(side,trigger,corner.inventory,Queries{edge,empty});
    CHECK(atEdge.blocked && !atEdge.shots);
    // Sprint lowers the model. Switching equipment clears the pose.
    Simulation fast(world,ridge,Capture::diagnostic);
    Input run{forward|sprint};
    run.selectRifle=true;
    for(int i=0;i<7;++i) CHECK(fast.pump(50ms,run));
    CHECK(fast.player().lowered==1 && !fast.weapon().blocked);
    run.fire=true;
    CHECK(fast.pump(10ms,run) && !fast.weapon().shots);
    run.selectOptics=true;
    CHECK(fast.pump(10ms,run) && fast.player().lowered==0 && fast.verify());
    trigger.selectRifle=true;
    CHECK(firing.pump(5ms,trigger) && trigger.fire);
    CHECK(firing.pump(75ms,trigger) && !trigger.fire && !trigger.selectRifle);
    CHECK(firing.pump(80ms,trigger) && firing.weapon().shots==1);
    trigger.selectOptics=true;
    trigger.fire=true;
    CHECK(firing.pump(10ms,trigger) && firing.player().observing && firing.weapon().shots==1);
    trigger.keys=reset;
    CHECK(firing.pump(10ms,trigger) && firing.weapon()==Rifle{} && firing.verify());
    Simulation optics(world,ridge,Capture::diagnostic);
    Input held{0,100,-100,true};
    CHECK(optics.pump(30ms,held) && optics.player().observing);
    CHECK(std::abs(optics.player().yaw-.055f)<.00001f);
    CHECK(std::abs(optics.player().pitch-.020f)<.00001f);
    held.observing=false;
    CHECK(optics.pump(10ms,held) && !optics.player().observing && optics.verify());
    Player p;
    CHECK(!world.tick(p,{2048}) && p==Player{});
    CHECK(!world.tick(p,{~0u}) && p==Player{});
    // Look around a real container. Both the optics and camera must clear
    // the same edge and return to the same line of sight.
    Player peek;
    peek.feet={-4.65f,0,11};
    peek.pitch=0;
    const float blocked=ridge.measure(peek);
    CHECK(blocked>0 && blocked<1);
    for(int i=0;i<20;++i) CHECK(world.tick(peek,{leanRight,0,0,true}));
    CHECK(peek.feet.x==-4.65f && peek.lean==.43f && ridge.measure(peek)>1);
    for(int i=0;i<20;++i) CHECK(world.tick(peek,{leanLeft|leanRight}));
    CHECK(peek.lean==0 && ridge.measure(peek)==blocked);
    World thin{ridgeTerrain};
    thin.solids.push_back({{.34f,0,17},{.35f,3,19}});
    for(int i=0;i<20;++i) CHECK(thin.tick(p,{leanLeft}));
    CHECK(p.camera().x==-.43f);
    CHECK(thin.tick(p,{leanLeft,1428,0}));
    CHECK(p.camera().x>.15f && p.camera().x<=.161f);
    for(int i=0;i<25;++i) CHECK(thin.tick(p,{leanLeft|sprint|forward}));
    CHECK(p.lean==0);
    CHECK(thin.tick(p,{reset}) && p==Player{});
    // The loading bench blocks crouching. Release prone inside, attempt
    // to jump and sprint, then stand automatically after exiting.
    Player crawl;
    crawl.feet={-12,0,10};
    for(int i=0;i<100;++i) CHECK(world.tick(crawl,{forward|crouch}));
    CHECK(crawl.feet.z>=9.12f && crawl.feet.z<9.15f);
    for(int i=0;i<220;++i) CHECK(world.tick(crawl,{forward|prone|leanLeft}));
    CHECK(crawl.feet.z<8 && crawl.eye==.42f && crawl.lean==-.16f);
    for(int i=0;i<150;++i) {
        CHECK(world.tick(crawl,{forward|sprint|jump}));
        CHECK(crawl.eye==.42f && crawl.grounded && crawl.velocity.z==-.85f);
    }
    for(int i=0;i<240;++i) CHECK(world.tick(crawl,{forward}));
    CHECK(crawl.feet.z<4.8f && crawl.eye==1.68f);
    Simulation posture(world,ridge,Capture::diagnostic);
    for(unsigned keys:{unsigned(leanRight),prone|leanLeft,unsigned(crouch),0u}) {
        Input control{keys,4,0,true};
        for(int i=0;i<10;++i) CHECK(posture.pump(50ms,control));
    }
    CHECK(posture.verify());
    CHECK(world.tick(p,{0,714,-1500}) && p.pitch>1.48f);
    for(int i=0;i<100;++i) CHECK(world.tick(p,{forward}));
    CHECK(p.feet.x>3 && std::abs(p.feet.z-18)<.1f);
    CHECK(world.tick(p,{reset}) && p==Player{});
    for(int i=0;i<25;++i) CHECK(world.tick(p,{crouch}));
    CHECK(p.eye<1.1f);
    CHECK(world.tick(p,{jump}));
    CHECK(!p.grounded && p.feet.y>0);
    for(int i=0;i<100;++i) CHECK(world.tick(p,{}));
    CHECK(p.grounded && p.feet.y==0);
    World wall{ridgeTerrain};
    // Straight input must stay on the heading through starts, speed changes
    // and braking. Checking only the final position misses cancelling errors.
    for (int angle=-18; angle<=18; ++angle) {
        Player walker;
        walker.feet={};
        walker.yaw=angle*.17f;
        const float c=std::cos(walker.yaw), t=std::sin(walker.yaw);
        for (unsigned keys : {unsigned(forward),forward|sprint,forward|crouch,
                              unsigned(forward),0u}) {
            for (int tick=0;tick<35;++tick) {
                CHECK(wall.tick(walker,{keys}));
                CHECK(std::abs(c*walker.feet.x+t*walker.feet.z)<.0001f);
                CHECK(std::abs(c*walker.velocity.x+t*walker.velocity.z)<.0001f);
            }
        }
        CHECK(walker.velocity==Vec{});
    }
    // A diagonal approach must slide on the face rather than tunnel.
    Player diagonal;
    for (int i=0;i<50;++i) CHECK(wall.tick(diagonal,{forward|right}));
    CHECK(std::abs(length2(diagonal.velocity.x,diagonal.velocity.z)-3.6f*3.6f)<.001f);
    Player hillside;
    hillside.feet={62,wall.terrain.ground(62,61),61};
    for(int i=0;i<180;++i) {
        CHECK(wall.tick(hillside,{left|sprint}));
        CHECK(hillside.grounded && hillside.feet.y==wall.terrain.ground(hillside.feet.x,hillside.feet.z));
    }
    wall.solids.push_back({{-15,0,10},{15,4,11}});
    p=Player{};
    for(int i=0;i<240;++i) {
        CHECK(wall.tick(p,{forward|right|sprint}));
        CHECK(wall.clear(p.feet,p.eye+.14f));
    }
    CHECK(p.feet.z>=11.32f && p.feet.z<11.38f && p.feet.x>9);
    p=Player{};
    for(int i=0;i<3000;++i) CHECK(world.tick(p,{forward|sprint}));
    CHECK(p.feet.z>=-114 && p.feet.z< -113.8f);
    p=Player{};
    p.feet.x=6.7f;
    for(int i=0;i<300;++i) CHECK(world.tick(p,{forward|sprint}));
    CHECK(p.feet.z>=14.37f && p.feet.z<14.44f);
    // Cross each doorway, climb onto the landing, then back down.
    for (Vec depot : {Vec{-14,0,-12},Vec{19,0,-9}}) {
        Player walker;
        walker.feet=depot+Vec{2.5f,0,7};
        for (unsigned keys : {unsigned(forward),unsigned(back)}) {
            for(int i=0;i<320;++i) {
                float y=walker.camera().y;
                CHECK(world.tick(walker,{keys}));
                CHECK(walker.grounded && world.clear(walker.feet,1.82f));
                CHECK(std::abs(walker.camera().y-y)<.075f);
            }
            CHECK(std::abs(walker.feet.y-(keys==forward ? 2.7f : 0.f))<.001f);
        }
        CHECK(walker.feet.z>depot.z+6);
        walker.feet=depot+Vec{-2,2.7f,-4};
        walker.velocity={};
        for(int i=0;i<100;++i) CHECK(world.tick(walker,{back|sprint}));
        CHECK(walker.feet.y==2.7f && walker.feet.z<depot.z-2.6f);
        walker.feet=depot+Vec{-2,0,7};
        for(int i=0;i<340;++i) CHECK(world.tick(walker,{forward}));
        CHECK(walker.feet.y==0 && walker.feet.z<depot.z-4);
    }
    World steps{ridgeTerrain};
    steps.solids.push_back({{-2,0,14},{2,.2f,17}});
    steps.solids.push_back({{-2,1.9f,14},{2,2.1f,17}});
    Player low;
    for(int i=0;i<50;++i) CHECK(steps.tick(low,{forward}));
    CHECK(low.feet.y==0 && low.feet.z>=17.32f);
    for(int i=0;i<100;++i) CHECK(steps.tick(low,{forward|crouch}));
    CHECK(low.feet.y==.2f && low.feet.z<16);
    for(int i=0;i<60;++i) CHECK(steps.tick(low,{}));
    CHECK(low.eye<1.6f && steps.clear(low.feet,low.eye+.14f));
    World ledge{ridgeTerrain};
    ledge.solids.push_back({{-1,0,17},{1,1,19}});
    Player drop;
    drop.feet.y=1;
    CHECK(ledge.tick(drop,{jump}) && !drop.grounded);
    for(int i=0;i<80;++i) CHECK(ledge.tick(drop,{}));
    CHECK(drop.feet.y==1 && drop.grounded);
    for(int i=0;i<50;++i) CHECK(ledge.tick(drop,{forward}));
    CHECK(!drop.grounded && drop.feet.y>0);
    for(int i=0;i<60;++i) CHECK(ledge.tick(drop,{}));
    CHECK(drop.grounded && drop.feet.y==0);
    Simulation session(world,ridge,Capture::diagnostic);
    Input input{forward|sprint,24,-8};
    CHECK(session.pump(5ms,input) && input.mx==24);
    CHECK(session.pump(95ms,input) && input.mx==0 && session.ticks()==8);
    CHECK(session.pump(0ms,input) && session.ticks()==10);
    CHECK(std::abs(session.player().yaw-.0528f)<.0001f);
    for (int i=0;i<800;++i) {
        input={i==430 ? reset : forward, i%9-4, i%7-3};
        CHECK(session.pump(10ms,input));
    }
    CHECK(session.verify());
    std::cout<<"PASS infantry collision, pose hits, replay, 3D scoring, sound cues, rifle, lean, prone, stairs, clearance, ledges, rangefinder, terrain, camera, wall slide, sprint, jump, crouch and replay\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<"FAIL range test: "<<error.what()<<std::endl;
    return 1;
}
