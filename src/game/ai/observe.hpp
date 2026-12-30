// Called once after the authority finishes motion, equipment and impacts.
// Consume committed gameplay changes even without a renderer or audio mixer.
#pragma once
#include "perception.hpp"
namespace top::range::ai {
template<class State> void observe(State& state,const World& world,const Sight& geometry){
    auto& plan=assets().perception;
    auto& a=state.actors;
    auto& ai=state.senses;
    if(!plan.enabled || !a.active || !a.size()){
        ai.subjects.clear();ai.traces.clear();return;
    }
    if(a.frozen)return;
    auto bodies=a.view().bodies;
    auto& log=state.contacts;
    auto& data=ai.data;
    ai.begin(plan,log.tick,bodies.size());
    auto& weather=state.soil.weather;
    auto time=log.tick+state.soil.environmentTicks;
    OpticalScene optics{&log.air,&weather,time};
    float daylight=saturate(std::sin((world.daylight.sample(time)-6.f)*.261799388f)*4);
    float moon=0;
    if(daylight<1 && weather.layout){
        auto& c=*weather.layout;
        moon=Moon::sample(c,c.clock.elapsed(time),world.daylight.azimuth,assets().overcast).light;
    }
    auto clothing=[&](Sample& s,const infantry::Kit& kit){
        if(kit.shirt>=0)s.contrast*=state.inventory.info(kit.shirt).visibility;
        if(kit.vest>=0)s.contrast*=state.inventory.info(kit.vest).visibility;
        if(kit.head>=0)s.hearingGain=state.inventory.info(kit.head).hearing;
    };
    auto sound=[&](Sample& s,auto& history,const Rifle* gun,int step){
        if(gun){
            int reloads=gun->insertions+gun->removals;
            if(history.shots<gun->shots)ai.emit(s.eye,Cue::shot,s.key);
            if(history.reloads<reloads)ai.emit(s.chest,Cue::reload,s.key);
            history.shots=gun->shots;history.reloads=reloads;
        }
        if(history.step!=step && s.awake && !s.vehicle && s.motion>0)ai.emit(s.leg,Cue::step,s.key,.25f+s.motion);
        history.step=step;
    };
    for(size_t i=0;i<bodies.size();++i){
        auto& body=bodies[i];auto& m=data.minds[i];auto& p=plan.presets[m.policy];
        auto motion=a.motion(body.host);
        auto& vitals=a.patient(body.host)->vitals;
        auto user=state.participants.find(a.placement(i).id);
        Sample s;
        s.identity=int(plan.ids[i]);s.key=body.host;s.team=plan.teams[i];s.group=plan.groups[i];
        s.vehicle=motion.vehicleHost;s.awake=vitals.awake();
        s.human=user!=state.participants.end() && user->second.connected;
        s.eye=body.joints.head.o;s.axis=motion.gaze();s.chest=body.joints.chest.o;
        if(motion.seated){
            auto camera=motion;
            auto truck=state.vehicles.find(motion.vehicleHost);
            if(truck && !truck->external)stationView(camera,motion,truck,body.host,motion.observing,geometry);
            s.eye=camera.camera();s.axis=camera.gaze();
        }
        s.leg=body.joints.shin[0].o;s.arm=body.joints.forearm[1].o;
        s.radio=body.kit.radio>=0;
        s.condition=p.response(2,1-p.injury*saturate(vitals.trauma+vitals.pain*.5f));
        s.height=motion.eye;s.motion=saturate(infantry::length(motion.velocity)*.4f);
        s.contrast=p.camouflage;clothing(s,body.kit);
        if(motion.observing)s.zoom=p.optics;
        else if(motion.aim>.9f && body.kit.rifle>=0)s.zoom=motion.weaponZoom;
        sound(s,m,user==state.participants.end()?nullptr:&user->second.weapon,int(motion.stride*2));
        ai.subjects.push_back(s);
    }
    auto& player=state.player;
    Sample local;
    local.key=Store::player;local.team=int(Subject::friendly)+1;local.human=true;
    local.eye=player.camera();local.axis=player.gaze();local.height=player.eye;
    local.chest=local.eye-Vec{0,.28f,0};local.arm=local.chest+player.viewRight()*.24f;
    local.leg=player.feet+Vec{0,.24f,0};local.vehicle=player.vehicleHost;
    local.motion=saturate(infantry::length(player.velocity)*.4f);
    local.awake=state.health.vitals.awake();
    clothing(local,infantry::Kit::read(state.inventory,Store::player));
    Mind history;
    history.shots=data.playerShots;history.reloads=data.playerReloads;history.step=data.playerStep;
    sound(local,history,&state.weapon,int(player.stride*2));
    data.playerShots=history.shots;data.playerReloads=history.reloads;data.playerStep=history.step;
    ai.subjects.push_back(local);
    // Vehicles share the visual candidate path. Crew vision comes only from
    // occupied stations. A hull observation never resolves its occupants.
    for(size_t j=0;j<state.vehicles.size();++j){
        auto& v=state.vehicles.at(j);
        Sample hull;
        hull.key=v.host;hull.human=true;hull.vehicle=v.host;
        hull.chest=v.body.pose.o;hull.eye=hull.chest+Vec{0,1,0};
        hull.arm=hull.chest+v.body.pose.x;hull.leg=hull.chest-v.body.pose.x;
        hull.motion=saturate(v.speed()*.2f);
        ai.subjects.push_back(hull);
    }
    ai.index(world);
    Queries query{world,geometry,{},state.objects};
    for(auto it=log.entries.rbegin();it!=log.entries.rend() && it->born==log.tick;++it)
        ai.emit(it->point,it->surface==Surface::demonstration?Cue::blast:Cue::impact);
    data.doors.resize(state.objects.size());
    for(size_t j=0;j<state.objects.size();++j){
        auto& o=state.objects[j];
        if(o.has(hinged) && o.revision!=data.doors[j])ai.emit(o.center,Cue::door);
        data.doors[j]=o.revision;
    }
    for(size_t j=0;j<state.vehicles.size();++j){
        auto& v=state.vehicles.at(j);
        if(v.running && (data.now+j)%25==0)ai.emit(v.body.pose.o,Cue::engine,0,.4f+saturate(v.speed()*.08f));
    }
    float gain=1;
    for(auto& s:ai.subjects)gain=std::max(gain,s.hearingGain);
    std::array<float,size_t(Cue::count)> reach{};
    for(auto& p:plan.presets)for(size_t k=0;k<reach.size();++k)
        reach[k]=std::max(reach[k],p.reach[k]*p.hearing*gain);
    // A supersonic segment can cross the listener once at closest approach.
    // The listener hears that point on the trajectory, never the shooter.
    auto cracks=[&](const Projectiles& shots,int owner){
        for(auto& shot:shots.rounds){
            if(!shot.ticks || infantry::dot(shot.velocity,shot.velocity)<343*343)continue;
            auto segment=shot.velocity*.01f;
            float lengthSq=infantry::dot(segment,segment);
            ai.grid.around(shot.position,reach[size_t(Cue::crack)]+std::sqrt(lengthSq),[&](int i){
                if(size_t(i)>=data.minds.size())return;
                auto& s=ai.subjects[i];
                float t=infantry::dot(shot.position-s.eye,segment)/lengthSq;
                if(t<0 || t>=1)return;
                ai.hear(i,{shot.position-segment*t,Cue::crack,owner,1},
                    plan.presets[data.minds[i].policy],query,0);
            });
        }
    };
    cracks(state.flight,Store::player);
    for(auto& [id,actor]:state.participants)cracks(actor.flight,a.get(id).host);
    for(auto& e:ai.events)ai.grid.around(e.position,reach[size_t(e.cue)]*e.gain,[&](int i){
        if(size_t(i)>=data.minds.size())return;
        auto& s=ai.subjects[i];
        auto& p=plan.presets[data.minds[i].policy];
        auto v=state.vehicles.find(s.vehicle);
        float mask=v && v->running?p.engineMask:0.f;
        if(weather.layout)mask+=weather.air(s.eye.x,s.eye.z).precip*p.ambientMask;
        ai.hear(i,e,p,query,saturate(mask));
    });
    for(size_t i=0;i<data.minds.size();++i){
        auto& m=data.minds[i];
        if(m.next>data.now)continue;
        auto& s=ai.subjects[i];auto& p=plan.presets[m.policy];
        float cloud=assets().overcast;
        if(weather.layout)cloud=std::max(cloud,weather.air(s.eye.x,s.eye.z).cloud);
        auto view=optics.from(s.eye);
        // Legacy skies cap detection range. A layered sky tests the actual
        // path, including views from above the cloud deck or valley mist.
        float scale=1;
        if(!view.sky.enabled()){
            float range=assets().visibilityMetres;
            if(assets().stormVisibility>0)range=std::lerp(range,assets().stormVisibility,cloud);
            scale=std::clamp(range/(p.range*s.zoom),.001f,1.f);
        }
        ai.scan(int(i),p,query,view,std::max(daylight*(1-.45f*cloud),moon),scale);
    }
    ai.communicate(plan,query,optics);
}
}
