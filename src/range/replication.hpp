// LAN peers exchange explicit little-endian fields. Only the authority ticks
// gameplay. Guest snapshots rebuild the local camera and visible roster.
#pragma once
#include "simulation.hpp"
#include <bit>
#include <cstring>

namespace top::range::lan {
struct Invalid {};
struct Packet {
    std::vector<uint32_t> words;
    size_t cursor{};
    bool reading=false;
    Packet()=default;
    Packet(const void* data,int bytes) : reading(true) {
        if(bytes<4 || bytes%4 || bytes>512*1024) throw Invalid{};
        words.resize(bytes/4);
        std::memcpy(words.data(),data,bytes);
    }
    void finish() const { if(cursor!=words.size()) throw Invalid{}; }
    template<class T> void field(T& v) {
        static_assert(sizeof(T)==4 && std::endian::native==std::endian::little);
        if(reading) {
            if(cursor==words.size()) throw Invalid{};
            v=std::bit_cast<T>(words[cursor++]);
            if constexpr(std::is_floating_point_v<T>)
                if(!std::isfinite(v) || std::abs(v)>1e7f) throw Invalid{};
        } else words.push_back(std::bit_cast<uint32_t>(v));
    }
    void field(bool& v) { int i=v; field(i); v=i!=0; }
    void field(Vec& v) { fields(v.x,v.y,v.z); }
    void field(infantry::Frame& f) { fields(f.o,f.x,f.y,f.z); }
    template<class... T> void fields(T&... values) { (field(values),...); }
    void expect(int value) { int n=value; field(n); if(n!=value) throw Invalid{}; }
    void intent(Input& in) {
        auto& d=in.drive;
        int action=int(in.use.action);
        fields(in.keys,in.mx,in.my,in.freeLook,in.vDown,in.vReleased,in.stanceSteps,
               in.use.target.host,in.use.target.mount,action,d.throttle,d.steer,d.brake,
               d.ignition,d.range,d.lock,d.pressure,d.shift,d.parking,d.camera,d.handbrake,d.reverse);
        if(!reading) return;
        in.keys&=validKeys&~reset;
        in.mx=std::clamp(in.mx,-1000,1000);
        in.my=std::clamp(in.my,-1000,1000);
        in.stanceSteps=std::clamp(in.stanceSteps,-1,1);
        if(action>=int(Action::drive) && action<int(Action::count)) in.use.action=Action(action);
        d.throttle=std::clamp(d.throttle,-1.f,1.f);
        d.steer=std::clamp(d.steer,-1.f,1.f);
        d.brake=saturate(d.brake);
    }
    void motion(Player& m) {
        fields(m.feet,m.velocity,m.yaw,m.pitch,m.eye,m.lean,m.stride,m.gait,m.headYaw,m.headPitch,
               m.grounded,m.seated,m.cabin,m.vehicleHost,m.deck,m.passengerEye,m.seatLook,m.armed,m.packed);
    }
    void snapshot(RangeState& state,const World& world,int slot) {
        auto& roster=state.actors;
        expect(int(roster.size()));
        int host=roster.get(slot).host;
        Player primary=state.player;
        motion(primary);
        for(size_t i=0;i<roster.size();++i) {
            auto id=roster.at(i).host;
            Player m=reading ? Player{} : roster.motion(id);
            motion(m);
            if(reading) {
                if(id==host) state.player=m;
                roster.relocate(id,id==host ? primary : m,world);
            }
        }
        auto& cars=state.vehicles;
        expect(int(cars.size()));
        for(size_t i=0;i<cars.size();++i) {
            auto& v=cars.at(i);
            fields(v.body.pose,v.body.velocity,v.running,v.rpm,v.park,v.external,v.turretYaw);
            for(auto& p:v.panels) fields(p.amount,p.opened);
            for(int j=0;j<v.spec().count;++j) field(v.wheels[j].pose);
            for(auto& occupant:v.occupants) {
                field(occupant);
                if(reading) {
                    if(occupant==host) occupant=Store::player;
                    else if(occupant==Store::player) occupant=host;
                }
            }
        }
        expect(int(state.objects.size()));
        for(auto& o:state.objects) fields(o.center,o.yaw);
        auto& text=state.script.objective;
        int n=int(text.size());
        field(n);
        if(n<0 || n>4096) throw Invalid{};
        if(reading) text.resize(n);
        for(auto& ch:text) { int c=ch; field(c); ch=char(c); }
    }
};
}
