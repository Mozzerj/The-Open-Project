// Headless LAN acceptance. Compare encoded data after changing only private
// state in the same packaged scene, then check receive-side erasure.
#include "../../src/range/replica_history.hpp"
#include "../../src/range/content.hpp"
#include <chrono>
#include <iostream>
using namespace top::range;
void require(bool value,const char* why) { if(!value) throw std::runtime_error(why); }
// Compare the exact direct path to shared candidates on a stationary roster.
// Include building the candidates so a single-client slowdown remains visible.
void measure(RangeState& s,Scene& scene,int slot,Participant& person,lan::Visibility rules) {
    lan::Audience reference,shared;
    lan::Candidates candidates;
    lan::StaticRays rays;
    lan::Packet full,filtered,patch;
    lan::ReplicaHistory history;
    auto encode=[&](bool reuse) {
        auto& audience=reuse?shared:reference;
        auto& packet=reuse?filtered:full;
        if(reuse) candidates.prepare(s,scene.world);
        audience.gather(s,scene.world,scene.collision,slot,rules,{},reuse?&candidates:nullptr,reuse?&rays:nullptr);
        packet.words.clear();
        packet.snapshot(s,scene.world,slot,person,&audience);
        patch.words.clear();
        history.encode(patch,packet);
    };
    encode(false);
    history.remember(1,full);
    history.acknowledge(1);
    std::array<std::vector<double>,2> times;
    for(int i=0;i<101;++i) {
        s.contacts.tick+=5;
        for(int order=0;order<2;++order) {
            bool reuse=(order+i)%2;
            auto start=std::chrono::steady_clock::now();
            encode(reuse);
            times[reuse].push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count());
        }
        require(shared.sameGrants(reference) && full.words==filtered.words,"Candidate mismatch");
    }
    lan::Packet stock;
    stock.stock(s.inventory,shared.host,&shared);
    std::cout<<"actors="<<s.actors.size()<<" snapshot="<<full.words.size()*4<<" stock="<<stock.words.size()*4
             <<" tick_delta="<<patch.words.size()*4;
    for(auto& t:times) {
        std::sort(t.begin(),t.end());
        std::cout<<" p50/95/99_us="<<t[50]<<"/"<<t[95]<<"/"<<t[99];
    }
    std::cout<<std::endl;
}
int main(int argc,char** argv) {
    std::string id=argc>=2?argv[1]:"core.grid";
    data::Library library("assets/package.json",argc==3?argv[2]:"Mods",false,{},id);
    auto& mission=library.missions.at(id);
    mission.install();
    Scene scene(mission.layout,false);
    mission.prepare(scene);
    RangeState s(nullptr,scene.world.casualty);
    s.initialise(scene.world);
    auto slot=mission.slots.front();
    auto& person=s.participants[slot];
    if(argc>=2) { measure(s,scene,slot,person,mission.visibility); return 0; }
    lan::Audience view;
    auto capture=[&] {
        lan::Packet p;
        view.gather(s,scene.world,scene.collision,slot,{});
        p.snapshot(s,scene.world,slot,person,&view);
        return p.words;
    };
    auto originalWords=capture();
    s.senses.data.minds.resize(1);
    s.senses.data.minds[0].contacts.push_back({42,4,1,9,ai::Source::sight,{50,2,60},1,-1,1,0});
    s.senses.data.choices.resize(1);
    s.senses.data.choices.front().task=ai::Task::engage;
    s.senses.data.choices.front().point={11,5,12};
    require(capture()==originalWords,"Private AI evidence changed a peer packet");
    s.senses={};
    auto initial=capture();
    s.health.vitals.pain+=.1f;
    require(initial==capture(),"Other patient's pain reached the wire");
    s.script.objective="secret";
    require(initial==capture(),"Private objective reached the wire");
    bool rejected=false;
    try {lan::Visibility::parse("everyone");} catch(const std::runtime_error&) {rejected=true;}
    require(rejected,"Unknown permission accepted");
    auto host=s.actors.get(slot).host;
    auto enemy=s.actors.get(mission.slots.at(1)).host;
    auto motion=s.actors.motion(host);
    auto remote=s.actors.motion(enemy);
    remote.feet=motion.feet-motion.gaze()*8;
    s.actors.relocate(enemy,remote,scene.world);
    auto hidden=capture();
    lan::Audience sensor;
    auto head=s.actors.view().bodies[s.actors.handle(mission.slots.at(1)).slot].joints.head.o;
    lan::Audience::View camera{head,motion.gaze(),0};
    sensor.gather(s,scene.world,scene.collision,slot,{},std::span(&camera,1));
    require(sensor.actor(enemy)==lan::Detail::exterior,"Active camera lost target");
    sensor.gather(s,scene.world,scene.collision,slot,{});
    require(sensor.actor(enemy)==lan::Detail::hidden,"Inactive camera still reporting");
    require(view.actor(enemy)==lan::Detail::hidden,"Enemy behind viewer disclosed");
    RangeState guest(nullptr,scene.world.casualty);
    guest.initialise(scene.world);
    auto apply=[&](const auto& words) {
        lan::Packet p(words.data(),int(4*words.size()));
        p.snapshot(guest,scene.world,slot,person);
        p.finish();
    };
    {
        // The same static eye and geometry must lose an exterior grant when
        // mist moves in. A different, closer camera still has its own view.
        auto facing=motion;
        facing.yaw+=infantry::pi;
        s.actors.relocate(host,facing,scene.world);
        lan::StaticRays cache;
        auto gather=[&](lan::Visibility policy,std::span<const lan::Audience::View> feeds={}) {
            sensor.gather(s,scene.world,scene.collision,slot,policy,feeds,nullptr,&cache);
            lan::Packet sent;
            sent.snapshot(s,scene.world,slot,person,&sensor);
            apply(sent.words);
            return sensor.actor(enemy);
        };
        require(gather({})==lan::Detail::exterior,"Clear eye lost target");
        require(guest.actors.motion(enemy).feet==remote.feet,"Clear feed missing on guest");
        auto config=assets();
        config.volume=data::compileVolume(library.catalog.records.at("core.layered_weather"));
        config.volume.coverage=0;
        config.volume.mistExtinction=.5f;
        config.volume.mistLevel=head.y;
        BindingScope scope(mission.resolve(0,&config));
        require(gather({})==lan::Detail::hidden,"Stationary rays bypassed mist");
        require(guest.actors.motion(enemy).feet==lan::Packet::absent,"Mist left stale guest position");
        require(gather({lan::Awareness::all})==lan::Detail::position,"Mist erased tracking permission");
        require(gather({},std::span(&camera,1))==lan::Detail::exterior,"Close feed inherited owner's fog");
        s.actors.relocate(host,motion,scene.world);
    }
    remote.feet=remote.feet-motion.gaze()*3;
    s.actors.relocate(enemy,remote,scene.world);
    require(capture()==hidden,"Hidden position changed snapshot");
    lan::Candidates common;
    common.prepare(s,scene.world);
    lan::Audience shared;
    shared.gather(s,scene.world,scene.collision,slot,{}, {},&common);
    require(shared.sameGrants(view),"Shared observations differ");
    view.gather(s,scene.world,scene.collision,slot,{lan::Awareness::friendly});
    require(view.actor(enemy)==lan::Detail::hidden,"Squad tracking exposed enemy");
    view.gather(s,scene.world,scene.collision,slot,{lan::Awareness::all,true});
    require(view.actor(enemy)==lan::Detail::position,"Full position mode failed");
    auto publicImage=[&] {
        lan::Packet p;
        p.snapshot(s,scene.world,slot,person,&view);
        return p.words;
    };
    auto known=publicImage();
    lan::StaticRays rays;
    for(int i=0;i<10;++i) {
        auto test=motion;
        test.yaw+=i*.57f;
        s.actors.relocate(host,test,scene.world);
        common.prepare(s,scene.world);
        shared.gather(s,scene.world,scene.collision,slot,{}, {},&common,&rays);
        lan::Audience direct;
        direct.gather(s,scene.world,scene.collision,slot,{});
        require(shared.sameGrants(direct),"Moving view mismatch");
    }
    s.actors.relocate(host,motion,scene.world);
    s.actors.actionPatient(enemy).vitals.blood=.4f;
    require(known==publicImage(),"Position disclosed blood");
    apply(known);
    require(guest.script.objective=="secret" && guest.actors.motion(enemy).feet==remote.feet,"Public state missing");
    apply(hidden);
    require(guest.script.objective.empty() && guest.actors.motion(enemy).feet==lan::Packet::absent,"Revocation retained position");
    auto stock=[&] {
        lan::Packet p;
        p.stock(s.inventory,host,&view);
        return p.words;
    };
    auto visible=stock();
    auto& mag=s.inventory.ammunition.front();
    require(view.items[mag.id]<2 && mag.count,"Private magazine fixture");
    mag.order[0]^=1;
    require(stock()==visible,"Other magazine disclosed");
    lan::Packet read(visible.data(),int(visible.size()*4));
    read.stock(guest.inventory,host);
    read.finish();
    require(guest.inventory.loaded()==s.inventory.loaded(s.inventory.first({Store::primary,host})) &&
            guest.inventory.rounds(mag.id)==0,"Stock replacement retained rounds");
    lan::ReplicaHistory tx,rx;
    lan::Packet encoded,image,decoded;
    image.words=known;
    require(!tx.encode(encoded,image),"Missing base sent delta");
    auto deliver=[&] {
        lan::Packet packet(encoded.words.data(),int(encoded.words.size()*4));
        return rx.decode(packet,decoded);
    };
    require(deliver() && decoded.words==known,"Bad literal");
    tx.remember(1,image); rx.remember(1,decoded); tx.acknowledge(1);
    image.words=known;
    image.words[0]++;
    encoded.words.clear();
    require(tx.encode(encoded,image) && encoded.words.size()==5,"One-word update was not sparse");
    tx.remember(2,image); // lose this sample
    image.words=known;
    image.words[0]+=2;
    encoded.words.clear();
    require(tx.encode(encoded,image) && deliver() && image.words==decoded.words,"Loss broke applied baseline");
    rx.clear();
    require(!deliver(),"Revoked baseline remained usable");
    for(int n=3;n<=18;++n) {image.words=known;tx.remember(n,image);}
    require(!tx.find(1),"Unbounded history");
    image.words=known;
    encoded.words.clear();
    require(!tx.encode(encoded,image) && deliver(),"Recovery image failed");
    // Aim at a wounded actor. A completed examination releases clinical
    // data while close. Looking away must immediately remove the grant.
    auto close=motion;
    close.feet=motion.feet+motion.gaze()*1.25f;
    s.actors.relocate(enemy,close,scene.world);
    auto& patient=s.actors.actionPatient(enemy);
    patient.add({infantry::Part::forearm,-1,{},{},0,.08f,.0001f});
    auto limited=capture();
    require(view.actor(enemy)==lan::Detail::inspect,"Close exam unavailable");
    patient.vitals.pain+=.2f;
    require(capture()==limited,"Diagnosis disclosed before examination");
    person.care.current.target.host=enemy;
    person.care.current.action=Action::examine;
    person.care.reportTicks=180;
    auto exam=capture();
    require(view.actor(enemy)==lan::Detail::exam && exam!=limited,"Completed examination withheld");
    apply(exam);
    require(guest.actors.actionPatient(enemy).vitals.pain==patient.vitals.pain,"Exam decode failed");
    s.actors.relocate(enemy,remote,scene.world);
    apply(capture());
    require(guest.actors.actionPatient(enemy).wounds.empty(),"Stale medical data retained");
    std::cout<<"PASS disclosure, hidden changes, private stock, applied delta loss and recovery\n";
}
