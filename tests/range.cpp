#include "../src/range/first_person.hpp"
#include "../src/range/sound.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>

using namespace top::range;
using namespace std::chrono_literals;
#define CHECK(e) do { if (!(e)) throw std::runtime_error(#e); } while (false)

void checkAnimation() {
    namespace rig=top::range::infantry;
    for(int actor:{0,1}) {
        auto last=rig::animate(actor,1599);
        for(int tick=0;tick<1600;++tick) {
            auto p=rig::animate(actor,tick);
            CHECK(rig::length(p.pelvis.o-last.pelvis.o)<.04f);
            CHECK(rig::length(p.head.z-last.head.z)<.07f);
            if(actor==0) CHECK(rig::length(p.boot[tick/50%2].o-rig::footprint(tick/50).o)<.00001f);
            for(int i:{0,1}) {
                CHECK(rig::length(p.boot[i].o-last.boot[i].o)<(actor==0 ? .055f : .00001f));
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
    CHECK(rig::animate(1,0).head.o.y-rig::animate(1,400).head.o.y>.3f);
    CHECK(rig::animate(1,230).weapon.o.y-rig::animate(1,0).weapon.o.y>.14f);
}

void checkFirstPerson() {
    namespace rig=top::range::infantry;
    World flat;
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
    Rifle gun;
    Player stationary;
    stationary.armed=true;
    auto start=rig::handling(p,gun);
    auto previous=start;
    for(int i=0;i<=Rifle::reloadTime;++i) {
        gun.loading=Rifle::reloadTime-i;
        auto h=rig::handling(p,gun);
        for(float low:{0.f,1.f}) {
            stationary.lowered=low;
            auto rest=rig::handling(stationary,{}).rifle;
            auto loading=rig::handling(stationary,gun).rifle;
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
    World ledge;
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
    Player p;
    rig::Depot d;
    int steps=0;
    for(int i=0;i<1600;++i) {
        auto previous=d;
        CHECK(d.tick(world,p,{}));
        CHECK(!d.units[0].waiting);
        footfalls(previous,d,[&](Cue cue,float gain,Vec source) {
            CHECK(cue==Cue::step && gain>0 && source==rig::footprint(d.units[0].phase/50).o);
            ++steps;
        });
    }
    CHECK(steps==32 && d==rig::Depot{});
    p.feet={-2.35f,0,10};
    for(int i=0;i<600;++i) {
        CHECK(d.tick(world,p,{}));
        CHECK(!World::overlaps(p.feet,d.units[0].hull()));
    }
    CHECK(d.units[0].waiting && d.units[1].phase==600);
    int held=d.units[0].phase;
    CHECK(held%50==0);
    World barricade;
    barricade.solids.push_back({{-3,0,8},{-2,2,9}});
    Player away;
    rig::Depot stopped;
    for(int i=0;i<300;++i) CHECK(stopped.tick(barricade,away,{}));
    CHECK(stopped.units[0].waiting && stopped.units[0].feet().z<8);
    barricade.solids.clear();
    CHECK(stopped.tick(barricade,away,{}) && !stopped.units[0].waiting);
    for(int i=0;i<40;++i) CHECK(d.tick(world,p,{right}));
    CHECK(!d.units[0].waiting && d.units[0].phase>held);
    // A frozen guard remains solid. Never silently restore inside the player.
    d=rig::Depot{};
    d.frozen=true;
    p=Player{};
    p.feet.x=2.35f;
    for(int i=0;i<150;++i) CHECK(d.tick(world,p,{forward|sprint}));
    CHECK(p.feet.z>=14.18f && p.feet.z<14.27f && p.feet.y==0);
    Input toggle;
    toggle.toggleInfantry=true;
    CHECK(d.tick(world,p,toggle) && !d.active);
    for(int i=0;i<17;++i) CHECK(d.tick(world,p,{forward}));
    CHECK(World::overlaps(p.feet,d.units[1].hull()));
    CHECK(d.tick(world,p,toggle) && d.pending && !d.active);
    CHECK(d.trace({2.35f,1,17},{0,0,-1},5).index<0);
    for(int i=0;i<36;++i) CHECK(d.tick(world,p,{back}));
    CHECK(d.active && !d.pending && d.frozen);
    p.feet={1.68f,0,13.55f};
    for(int i=0;i<30;++i) CHECK(d.tick(world,p,{leanRight}));
    CHECK(p.lean>0 && p.lean<.20f);
    // The same ray clears the head once the guard crouches.
    Vec origin{2.35f,1.64f,16},dir{0,0,-1};
    auto hit=d.trace(origin,dir,4);
    CHECK(hit.index==1 && hit.region==rig::Region::head && hit.distance>2);
    CHECK(d.trace(origin,dir,hit.distance-.01f).index<0);
    d.units[1].phase=430;
    CHECK(d.trace(origin,dir,4).index<0);
    d.units[1].phase=0;
    auto front=rig::Frame{}.turn(-.48f).z;
    CHECK(d.trace(Vec{2.35f,.12f,13.55f}+front*2,front*(-1),4).index<0);
    // Intercept a fast round crossing the whole body in one step. Cover
    // must win when closer, and a soldier cannot add to panel scores.
    Scene wall(Scene::Empty{});
    wall.box(2.35f,0,15,2,2,.1f,0xcccccc);
    Sight cover(wall.mesh);
    p=Player{};
    p.feet={2.35f,0,16};
    CHECK(d.trace(p.camera(),p.look(),cover.measure(p),.08f).index<0);
    CHECK(d.trace(p.camera(),p.look(),ridge.measure(p),.08f).index==1);
    Rifle gun;
    Score score;
    Effects strikes;
    gun.rounds[0]={origin,dir*420,3};
    gun.tick(p,{},world,cover,&score,&d,&strikes);
    CHECK(gun.impacts==1 && !strikes.entries[0].soldierId && d.units[1].contacts==0);
    gun.rounds[0]={origin,dir*420,3};
    gun.tick(p,{},world,ridge,&score,&d,&strikes);
    CHECK(gun.impacts==2 && strikes.entries[1].soldierId==2 && d.units[1].contacts==1);
    CHECK(strikes.entries[1].type==Effect::body && !gun.rounds[0].ticks && !score.count && d.units[1].reaction.region==rig::Region::head);
    p.feet.z=14.22f;
    p.armed=true;
    p.aim=1;
    Input aim;
    aim.observing=aim.fire=true;
    gun.tick(p,aim,world,ridge,&score,&d,&strikes);
    CHECK(gun.blocked && !gun.shots);
    // Live input, including a multi-tick freeze and a real aimed shot.
    Simulation sim(world,ridge);
    Input focus;
    focus.selectRifle=focus.observing=focus.toggleFreeze=true;
    focus.mx=221;
    focus.my=15;
    for(int i=0;i<3;++i) CHECK(sim.pump(80ms,focus));
    CHECK(sim.depot().frozen && !focus.toggleFreeze);
    focus.fire=true;
    CHECK(sim.pump(30ms,focus));
    CHECK(sim.depot().units[1].contacts==1 && sim.effects().entries[0].soldierId==2);
    focus.toggleFreeze=true;
    CHECK(sim.pump(70ms,focus));
    CHECK(!sim.depot().frozen && sim.depot().units[1].reaction.remaining==38);
    CHECK(sim.pump(50ms,toggle) && !sim.depot().active);
    Input resetAll{reset};
    CHECK(sim.pump(10ms,resetAll) && sim.depot()==rig::Depot{} && !sim.effects().count && sim.verify());
}

void checkResponses() {
    namespace rig=top::range::infantry;
    using rig::Region;
    rig::Soldier guard{2};
    auto base=guard.pose();
    auto pose=[&](Region region,int side,Vec velocity) {
        auto soldier=guard;
        soldier.record({0,1,region,side},base.chest.point({side*.2f,.36f,0}),velocity);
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

int main() {
    checkResponses();
    checkFirstPerson();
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
    auto cues=[](const Rifle& before,const Rifle& after,const Effects* strikes=nullptr) {
        std::vector<Cue> events;
        soundEvents(before,after,{},[&](Cue cue,float gain,Vec) {
            CHECK(gain>0 && gain<=1);
            events.push_back(cue);
        });
        if(strikes) impactSounds(*strikes,0,[&](Cue c,float,Vec){events.push_back(c);});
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
    World sill;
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
        CHECK(std::abs(p.y-ground(p.x,p.z))<.0001f);
    }
    CHECK(bearing(0)==0 && bearing(-.001f)==0 && bearing(-1.5707963f)==270);
    CHECK(bearing(1.5707963f)==90 && bearing(-3.1415926f)==180);
    Player observer;
    Sight ridge(scene.mesh);
    checkDepot(world,ridge);
    {
        Player listener;
        Rifle pair;
        Effects simultaneous;
        pair.rounds[0]={{0,1,17},{0,-200,0},3};
        pair.rounds[1]={{1,1,17},{0,-200,0},3};
        pair.tick(listener,{},world,ridge,nullptr,nullptr,&simultaneous);
        CHECK(simultaneous.count==2);
        int heard=0;
        auto hear=[&](Cue cue,float,Vec source) {
            CHECK(cue==Cue::thud && source.x==float(heard));
            ++heard;
        };
        impactSounds(simultaneous,0,hear);
        impactSounds(simultaneous,2,hear);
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
    Mesh fixture;
    auto surface=[&](float z) {
        for (Vec v : {Vec{-2,0,z},Vec{2,0,z},Vec{0,3,z}})
            fixture.push_back({v,{},0});
    };
    surface(-20);
    for (int i=0;i<32;++i) surface(-40);
    surface(8);
    surface(17.99f); // clipped by the camera
    observer.pitch=0;
    CHECK(Sight(fixture).measure(observer)==10);
    observer.feet.x=3;
    CHECK(Sight(fixture).measure(observer)<0);
    // A face between the eye and muzzle must prevent firing entirely.
    // The more distant face still stops a moving round on tick three.
    Sight panel(fixture);
    Player shooter;
    shooter.pitch=0;
    shooter.armed=true;
    shooter.aim=1;
    Input trigger;
    trigger.observing=true;
    trigger.fire=true;
    Rifle gun;
    gun.tick(shooter,trigger,world,panel);
    CHECK(gun.blocked && !gun.shots && !gun.impacts && gun.ammo==20);
    CHECK(cues({},gun).empty() && gun.flashTicks()==0);
    CHECK(shooter.kick==0 && shooter.lowered>0);
    shooter.lowered=0;
    fixture.resize(fixture.size()-3);
    Sight distant(fixture);
    gun=Rifle{};
    shooter.kick=0;
    gun.tick(shooter,trigger,world,distant);
    CHECK(gun.shots==1 && !gun.impacts && gun.rounds[0].ticks && shooter.kick>0);
    CHECK(cues({},gun)==std::vector{Cue::shot} && gun.flashTicks()==4);
    CHECK(cues(gun,gun).empty());
    Rifle inFlight=gun;
    Effects impacts;
    float height=gun.rounds[0].position.y;
    gun.tick(shooter,trigger,world,distant);
    CHECK(gun.shots==1 && !gun.impacts && gun.rounds[0].position.y<height);
    gun.tick(shooter,trigger,world,distant,nullptr,nullptr,&impacts);
    CHECK(gun.impacts==1 && std::abs(impacts.entries[0].point.z-8)<.0001f && !gun.rounds[0].ticks);
    CHECK(cues(inFlight,gun,&impacts)==std::vector{Cue::thud});
    Rifle beforeReload=gun;
    Input reload;
    reload.reload=true;
    gun.tick(shooter,reload,world,distant);
    CHECK(cues(beforeReload,gun)==std::vector{Cue::release});
    for(int i=1;i<Rifle::reloadTime;++i) gun.tick(shooter,trigger,world,distant);
    CHECK(gun.ammo==19 && gun.reserve==60 && gun.loading==1);
    Rifle finishing=gun;
    gun.tick(shooter,{},world,distant);
    CHECK(cues(finishing,gun)==std::vector{Cue::insert});
    CHECK(cues(finishing,{}).empty());
    CHECK(gun.ammo==20 && gun.reserve==59 && !gun.loading);
    gun.ammo=0;
    gun.reserve=3;
    Rifle emptyMag=gun;
    gun.tick(shooter,trigger,world,distant);
    CHECK(gun.shots==1 && cues(emptyMag,gun)==std::vector{Cue::click});
    gun.tick(shooter,reload,world,distant);
    for(int i=0;i<Rifle::reloadTime;++i) gun.tick(shooter,{},world,distant);
    CHECK(gun.ammo==3 && gun.reserve==0);
    // The nearest right-hand panel should stop an aimed shot.
    Player target;
    target.armed=true;
    target.aim=1;
    target.yaw=std::atan2(3.1f,28.5f);
    target.pitch=-.0042f;
    Rifle practice;
    Effects group;
    practice.tick(target,trigger,world,ridge,nullptr,nullptr,&group);
    for(int i=0;i<8;++i) practice.tick(target,{},world,ridge,nullptr,nullptr,&group);
    CHECK(group.entries[0].type==Effect::steel && cues({},practice,&group)==(std::vector{Cue::shot,Cue::ring}));
    CHECK(practice.impacts==1 && std::abs(group.entries[0].point.z+10.4675f)<.002f);
    CHECK(std::abs(group.entries[0].point.x-3.1f)<.02f);
    Score card;
    for(int id=0;id<4;++id) {
        Vec face=Score::centre(id)+Vec{0,0,.0325f};
        // A support post used to protrude through the lower painted face.
        int material=0;
        float t=ridge.trace(face+Vec{0,-.25f,1},{0,0,-1},2,0,&material);
        CHECK(material==8 && std::abs(t-1)<.0001f);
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
    Simulation scored(world,ridge);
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
    Simulation firing(world,ridge);
    // Holding aim against a real container must stay stable. Leaning
    // around its corner restores the sight without replaying a blocked click.
    Player cover;
    cover.feet={-4.65f,0,10.65f};
    cover.pitch=0;
    Input aim;
    aim.observing=true;
    aim.selectRifle=true;
    Rifle carried;
    auto advance=[&](int count) {
        for(int i=0;i<count;++i) {
            CHECK(world.tick(cover,aim));
            carried.tick(cover,aim,world,ridge);
            aim.selectRifle=aim.fire=false;
        }
    };
    advance(40);
    CHECK(cover.lowered==1 && carried.blocked && cover.sightAlignment()==0);
    aim.fire=true;
    advance(1);
    CHECK(carried.ammo==20 && !carried.shots && !carried.impacts);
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
    CHECK(carried.ammo==19 && carried.impacts==1);
    // A side edge can touch the gun even when the centre ray misses.
    Sight empty(Mesh{});
    World edge;
    edge.solids.push_back({{.03f,1.5f,17.4f},{.3f,2,17.6f}});
    Player side;
    side.armed=true;
    side.aim=1;
    Rifle atEdge;
    atEdge.tick(side,trigger,edge,empty);
    CHECK(atEdge.blocked && !atEdge.shots);
    // Sprint lowers the model. Switching equipment clears the pose.
    Simulation fast(world,ridge);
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
    Simulation optics(world,ridge);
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
    World thin;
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
    Simulation posture(world,ridge);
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
    World wall;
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
    hillside.feet={62,ground(62,61),61};
    for(int i=0;i<180;++i) {
        CHECK(wall.tick(hillside,{left|sprint}));
        CHECK(hillside.grounded && hillside.feet.y==ground(hillside.feet.x,hillside.feet.z));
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
    World steps;
    steps.solids.push_back({{-2,0,14},{2,.2f,17}});
    steps.solids.push_back({{-2,1.9f,14},{2,2.1f,17}});
    Player low;
    for(int i=0;i<50;++i) CHECK(steps.tick(low,{forward}));
    CHECK(low.feet.y==0 && low.feet.z>=17.32f);
    for(int i=0;i<100;++i) CHECK(steps.tick(low,{forward|crouch}));
    CHECK(low.feet.y==.2f && low.feet.z<16);
    for(int i=0;i<60;++i) CHECK(steps.tick(low,{}));
    CHECK(low.eye<1.6f && steps.clear(low.feet,low.eye+.14f));
    World ledge;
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
    Simulation session(world,ridge);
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
}
