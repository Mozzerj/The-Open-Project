// Presentation draws each vehicle using the chassis pose and wheel contacts from VehiclePhysics.
// carrier_model.hpp resolves packed parts. UtilityModel supplies geometry when art is absent.
#pragma once
#include "infantry.hpp"
#include "frame.hpp"
#include "vehicle.hpp"
#include "carrier_model.hpp"

namespace top::range {
// The geometry cache follows only inputs used by UtilityModel and the cable.
// Headlamps and fires use live state separately on every frame.
struct VehicleVisual {
    std::vector<RigidDraw> parts;
    std::vector<infantry::BodyVertex> deformed;
    std::vector<ActorSurface> surfaces;
    struct Body {
        const VehicleSpec* spec{};
        VehicleType type{};
        infantry::Frame pose{};
        float turret{},steer{},rpm{},speed{},pitch{},roll{},lever{},pedal{},fan{};
        float retraction{};
        bool cabinLight{};
        bool distant{},cargo{};
        unsigned lights{};
        int anchor=-1;
        Vec endpoint{};
        float length{};
        bool bar{};
        bool operator==(const Body&) const = default;
    } body;
    struct Damage {
        int detached;
        bool working;
        float dent;
        Vec mark;
        bool operator==(const Damage&) const = default;
    };
    std::vector<infantry::Frame> wheels;
    std::array<float,panelsPerSide*2> panels{};
    std::vector<Damage> sections;
    struct Piece { int root; infantry::Frame pose; bool operator==(const Piece&) const = default; };
    std::vector<Piece> loose;
    bool update(const Truck& v,bool distant,bool authored) {
        Body next{};
        next.spec=&v.spec();
        next.type=v.type;
        next.pose=v.body.pose;
        next.turret=v.spec().aircraft?v.rotor.angle:v.turretYaw;
        if(v.spec().aircraft){
            next.fan=v.rotor.tailAngle;
            if(!distant){
                next.pitch=v.rotor.pitch;next.roll=v.rotor.roll;
                next.lever=v.rotor.collective;next.pedal=v.avionics.pedals;
                next.cabinLight=v.avionics.light && v.avionics.powered;
            }
        }
        if(v.spec().wing) {
            next.retraction=v.flight.retraction;
            next.pitch=v.flight.elevator;
            next.roll=v.flight.aileron;
            next.pedal=v.flight.rudder;
        }
        next.distant=distant;
        next.cargo=v.service.cargoLayout;
        if(authored ? v.spec().walkable && !distant : v.type==VehicleType::direct) {
            next.steer=v.steer;
            next.rpm=v.rpm;
            next.speed=v.speed();
            if(!authored) next.lights=v.running | v.park<<1 | v.low<<2 | v.locked<<3 |
                v.soft<<4 | (v.direction==0)<<5 | (v.direction<0)<<6;
        }
        auto& line=v.service.line;
        if(line.point>=0 && !line.secured) {
            next.anchor=line.point;
            next.endpoint=line.fixed;
            next.length=line.length;
            next.bar=line.bar;
        }
        bool changed=body!=next;
        if(changed) body=next;
        auto remember=[&](auto& old,const auto& value) {
            if(old!=value) {old=value;changed=true;}
        };
        auto size=[&](auto& values,size_t n) {
            if(values.size()!=n) {values.resize(n);changed=true;}
        };
        size(wheels,v.wheels.size());
        for(size_t i=0;i<wheels.size();++i) remember(wheels[i],v.wheels[i].pose);
        for(size_t i=0;i<panels.size();++i) remember(panels[i],v.panels[i].amount);
        size(sections,v.sections.size());
        for(size_t i=0;i<sections.size();++i) {
            auto& s=v.sections[i];
            remember(sections[i],Damage{s.detached,v.condition[i]>0,s.dent,s.dent>0?s.mark:Vec{}});
        }
        size(loose,v.loose.size());
        for(size_t i=0;i<loose.size();++i) remember(loose[i],Piece{v.loose[i].root,v.loose[i].body.pose});
        return changed;
    }
};

struct UtilityModel {
    std::optional<RigidAsset> model;
    Mesh hull,tyre,controls,needle,seat,mainBlade,tailBlade,cockpit,pedal,lever,light;
    std::vector<Mesh> sliding,farDoors;
    std::vector<std::pair<int,Mesh>> wingSections;
    std::array<Mesh,panelsPerSide> panels;
    const SessionAssets* art;
    UtilityModel(VehicleType type=VehicleType::direct,const SessionAssets& resources=top::range::assets(),
                 const VehicleSpec* config=nullptr) : art(&resources) {
        const auto& utility=config?*config:top::range::utility;
        const auto& carrier=config?*config:top::range::carrier;
        if(resources.wheeledRig && !resources.vehicle.empty()) {
            if(resources.wheels.empty() || resources.wheels.size()!=size_t(utility.count))
                throw std::runtime_error("Wheeled rig needs a mesh binding for every wheel");
            // Unbound geometry remains in one static hull. Optional doors and
            // flying surfaces have one transform each, with no per-frame lookup.
            std::vector<std::string_view> hinges;
            if(auto wing=utility.wing.get()) {
                if(wing->legs.size()!=resources.wheels.size())
                    throw std::runtime_error("Wheel and landing gear counts differ");
                for(auto& leg:wing->legs) hinges.push_back(leg.doorMesh);
                for(auto& surface:wing->surfaces) hinges.push_back(surface.mesh);
            }
            model.emplace(resources.vehicle,resources.wheels,hinges,resources.vehicleAsset);
            return;
        }
        if(!resources.vehicle.empty() && (type==VehicleType::walk || resources.walkable==0))
            model.emplace(resources.vehicle,std::span<const std::string>{},std::span<const std::string_view>{},resources.vehicleAsset);
        constexpr unsigned green=0x585e46,trim=0x303530,rubber=0x202223,steel=0x858779;
        infantry::Model m;
        if(utility.wing && !model) {
            // Mirror the physical boxes. Batch each breakable subtree once
            // so separation changes only its frame, never its vertices.
            const auto& zones=utility.damage.zones;
            auto box=[&](int slot,Vec centre,Vec size) {
                if(zones.empty()) slot=-1;
                while(slot>=0 && !zones[slot].strength) slot=zones[slot].parent;
                Mesh* mesh=&hull;
                if(slot>=0) {
                    centre=centre-zones[slot].centre;
                    auto it=std::find_if(wingSections.begin(),wingSections.end(),[&](auto& s){return s.first==slot;});
                    mesh=it==wingSections.end()?&wingSections.emplace_back(slot,Mesh{}).second:&it->second;
                }
                mesh->swap(m.part.mesh);
                m.box(centre,size,steel);
                mesh->swap(m.part.mesh);
            };
            for(int i=0;i<utility.modules;++i) {
                const auto& b=utility.shell[i];
                box(b.part,b.center,b.half*2);
            }
            for(int i=3+utility.count+(utility.walkable?8:0);i<int(zones.size());++i)
                if(zones[i].half.x>0) box(i,zones[i].centre,zones[i].half*2);
            float half=utility.width*.5f;
            m.shell({},{{-half,0,0},{-half,1,1},{half,1,1},{half,0,0}},rubber);
            tyre.swap(m.part.mesh);
            return;
        }
        if(utility.aircraft){
            auto& a=*utility.aircraft;
            for(auto& b:utility.shell)m.box(b.center,b.half*2,b.center.y<-.7f?rubber:0xbc5328);
            hull.swap(m.part.mesh);
            m.box({a.radius*.5f,0,0},{a.radius,.04f,.26f},trim);
            mainBlade.swap(m.part.mesh);
            m.box({0,a.tailRadius*.5f,0},{.035f,a.tailRadius,.09f},trim);
            tailBlade.swap(m.part.mesh);
            if(auto c=a.interior.get()){
                for(auto& d:c->doors){
                    m.box({},d.half*2,0xb34e26);
                    farDoors.push_back(m.part.mesh);
                    for(float side:{-1.f,1.f})m.box({0,.48f,side*(d.half.z-.022f)},{.046f,.56f,.041f},trim);
                    m.box({0,.73f,0},{.05f,.055f,2*d.half.z},rubber);
                    sliding.emplace_back().swap(m.part.mesh);
                }
                for(auto p:utility.seats){
                    m.box(p+Vec{0,-.49f,0},{.43f,.095f,.43f},trim);
                    m.box(p+Vec{0,-.23f,-.23f},{.43f,.55f,.09f},rubber);
                    m.box(p+Vec{0,.09f,-.24f},{.25f,.14f,.09f},trim);
                }
                for(auto& d:c->screens)m.box(d.centre+Vec{0,0,.034f},{d.width+.02f,d.height+.02f,.06f},0x151d22);
                for(auto& b:c->switches)m.box(b.centre+Vec{0,0,.023f},{.126f,.059f,.041f},rubber);
                cockpit.swap(m.part.mesh);
                m.box({0,.13f,0},{.025f,.26f,.025f},steel);
                m.box({0,.26f,0},{.045f,.085f,.05f},rubber);
                controls.swap(m.part.mesh);
                m.box({0,0,.15f},{.036f,.037f,.3f},trim);
                m.box({0,0,.28f},{.07f,.06f,.14f},rubber);
                lever.swap(m.part.mesh);
                m.box({},{.14f,.03f,.095f},steel);
                pedal.swap(m.part.mesh);
                auto lamp=c->lamp;
                for(float side:{-1.f,1.f})m.box({side*lamp.x,lamp.y,lamp.z},{.15f,.016f,.06f},0xffcf92);
                for(auto& vertex:m.part.mesh)vertex.material=92;
                light.swap(m.part.mesh);
            }
            return;
        }
        if(type==VehicleType::direct) {
            for(int i=0;i<utility.modules;++i) {
                auto part=utility.shell[i];
                m.box(part.center,part.half*2,part.part==2 ? trim : green);
            }
            m.box({0,.55f,1.59f},{1.86f,.042f,1.3f},green);
            m.box({0,.41f,2.247f},{1.24f,.31f,.04f},rubber);
            for(int i=-8;i<=8;++i) m.box({.069f*i,.41f,2.274f},{.026f,.27f,.034f},trim);
            for(int s:{-1,1}) {
                float side=float(s);
                m.box({0,-.09f,side*2.28f},{2,.20f,.12f},trim);
                m.box({side*.75f,.41f,2.264f},{.24f,.17f,.05f},0xd8d5bc);
                m.box({side*.74f,.17f,-2.28f},{.24f,.095f,.04f},0x9d402f);
                m.box({side*.9f,.53f,-1.59f},{.11f,.56f,1.37f},green);
                m.box({side*.99f,-.21f,.03f},{.19f,.07f,1.82f},trim);
                for(float z:{-.86f,.01f,.91f})
                    m.box({side*.892f,.91f,z},{.073f,.68f,.073f},trim);
                for(float z:{-.73f,.14f})
                    m.box({side*.968f,.51f,z},{.034f,.038f,.16f},rubber);
                m.box({side*1.01f,.72f,.78f},{.25f,.036f,.05f},trim);
                m.box({side*1.13f,.81f,.78f},{.16f,.235f,.07f},rubber);
                m.box({side*1.13f,.81f,.74f},{.14f,.21f,.016f},steel);
                for(float z:{-1.42f,1.42f}) m.box({side*.93f,.16f,z},{.22f,.085f,1.12f},trim);
            }
            m.box({0,.56f,-2.23f},{1.78f,.55f,.08f},green);
            for(int i=0;i<utility.capacity;++i) {
                auto seat=utility.seats[i];
                m.box(seat-Vec{0,.685f,.05f},{.59f,.13f,.54f},trim);
                m.box(seat-Vec{0,.39f,.29f},{.57f,.61f,.115f},trim);
                m.box(seat-Vec{0,.005f,.29f},{.32f,.21f,.105f},rubber);
            }
            m.box({0,.56f,.822f},{1.8f,.21f,.16f},rubber);
            m.box({.3f,.692f,.831f},{.73f,.065f,.125f},trim);
            for(int i=-5;i<=5;++i) m.box({-.39f+i*.047f,.6f,.737f},{.026f,.06f,.01f},trim);
            for(float x:{.35f,.53f}) {
                m.oval({x,.633f,.735f},{.078f,.078f,.012f},trim);
                m.oval({x,.633f,.73f},{.071f,.071f,.014f},0x101314);
                for(int i=-5;i<=5;++i) m.box({x+.06f*std::sin(i*.45f),.633f+.06f*std::cos(i*.45f),.714f},
                                               {.006f,.009f,.004f},0xcbcdb9);
            }
        } else if(resources.vehicle.empty()) for(int i=0;i<carrier.modules;++i) {
            auto part=carrier.shell[i];
            m.box(part.center,part.half*2,green);
        }
        hull.swap(m.part.mesh);
        for(auto& vertex:hull) vertex.material=32;
        m.shell({},{{-.14f,0,0},{-.14f,.35f,.35f},{-.105f,.415f,.415f},{.105f,.415f,.415f},
                    {.14f,.35f,.35f},{.14f,0,0}},rubber);
        m.shell({},{{-.153f,0,0},{-.153f,.22f,.22f},{.153f,.22f,.22f},{.153f,0,0}},green);
        for(int i=0;i<12;++i) {
            float a=i*infantry::pi/6;
            m.box({.17f*std::sin(a),0,.17f*std::cos(a)},{.041f,.31f,.041f},trim);
        }
        tyre.swap(m.part.mesh);
        const auto& spec=type==VehicleType::direct?utility:carrier;
        for(auto& vertex:tyre) {
            vertex.material=33;
            vertex.pos.x*=spec.width/.285f;
            vertex.pos.y*=spec.radius/.415f;
            vertex.pos.z*=spec.radius/.415f;
        }
        if(spec.walkable && resources.vehicle.empty()) {
            for(int i=0;i<panelsPerSide;++i) {
                m.box({},spec.hinges[i].half*2,green);
                panels[i].swap(m.part.mesh);
            }
            m.box({0,-.55f,0},{.4f,.1f,.4f},trim);
            m.box({0,-.34f,-.2f},{.4f,.43f,.06f},trim);
            seat.swap(m.part.mesh);
        }
        m.shell({},{{-.015f,.155f,.155f},{-.015f,.177f,.177f},{.015f,.177f,.177f},
                    {.015f,.155f,.155f},{-.015f,.155f,.155f}},rubber);
        m.box({},{.33f,.036f,.034f},trim);
        m.box({},{.13f,.058f,.10f},rubber);
        controls.swap(m.part.mesh);
        m.box({0,.024f,0},{.004f,.055f,.003f},0xdba36a);
        needle.swap(m.part.mesh);
    }
    static RigidDraw draw(const Mesh& mesh,infantry::Frame pose) { return {&mesh,pose}; }
    static RigidDraw draw(const RigidAsset::Part& part,infantry::Frame pose) {
        return {&part.vertices,pose,part.surface.get()};
    }
    void append(std::vector<infantry::BodyVertex>& out,const Truck& v,bool distant=false,
                std::vector<RigidDraw>* draws=nullptr,std::vector<ActorSurface>* surfaces=nullptr) const {
        const bool dented=!distant && std::any_of(v.sections.begin(),v.sections.end(),[](auto& s){return s.dent>0;});
        auto emit=[&](const auto& part,infantry::Frame pose) {
            auto d=draw(part,pose);
            const bool deform=dented && pose==v.body.pose;
            if(!deform && draws) {
                draws->push_back(d);
                return;
            }
            // OpenGL and dented Vulkan hulls use the same actor stream. Keep
            // UVs tied to the original vertices as the shell moves or bends.
            const auto& mesh=*d.mesh;
            if(d.surface && surfaces) {
                for(auto run:d.surface->spans)
                    if(d.surface->asset->materials[run.material].images[0]!=model::none)
                        surfaces->push_back({unsigned(out.size())+run.first,run.count,d.surface->asset,run.material});
            }
            if(!deform && (mesh.empty() || mesh.front().material!=5.25f)) {
                infantry::appendSection(out,mesh,pose);
                return;
            }
            for(size_t i=0;i<mesh.size();++i) {
                const auto& vertex=mesh[i];
                auto p=vertex.pos;
                if(deform) {
                    for(const auto& section:v.sections) if(section.dent>0) {
                        float weight=saturate(1-infantry::length(p-section.mark)/.45f);
                        if(weight>0) p=p-infantry::unit(section.mark)*(weight*section.dent);
                    }
                }
                out.push_back({pose.point(p),vertex.colour,vertex.material,d.pattern(i)});
            }
        };
        auto f=v.body.pose;
        if(model && !model->suspension.empty()) {
            appendVehicleParts(*model,emit,v,distant,tyre,*art);
            return;
        }
        if(v.spec().wing && !model) {
            if(!hull.empty()) emit(hull,f);
            for(auto& [slot,mesh]:wingSections) emit(mesh,v.sectionFrame(slot));
            for(int i=0;i<v.spec().count;++i) {
                if(v.flight.retraction>=1 && !v.missing(3+i)) continue;
                auto axle=v.wheelFrame(i).tilt(infantry::pi*.5f);
                float radius=v.spec().wheelRadius(i);
                axle.x=axle.x*radius;
                axle.z=axle.z*radius;
                emit(tyre,axle);
            }
            return;
        }
        if(auto a=v.spec().aircraft.get()){
            if(model)appendVehicleParts(*model,emit,v,distant,tyre,*art);
            else emit(hull,f);
            if(auto c=a->interior.get()){
                for(size_t i=0;i<sliding.size();++i){
                    auto& d=c->doors[i];
                    emit(distant?farDoors[i]:sliding[i],f.at(d.centre+d.slide*v.panels[i].amount));
                }
                if(!distant){
                    if(!model)emit(cockpit,f);
                    emit(controls,f.at(c->stick).pitch(v.rotor.pitch).tilt(v.rotor.roll));
                    emit(lever,f.at(c->lever).pitch(-.8f*v.rotor.collective));
                    for(float s:{1.f,-1.f})emit(pedal,f.at(c->pedals+Vec{s*.13f,0,-s*.06f*v.avionics.pedals}));
                    if(v.avionics.powered && v.avionics.light)emit(light,f);
                }
            }
            if(!v.missing(a->main))for(int i=0;i<a->blades;++i)
                emit(mainBlade,f.at(a->hub).turn(v.rotor.angle+2*infantry::pi*i/a->blades));
            if(!v.missing(a->tail))for(int i=0;i<a->tailBlades;++i)
                emit(tailBlade,f.at(a->fan).pitch(-v.rotor.tailAngle+i*2*infantry::pi/a->tailBlades));
            return;
        }
        for(int i=v.panelSlot(v.spec().walkable?8:0);i<int(v.sections.size());++i) {
            auto& z=v.spec().damage.zones[i];
            if(!z.half.x) continue;
            auto pose=v.sectionFrame(i);
            if(model && v.missing(i) && model->parts.contains(z.mesh+".broken"))
                emit(model->parts.at(z.mesh+".broken"),pose);
            else if(model && model->parts.contains(z.mesh)) emit(model->parts.at(z.mesh),pose);
            else {
                infantry::Model shape;
                shape.box({},z.half*2,v.function(i)>0?0x505644:0x343434);
                infantry::appendSection(out,shape.part.mesh,pose);
            }
        }
        if(model) {
            appendVehicleParts(*model,emit,v,distant,tyre,*art);
            if(distant || !v.spec().walkable) return;
            emit(controls,f.at({.48f,.6f,2.24f}).pitch(-1.2f).turn(v.steer*2));
            emit(needle,f.at({.32f,.64f,2.391f}).tilt(2.25f-4.5f*saturate(v.rpm/v.spec().maxRpm)));
            emit(needle,f.at({.66f,.64f,2.391f}).tilt(2.25f-4.5f*saturate(v.speed()/35)));
            return;
        }
        emit(hull,f);
        for(int j=0;j<v.spec().count;++j) emit(tyre,v.wheelFrame(j).tilt(infantry::pi*.5f));
        if(v.type==VehicleType::walk) {
            for(int i=0;i<int(v.panels.size());++i) emit(panels[i%panelsPerSide],v.missing(v.panelSlot(i))?v.sectionFrame(v.panelSlot(i)):v.panelBox(i));
            if(!distant) for(int i=0;i<v.spec().capacity;++i)
                if(v.seatEnabled(i)) emit(seat,f.at(v.spec().seats[i]).turn(v.spec().facing(i)));
            return;
        }
        emit(controls,f.at({.44f,.55f,.647f}).pitch(-1.2f).turn(v.steer*2));
        emit(needle,f.at({.35f,.633f,.71f}).tilt(2.25f-4.5f*saturate(v.rpm/v.spec().maxRpm)));
        emit(needle,f.at({.53f,.633f,.71f}).tilt(2.25f-4.5f*saturate(v.speed()/50)));
        infantry::Model lamps;
        int i=0;
        for(bool on:{v.running,v.park,v.low,v.locked,v.soft,v.direction==0,v.direction<0}) {
            lamps.box({.53f-i*.073f,.693f,.763f},{.029f,.015f,.008f},
                !on ? 0x35393a : i==0 ? 0x77c58c : i==1 ? 0xe56445 : 0xe6ac59);
            ++i;
        }
        infantry::appendSection(out,lamps.part.mesh,f);
    }
};
}
