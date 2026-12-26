// Linux LAN regression exercises the same authority actions as the dedicated
// server. Public roster and stock definitions supply both sides of the wire.
#include "../src/range/replication.hpp"
#include "../src/range/content.hpp"
#include "../src/range/prediction.hpp"
#include <cassert>
#include <iostream>
using namespace top::range;
int main() {
    data::Library l("assets/package.json","Mods",false,{},"core.grid");
    auto& m=l.missions.at("core.grid"); m.install();
    Scene scene(m.layout,false); m.prepare(scene);
    RangeState s(nullptr,scene.world.casualty);s.initialise(scene.world);
    Participant person;
    auto id=m.slots.front();
    int host=s.actors.get(id).host;
    auto step=[&](Input in){
        infantry::MotionOrder order{s.actors.handle(id),in};
        s.tick(scene.world,scene.collision,{},std::span(&order,1));
        person.act(s,scene.world,scene.collision,id,in,true);
    };
    int loaded=s.inventory.loaded();
    Input in; in.fire=true;
    step(in);
    assert(person.weapon.shots==1 && s.weapon.shots==0 && s.inventory.loaded()==loaded);
    Inventory guest(scene.world.casualty);
    auto sync=[&](){
        lan::Packet p;
        p.stock(s.inventory,host);
        lan::Packet q(p.words.data(),int(p.words.size()*4));
        q.stock(guest,host);
        q.finish();
    };
    sync();
    assert(guest.primary()!=s.inventory.primary());
    auto hat=guest.first(Store::head);
    in={}; in.transfer=guest.request({hat,Store::head,guest.contents(Store::ruck)});
    step(in);
    assert(person.result==Result::ok);
    sync();
    assert(guest.first(Store::head)==-1 && s.inventory.first(Store::head)>=0);
    step(in);
    assert(person.result==Result::stale);
    in={};in.reload=true;
    step(in);
    for(int i=0;i<350;++i) step({});
    assert(person.weapon.insertions==1);
    infantry::Patient casualty;
    casualty.add({infantry::Part::forearm,-1,{},{},0,.08f,.0001f});
    s.actors.replicatePatient(host,casualty);
    in={};
    in.use={{Store::player,infantry::siteOf(casualty.wounds[0])},Action::dress,s.inventory.revision};
    step(in);
    assert(person.care.active());
    for(int i=0;i<600;++i) step({});
    assert(s.actors.patient(host)->wounds.front().dressed);
    assert(s.health.wounds.empty());
    RangeState view(nullptr,scene.world.casualty);
    view.initialise(scene.world);
    lan::Packet update;
    update.snapshot(s,scene.world,id,person);
    lan::Packet read(update.words.data(),int(update.words.size()*4));
    read.snapshot(view,scene.world,id,person);
    read.finish();
    assert(view.health==*s.actors.patient(host) && view.weapon==person.weapon);
    // An incoming projectile must ignore its own actor and reach the primary
    // character through the same swept segment used for a local shot.
    auto forearm=playerBody(s.player,scene.world,s.inventory).joints.forearm[1];
    person.flight.launch(forearm.point({0,-.16f,.11f}),forearm.z*(-340),Ammo::ball,RoundSource::incoming);
    auto previous=s.contacts.entries.size();
    person.act(s,scene.world,scene.collision,id,{},false);
    assert(!s.health.wounds.empty() && s.contacts.entries.size()>previous);
    lan::Packet events;
    events.effects(s,previous);
    lan::Packet incoming(events.words.data(),int(events.words.size()*4));
    incoming.effects(view,previous);
    incoming.finish();
    assert(view.contacts.entries.back()==s.contacts.entries.back());

    Rescue link;
    link.helper=host;
    link.patient=Store::player;
    link.mode=Action::dragPerson;
    s.rescues.pairs.push_back(link);
    lan::Packet transport;
    transport.rescues(s.rescues,host);
    lan::Packet arrival(transport.words.data(),int(transport.words.size()*4));
    arrival.rescues(view.rescues,host);
    arrival.finish();
    assert(view.rescues.pairs.front().helper==Store::player && view.rescues.pairs.front().patient==host);

    lan::Prediction forecast;
    auto authoritative=view.player;
    auto initialAmmo=view.inventory.loaded();
    auto initialSoil=view.soil;
    in={};
    in.keys=forward;
    in.fire=true;
    forecast.advance(view,scene.world,1,in,true);
    auto accepted=view.player;
    forecast.advance(view,scene.world,2,in,true);
    auto predicted=view.player;
    assert(predicted.feet!=authoritative.feet);
    view.player=accepted;
    forecast.before(view);
    forecast.reconcile(view,scene.world,1,5,predicted.feet,false);
    assert(forecast.pending.size()==1 && predicted==view.player);
    assert(view.inventory.loaded()==initialAmmo && view.soil==initialSoil && view.soil.pending.empty());

    // A hostile slot must not inherit friendly access to the primary pack.
    RangeState opposing(nullptr,scene.world.casualty);
    opposing.initialise(scene.world);
    auto opponent=m.slots.at(1);
    Participant other;
    lan::Packet relations;
    relations.snapshot(opposing,scene.world,opponent,other);
    lan::Packet received(relations.words.data(),int(relations.words.size()*4));
    received.snapshot(view,scene.world,opponent,other);
    received.finish();
    assert(view.actors.get(opponent).subject==Subject::hostile);
    assert(view.actors.get(id).subject==Subject::hostile);
    auto body=playerBody(opposing.player,scene.world,opposing.inventory);
    body.handle=opposing.actors.handle(opponent);
    body.host=opposing.actors.get(opponent).host;
    auto motion=opposing.actors.motion(body.host);
    int remoteHost=body.host;
    other.exchange(opposing,remoteHost,motion,body,true);
    assert(opposing.actors.view().bodies[opposing.actors.handle(id).slot].subject==Subject::hostile);
    other.exchange(opposing,remoteHost,motion,body,false);
    assert(opposing.actors.view().bodies[opposing.actors.handle(id).slot].subject==Subject::friendly);

    Soil source,remote;
    source.area.columns=2;
    source.area.rows=1;
    source.area.surfaces={SurfaceType::mud,SurfaceType::mud};
    remote.area=source.area;
    auto send=[&](int tile,Soil::Dirty rectangle,bool initial) {
        lan::Packet packet;
        packet.terrain(source,tile,rectangle,initial);
        lan::Packet copy(packet.words.data(),int(packet.words.size()*4));
        copy.terrain(remote);
        copy.finish();
    };
    source.write(80,23,{107,333,990});
    source.write(81,25,{-20,321,101});
    send(1,{0,0,79,79},true);
    assert(remote.tiles==source.tiles && remote.changed.contains(0));
    source.publish();
    source.write(80,23,{});
    source.write(81,25,{15,234,432});
    send(1,source.changed.at(1),false);
    assert(remote.tiles==source.tiles);
    source.publish();
    source.write(81,25,{});
    source.publish();
    for(int tile:source.published) send(tile,source.changed.at(tile),false);
    assert(remote.tiles.empty());
    // The slow guest starts behind the window, then consumes consecutive batches.
    for(int i=0;i<12000;++i) s.contacts.add({float(i),0,0},Surface::steel);
    size_t cursor=0;
    while(cursor<s.contacts.total()) {
        lan::Packet batch;
        batch.effects(s,cursor);
        lan::Packet receive(batch.words.data(),int(batch.words.size()*4));
        size_t position{};
        receive.effects(view,position);
        receive.finish();
        assert(position==cursor);
    }
    assert(view.contacts.total()==s.contacts.total() && view.contacts.entries==s.contacts.entries);
    std::cout<<"PASS guest combat, kit, stale revision, treatment, soil baseline and edits"<<std::endl;
}
