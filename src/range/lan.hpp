// The desktop host and dedicated process share this fixed-step authority.
// GNS owns connections. Mission data lists the only roster slots peers may claim.
#pragma once
#include "replication.hpp"
#include "delivery.hpp"
#include "prediction.hpp"
#include "content.hpp"
#include <steam/steamnetworkingsockets.h>
#include <steam/isteamnetworkingutils.h>

namespace top::range::lan {
// Compatibility check for authored records and code, not authentication.
inline unsigned fingerprint(const data::Library& library,const data::Mission& mission) {
    unsigned hash=2166136261u;
    auto add=[&](const std::string& s) {
        for(unsigned char c:s) hash=(hash^c)*16777619u;
        hash*=16777619u;
    };
    add("top-lan-5");
    add(mission.id);
    if(mission.paths.surveyRevision) add(std::to_string(mission.paths.surveyRevision));
    for(auto& [id,r]:library.catalog.records) {
        add(id);
        for(auto& [k,v]:r.values) {add(k); add(v);}
    }
    if(auto p=mission.script) {
        auto script=[&](std::string text) {
            // Git may check the same source out as CRLF on Windows.
            for(size_t pos=0;(pos=text.find("\r\n",pos))!=std::string::npos;) text.erase(pos,1);
            add(text);
        };
        script(p->source);
        for(auto& [k,v]:p->modules) {add(k); script(v);}
    }
    return hash;
}
class Session {
    struct Peer : Delivery {
        int slot{},age{};
        bool ready{};
        Input input{};
        std::deque<std::pair<int,Input>> queue{};
        int acknowledged{};
        uint64_t revision{};
        std::int64_t climateStep=-1;
        size_t events{};
        uint64_t epoch{};
        bool stalled{},initial=true;
    };
    std::map<HSteamNetConnection,Peer> peers;
    std::map<int,Participant> participants;
    Scratch<infantry::MotionOrder> orderScratch;
    std::vector<Vec> reports;
    void report(int owner,Vec point) {
        if(owner && reports.size()<256) reports.push_back(point);
        Packet event;
        int type=4;
        for(auto& [h,peer]:peers) if(peer.ready && peer.slot!=owner) {
            event.words.clear();
            event.fields(compatibility,tick,peer.slot,type,point);
            send(h,event,true);
        }
    }
    std::vector<int> slots;
    ISteamNetworkingSockets* net{};
    HSteamListenSocket listen{};
    HSteamNetConnection server{};
    unsigned compatibility;
    std::unique_ptr<Soil> rebuilding;
    std::deque<std::pair<int,Input>> unsent;
    Prediction forecast;
    int interval,smoothing;
    bool predict;
    bool connected{},lost{};
    int tick{},latest{},assigned{};
    // GNS dispatches synchronously inside RunCallbacks. Hold no world pointer
    // between dispatches. Stamp both listener and outbound connections at creation.
    inline static std::atomic_flag endpointBusy=ATOMIC_FLAG_INIT;
    inline static thread_local Session* dispatch{};
    SessionLifetime life;
    static void status(SteamNetConnectionStatusChangedCallback_t* event) {
        if(!dispatch || !dispatch->life.accepts(std::uint64_t(event->m_info.m_nUserData))) return;
        auto& self=*dispatch;
        if(self.listen ? event->m_info.m_hListenSocket!=self.listen : event->m_hConn!=self.server) return;
        auto h=event->m_hConn;
        switch(event->m_info.m_eState) {
        case k_ESteamNetworkingConnectionState_Connecting:
            if(self.listen) {
                if(self.peers.size()<self.slots.size() && self.net->AcceptConnection(h)==k_EResultOK)
                    self.peers.try_emplace(h);
                else self.net->CloseConnection(h,0,"No free slots",false);
            }
            break;
        case k_ESteamNetworkingConnectionState_Connected:
            if(h==self.server) self.connected=true;
            break;
        case k_ESteamNetworkingConnectionState_ClosedByPeer:
        case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
            if(h==self.server) self.lost=true;
            self.peers.erase(h);
            self.net->CloseConnection(h,0,nullptr,false);
            break;
        default: break;
        }
    }
    bool send(HSteamNetConnection h,const Packet& p,bool reliable) {
        return net->SendMessageToConnection(h,p.words.data(),uint32(p.words.size()*4),
            reliable?k_nSteamNetworkingSend_ReliableNoNagle:k_nSteamNetworkingSend_UnreliableNoDelay,nullptr)==k_EResultOK;
    }
    template<class F> void receive(HSteamNetConnection h,F process) {
        for(int i=0;i<16;++i) {
            SteamNetworkingMessage_t* msg{};
            if(net->ReceiveMessagesOnConnection(h,&msg,1)!=1) break;
            std::unique_ptr<SteamNetworkingMessage_t,void(*)(SteamNetworkingMessage_t*)> release(msg,[](auto* m){m->Release();});
            Packet p(msg->m_pData,msg->m_cbSize);
            unsigned hash{};
            p.field(hash);
            if(hash!=compatibility) throw Invalid{};
            process(p);
        }
    }
public:
    Session(const data::Library& library,const data::Mission& mission,const std::string& endpoint)
        : slots(mission.slots),compatibility(fingerprint(library,mission)),
          interval(mission.snapshotTicks),smoothing(mission.smoothingTicks),predict(mission.prediction) {
        if(slots.empty() || endpointBusy.test_and_set()) throw std::runtime_error("No available network roster");
        SteamDatagramErrMsg error{};
        if(!GameNetworkingSockets_Init(nullptr,error)) {
            endpointBusy.clear();
            throw std::runtime_error(error);
        }
        net=SteamNetworkingSockets();
        SteamNetworkingConfigValue_t opt[2];
        opt[1].SetInt64(k_ESteamNetworkingConfig_ConnectionUserData,int64_t(life.ticket()));
        opt[0].SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged,(void*)status);
        SteamNetworkingIPAddr ip;
        ip.Clear();
        if(endpoint=="host") {
            ip.m_port=27020;
            listen=net->CreateListenSocketIP(ip,2,opt);
        } else if(ip.ParseString(endpoint.c_str())) {
            if(!ip.m_port) ip.m_port=27020;
            server=net->ConnectByIPAddress(ip,2,opt);
        }
        if(!server && !listen) {
            GameNetworkingSockets_Kill();
            endpointBusy.clear();
            throw std::runtime_error("Cannot open LAN session. Check IP and UDP port 27020");
        }
    }
    Session(const Session&)=delete;
    ~Session() {
        life.retire();
        if(listen) net->CloseListenSocket(listen);
        if(server) net->CloseConnection(server,0,nullptr,false);
        GameNetworkingSockets_Kill();
        endpointBusy.clear();
    }
    template<class Play> void drainReports(Play play) {
        for(auto point:reports) play(point);
        reports.clear();
    }
    Vec cameraCorrection() const { return forecast.correction; }
    int slot() const { return assigned; }
    int time() const { return server?latest:tick; }
    bool step(const World& w,const Sight& geo,RangeState& state,Input local) {
        if(w.preview) throw std::logic_error("Network preview disabled");
        ++tick;
        BindingScope scope(w.definitions());
        {
            struct Dispatch {
                explicit Dispatch(Session* owner) {dispatch=owner;}
                ~Dispatch() {dispatch=nullptr;}
            } current(this);
            net->RunCallbacks();
        }
        if(server) {
            if(lost || tick-latestArrival>1000) throw std::runtime_error("Connection lost. Check server, free slots and matching packages");
            if(!connected) return true;
            // Preserve each accepted one-shot across short transport stalls.
            auto transmit=[&](int sequence,Input& input) {
                Packet out;
                out.fields(compatibility,sequence);
                out.intent(input);
                if(!send(server,out,true)) return false;
                if(assigned) forecast.advance(state,w,sequence,input,predict);
                return true;
            };
            for(int i=0;i<2 && !unsent.empty();++i) {
                if(!transmit(unsent.front().first,unsent.front().second)) break;
                unsent.pop_front();
            }
            if(!unsent.empty() || !transmit(tick,local)) {
                if(unsent.size()>=64) throw std::runtime_error("Input delivery stalled. Reconnect to resynchronise.");
                unsent.emplace_back(tick,local);
            }
            try {
                receive(server,[&](Packet& p) {
                    int sequence{},id{},type{};
                    p.fields(sequence,id,type);
                    if(std::find(slots.begin(),slots.end(),id)==slots.end() || (assigned && assigned!=id)) throw Invalid{};
                    auto host=state.actors.get(id).host;
                    if(type==4) {
                        Vec point{};
                        p.field(point);
                        if(reports.size()<256) reports.push_back(point);
                    } else if(type==5) {
                        p.conditions(state.soil.weather);
                    } else if(type==1) {
                        p.stock(state.inventory,host);
                        state.actors.refresh(state.inventory);
                    } else if(type==3) {
                        p.terrain(rebuilding ? *rebuilding : state.soil);
                    } else if(type==6) {
                        rebuilding=std::make_unique<Soil>();
                        rebuilding->start(state.soil.area);
                        rebuilding->revision=state.soil.revision+1;
                    } else if(type==7) {
                        if(!rebuilding) throw Invalid{};
                        rebuilding->weather=std::move(state.soil.weather);
                        rebuilding->restoreEpoch=state.soil.restoreEpoch+1;
                        state.soil=std::move(*rebuilding);
                        rebuilding.reset();
                    } else if(type==2) {
                        bool restart{};
                        p.field(restart);
                        if(restart) state.contacts.reset();
                        size_t cursor{};
                        p.effects(state,cursor);
                    } else if(type==0) {
                        if(sequence<=latest) return;
                        int ack{};
                        p.field(ack);
                        if(ack<0 || ack>tick) throw Invalid{};
                        auto predicted=state.player.feet+forecast.correction;
                        forecast.before(state);
                        Participant unused;
                        p.snapshot(state,w,id,unused);
                        forecast.reconcile(state,w,ack,smoothing,predicted,!assigned);
                        assigned=id;
                        latest=sequence;
                    } else throw Invalid{};
                    p.finish();
                    latestArrival=tick;
                });
                forecast.smooth(state,w);
            } catch(Invalid&) { throw std::runtime_error("Incompatible server snapshot"); }
            return true;
        }
        auto& orders=orderScratch.beginUse();
        for(auto& entry:participants) entry.second.connected=false;
        for(auto it=peers.begin();it!=peers.end();) {
            auto& [h,peer]=*it;
            if(peer.disconnected) {
                net->CloseConnection(h,0,"State resynchronisation repeatedly stalled",false);
                it=peers.erase(it);
                continue;
            }
            try {
                receive(h,[&](Packet& p) {
                    Input input;
                    int sequence{};
                    p.field(sequence);
                    p.intent(input);
                    p.finish();
                    if(!peer.ready) {
                        for(int id:slots) if(std::none_of(peers.begin(),peers.end(),[&](auto& item){return item.second.slot==id;})) {
                            peer.slot=id;
                            break;
                        }
                        if(!peer.slot) throw Invalid{};
                        peer.ready=true;
                        peer.events=state.contacts.total();
                        peer.epoch=state.contacts.epoch();
                        participants.try_emplace(peer.slot);
                    }
                    if(peer.queue.size()>=64 || sequence<=peer.acknowledged ||
                       (!peer.queue.empty() && sequence<=peer.queue.back().first)) throw Invalid{};
                    peer.queue.emplace_back(sequence,input);
                    peer.age=0;
                });
                if(++peer.age>500) throw Invalid{};
            } catch(Invalid&) {
                net->CloseConnection(h,0,"Content mismatch or timeout",false);
                it=peers.erase(it);
                continue;
            }
            if(peer.ready) {
                // Preserve discrete commands across coalesced network deliveries.
                if(!peer.queue.empty()) {
                    std::tie(peer.acknowledged,peer.input)=peer.queue.front();
                    peer.queue.pop_front();
                } else if(peer.age>25) peer.input={};
                auto& controller=participants.at(peer.slot);
                controller.connected=true;
                controller.intent=peer.input;
                auto movement=peer.input;
                auto& use=movement.use;
                if(use.action>=Action::dragPerson && use.action<=Action::refuseHelp) {
                    use.target.host=Packet::wearer(use.target.host,state.actors.get(peer.slot).host);
                    if(controller.care.active() || controller.work.active() || controller.weapon.loading) use={};
                } else if(use.action<Action::drive) {
                    // Treatment is handled once in the participant's perspective.
                    use={};
                }
                orders.push_back({state.actors.handle(peer.slot),movement});
                auto& held=peer.input;
                held.mx=held.my=held.stanceSteps=0;
                held.keys&=~jump;
                held.vReleased=false;
                held.use={};
                held.emergency=false;
                held.fire=held.reload=held.cancelWork=held.selectRifle=held.selectOptics=false;
                held.transfer={};
                auto& d=held.drive;
                d.ignition=d.range=d.lock=d.pressure=d.shift=d.parking=d.camera=false;
            }
            ++it;
        }
        // Return abandoned patients to the normal emergency lowering path.
        for(auto& [id,controller]:participants) if(!controller.connected) {
            int host=state.actors.get(id).host;
            if(auto pair=state.rescues.find(host); pair && pair->helper==host) {
                Input release;
                release.emergency=true;
                orders.push_back({state.actors.handle(id),release});
            }
        }
        local.keys&=~reset;
        local.toggleInfantry=local.toggleFreeze=false;
        auto before=state.soil.revision;
        int shots=state.weapon.shots;
        if(!state.tick(w,geo,local,orders)) return false;
        if(state.weapon.shots>shots) report(0,state.player.camera());
        if(!state.actors.frozen && !participants.empty()) {
            auto live=w;
            live.dynamic=state.objects;
            live.terrain.soil=&state.soil;
            live.truck=state.vehicles.enabled ? &state.vehicles.truck : nullptr;
            live.otherVehicles=state.vehicles.others;
            for(auto& [id,actions]:participants) {
                bool present=actions.connected;
                int fired=actions.weapon.shots;
                actions.act(state,live,geo,id,present?actions.intent:Input{},present);
                if(actions.weapon.shots>fired) report(id,state.actors.motion(state.actors.get(id).host).camera());
            }
        }
        if(before!=state.soil.revision) for(int tile:state.soil.published) {
            const auto& b=state.soil.changed.at(tile);
            if(b.revision<=before || b.x0==Soil::side || b.z0==Soil::side) continue;
            for(auto& entry:peers) if(entry.second.ready) {
                entry.second.dirty(tile,b,tick);
            }
        }
        if(tick%interval==0) for(auto& [h,peer]:peers) if(peer.ready) {
            auto message=[&](int type) {
                Packet packet;
                packet.fields(compatibility,tick,peer.slot,type);
                return packet;
            };
            peer.stalled=false;
            auto deliver=[&](const Packet& packet) {
                if(!peer.stalled) peer.stalled=!send(h,packet,true);
                return !peer.stalled;
            };
            if(peer.restart) {
                if(!deliver(message(6))) {peer.pressure(true,tick);continue;}
                peer.begin(tick);
                if(peer.disconnected) continue;
                peer.climateStep=-1;
                peer.revision=~state.inventory.revision;
                peer.events=state.contacts.total();
                peer.epoch=state.contacts.epoch();
            }
            auto& weather=state.soil.weather;
            if(weather.layout && peer.climateStep!=weather.step) {
                auto packet=message(5);
                packet.conditions(weather);
                if(deliver(packet)) peer.climateStep=weather.step;
            }
            if(peer.initial || peer.revision!=state.inventory.revision) {
                auto update=message(1);
                update.stock(state.inventory,state.actors.get(peer.slot).host);
                if(deliver(update)) peer.revision=state.inventory.revision;
            }
            // A reconnect must receive the authoritative magazine and ownership
            // before the first motion snapshot can enable input prediction.
            if(peer.stalled) {peer.pressure(true,tick);continue;}
            auto out=message(0);
            out.field(peer.acknowledged);
            out.snapshot(state,w,peer.slot,participants.at(peer.slot));
            if(peer.initial || peer.rebuilding || out.words.size()>3000) {
                if(deliver(out)) peer.initial=false;
            } else send(h,out,false);
            if(peer.epoch!=state.contacts.epoch() || peer.events<state.contacts.total()) {
                const bool resetStream=peer.epoch!=state.contacts.epoch();
                auto events=message(2);
                auto next=resetStream ? size_t{} : peer.events;
                bool restart=resetStream;
                events.field(restart);
                events.effects(state,next);
                if(deliver(events)) {peer.events=next;peer.epoch=state.contacts.epoch();}
            }
            // Fetch fresh data by key. No per-peer copy of the world's tile list.
            for(int i=0;i<2 && peer.cursor>=0 && !peer.stalled;++i) {
                auto tile=state.soil.tiles.lower_bound(peer.cursor);
                if(tile==state.soil.tiles.end()) {peer.cursor=-1;break;}
                auto patch=message(3);
                patch.terrain(state.soil,tile->first,{0,0,Soil::side-1,Soil::side-1},true);
                if(deliver(patch)) peer.cursor=tile->first+1;
            }
            for(int i=0;i<4 && !peer.patches.empty() && !peer.stalled;++i) {
                auto it=peer.patches.begin();
                auto patch=message(3);
                patch.terrain(state.soil,it->first,it->second);
                if(deliver(patch)) peer.patches.erase(it);
            }
            if(peer.rebuilding && peer.cursor<0 && peer.patches.empty() && deliver(message(7)))
                peer.rebuilding=false;
            peer.pressure(peer.stalled,tick);
        }
        return true;
    }
private:
    int latestArrival{};
};
}
