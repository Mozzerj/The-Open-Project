// The desktop host and dedicated process share this fixed-step authority.
// GNS owns connections. Mission data lists the only roster slots peers may claim.
#pragma once
#include "replica_history.hpp"
#include "../engine/network/admission.hpp"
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
    add("top-lan-17");
    add("ray-spring-1");
    add(mission.id);
    if(mission.simulation)add("simulation1-"+std::to_string(mission.simulation->fingerprint));
    if(mission.paths.surveyRevision) add(std::to_string(mission.paths.surveyRevision));
    add(std::to_string(library.networkProfile?*library.networkProfile:library.catalog.profileHash()));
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
        Peer() = default;
        int slot{},age{};
        bool ready{};
        Input input{};
        std::deque<std::pair<int,Input>> queue{};
        int acknowledged{},shots{};
        int wants{},deadline{};
        std::uint64_t requestedGeneration{};
        uint64_t revision{},stockVersion{};
        Audience view;
        StaticRays rays;
        ReplicaHistory history;
        Packet stock;
        int permissions{};
        bool receipt{},granted{};
        int zoneX{},zoneZ{};
        bool located{},nearPass=true;
        bool terrain(const Soil& soil,int tile,int radius=5) const {
            if(!located) return false;
            auto lo=soil.position(tile,0),hi=soil.position(tile,Soil::side*Soil::side-1);
            return lo.x<(zoneX+radius+1)*32 && hi.x>=(zoneX-radius)*32 && lo.z<(zoneZ+radius+1)*32 && hi.z>=(zoneZ-radius)*32;
        }
        std::int64_t climateStep=-1;
        size_t events{};
        uint64_t epoch{};
        bool stalled{},initial=true;
    };
    std::map<HSteamNetConnection,Peer> peers;
    Visibility visibility;
    Candidates candidates;
    Audience currentView;
    ReplicaHistory received;
    Packet image,stockScratch;
    int applied{},permissions{},lastReceipt{},rebasedHost{};
    bool localReady{};
    int streakSequence{},streakUntil{};
    std::vector<Streak> observed;
    static constexpr int streakLimit=32; // One short, unreliable observation packet.

    struct Receipt {int sequence; Result result;};
    std::deque<Receipt> receipts;
    std::vector<int> revoked,holding;
    std::uint64_t nextGrant{};
    bool allowHandover{},checkOffers{};
    int expectedSlot{};
    // The host can explicitly release a lost profile's claim. Fresh callers
    // cannot do this on the wire or evict a connected operator.
    std::map<int,Claim> claims;
    ControlPolicy policy;
    ReturnProfile profile;
    ReturnKey proof{};
    bool hello{};
    std::uint64_t generation{};
    void revoke(Peer& peer) {
        if(!peer.ready) return;
        auto& claim=claims.at(peer.slot);
        claim.drop(monotonicMs(),policy);
        revoked.push_back(peer.slot);
        holding.push_back(peer.slot);
        peer.ready=false;
    }
    Scratch<infantry::MotionOrder> orderScratch;
    std::vector<Vec> reports;
    void report(RangeState& state,int owner,Vec point) {
        if(owner && reports.size()<256) reports.push_back(point);
        Packet event;
        int type=4;
        for(auto& [h,peer]:peers) if(peer.ready && peer.slot!=owner) {
            event.words.clear();
            auto eye=state.actors.motion(state.actors.get(peer.slot).host).camera();
            auto offset=point-eye;
            float distance=infantry::length(offset);
            if(distance>800 || distance<.01f) continue;
            // Send an audible bearing and distance band, never source identity.
            auto ray=offset*(1/distance);
            Vec cue=eye+Vec{std::round(ray.x*8),std::round(ray.y*8),std::round(ray.z*8)}*
                        (std::max(1.f,std::round(distance/10))*1.25f);
            event.fields(compatibility,tick,peer.slot,type,claims.at(peer.slot).generation,cue);
            send(h,event,false,1);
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
    std::string reason;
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
                const int priority[]={0,1,1};
                const uint16 weights[]={1,4,1};
                if(self.peers.size()<self.slots.size() && self.net->AcceptConnection(h)==k_EResultOK &&
                   self.net->ConfigureConnectionLanes(h,3,priority,weights)==k_EResultOK)
                    self.peers.try_emplace(h);
                else self.net->CloseConnection(h,0,"No free slots",false);
            }
            break;
        case k_ESteamNetworkingConnectionState_Connected:
            if(h==self.server) self.connected=true;
            break;
        case k_ESteamNetworkingConnectionState_ClosedByPeer:
        case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
            if(h==self.server) {self.lost=true; self.reason=event->m_info.m_szEndDebug;}
            if(auto it=self.peers.find(h);it!=self.peers.end()) {self.revoke(it->second); self.peers.erase(it);}
            self.net->CloseConnection(h,0,nullptr,false);
            break;
        default: break;
        }
    }
    bool send(HSteamNetConnection h,const Packet& p,bool reliable,uint16 lane=0) {
        if(lane) {
            auto length=int(p.words.size()*4);
            auto* msg=SteamNetworkingUtils()->AllocateMessage(length);
            if(!msg) return false;
            std::memcpy(msg->m_pData,p.words.data(),length);
            msg->m_conn=h;
            msg->m_idxLane=lane;
            msg->m_nFlags=reliable?k_nSteamNetworkingSend_ReliableNoNagle:k_nSteamNetworkingSend_UnreliableNoDelay;
            int64 outcome{};
            net->SendMessages(1,&msg,&outcome);
            return outcome>0;
        }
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
    bool grant(HSteamNetConnection h,Peer& peer) {
        auto& claim=claims.at(peer.slot);
        claim.generation=++nextGrant;
        Packet packet;
        int type=8;
        packet.fields(compatibility,tick,peer.slot,type,claim.generation);
        for(auto word:claim.key) packet.field(word);
        return send(h,packet,true);
    }
    // Resolve reciprocal, generation-bound consent after committing this tick.
    // Rebind the two connections, leaving the actual characters in their seats.
    void handovers(RangeState& state) {
        checkOffers=false;
        for(auto& [h,a]:peers) {
            if(!a.ready || !a.wants || tick>=a.deadline || a.disconnected) continue;
            for(auto& [g,b]:peers) {
                if(!b.ready || b.slot!=a.wants || b.wants!=a.slot || tick>=b.deadline || b.disconnected) continue;
                if(a.requestedGeneration!=claims.at(b.slot).generation ||
                   b.requestedGeneration!=claims.at(a.slot).generation) continue;
                auto eligible=[&](int id) {
                    auto host=state.actors.get(id).host;
                    auto* p=state.actors.patient(host);
                    return p && p->vitals.awake() && !state.rescues.find(host) &&
                        !state.actors.motion(host).gripping() && state.actors.motion(host).boarding.portal<0;
                };
                if(!eligible(a.slot) || !eligible(b.slot)) break;
                auto rebind=[&](HSteamNetConnection c,Peer& peer,int id) {
                    auto& actor=state.participants.at(id);
                    actor.interrupt();
                    actor.intent={};
                    auto& claim=claims.at(id);
                    claim.key=freshKey();
                    claim.last=0;
                    peer=Peer{};
                    peer.slot=id;
                    peer.shots=actor.weapon.shots;
                    peer.ready=true;
                    peer.events=state.contacts.total();
                    peer.epoch=state.contacts.epoch();
                    if(!grant(c,peer)) peer.disconnected=true;
                };
                int from=a.slot,to=b.slot;
                rebind(h,a,to);
                rebind(g,b,from);
                break;
            }
        }
    }
public:
    Session(const data::Library& library,const data::Mission& mission,const std::string& endpoint)
        : visibility(mission.visibility),allowHandover(mission.allowHandover),policy(mission.control),slots(mission.slots),compatibility(fingerprint(library,mission)),
          interval(mission.snapshotTicks),smoothing(mission.smoothingTicks),predict(mission.prediction) {
        if(endpoint!="host") proof=profile.open(endpoint,compatibility);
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
    bool releaseReservation(int id) {
        auto it=claims.find(id);
        if(!listen || it==claims.end() || it->second.occupied) return false;
        it->second.expires=0;
        it->second.key={};
        return true;
    }
    // Client controller API. Zero withdraws an outstanding offer.
    bool requestCharacter(int id) {
        if(!server || !assigned || !allowHandover || id==assigned ||
           (id && std::find(slots.begin(),slots.end(),id)==slots.end())) return false;
        Packet packet;
        int offer=0;
        packet.fields(compatibility,generation,offer,id);
        return send(server,packet,true);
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
    template<class F> void drainReceipts(F receiveResult) {
        for(auto& item:receipts) receiveResult(item.sequence,item.result);
        receipts.clear();
    }
    // Queried by the diagnostic client only. Normal play does no stats polling.
    bool transportStats(SteamNetConnectionRealTimeStatus_t& status) const {
        return server && net->GetConnectionRealTimeStatus(server,&status,0,nullptr)==k_EResultOK;
    }
    std::span<const Streak> streaks() const {
        if(!assigned || tick>streakUntil || streakSequence<permissions) return {};
        return observed;
    }
    bool waiting() const { return server && !assigned; }
    int slot() const { return assigned; }
    int time() const { return server?latest:tick; }
    bool step(const World& w,const Sight& geo,RangeState& state,Input local,bool pauseEmpty=false) {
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
            if(lost || tick-latestArrival>1000) throw std::runtime_error("Connection lost. "+(reason.empty() ? std::string("Check server and matching packages") : reason));
            if(!connected) return true;
            if(!hello) {
                Packet greeting;
                greeting.fields(compatibility);
                for(auto& word:proof) greeting.field(word);
                hello=send(server,greeting,true);
            }
            if(state.player.aboard()) if(auto truck=state.vehicles.find(state.player.vehicleHost))
                local.driveGeneration=truck->driving.generation;
            // Preserve each accepted one-shot across short transport stalls.
            auto transmit=[&](int sequence,Input& input) {
                Packet out;
                out.fields(compatibility,generation,sequence,applied);
                out.intent(input);
                if(!send(server,out,true)) return false;
                if(assigned) forecast.advance(state,w,sequence,input,predict);
                return true;
            };
            if(assigned) for(int i=0;i<2 && !unsent.empty();++i) {
                if(!transmit(unsent.front().first,unsent.front().second)) break;
                unsent.pop_front();
            }
            if(assigned && (!unsent.empty() || !transmit(tick,local))) {
                if(unsent.size()>=64) throw std::runtime_error("Input delivery stalled. Reconnect to resynchronise.");
                unsent.emplace_back(tick,local);
            }
            try {
                receive(server,[&](Packet& p) {
                    int sequence{},id{},type{};
                    p.fields(sequence,id,type);
                    if(std::find(slots.begin(),slots.end(),id)==slots.end()) throw Invalid{};
                    if(type!=8 && expectedSlot!=id) return; // delayed snapshot for the previous actor
                    auto host=state.actors.get(id).host;
                    if(type!=8) {
                        uint64_t grant{};
                        p.field(grant);
                        if(grant!=generation) return;
                    }
                    if(type==8) {
                        auto previous=generation;
                        p.field(generation);
                        if(generation<=previous) throw Invalid{};
                        expectedSlot=id;
                        received.clear();
                        observed.clear(); streakSequence=streakUntil=0;
                        permissions=applied=lastReceipt=0;
                        receipts.clear();
                        reports.clear();
                        state.contacts.reset();
                        state.script.objective.clear();
                        forecast.bodies.clear(); forecast.cars.clear(); forecast.previous.clear();
                        forecast.level.reset();
                        Packet ready;
                        int confirm=-1;
                        ready.fields(compatibility,generation,confirm);
                        if(!send(server,ready,true)) throw Invalid{};
                        assigned=0;
                        localReady=false;
                        forecast.pending.clear();
                        forecast.remaining=0;
                        forecast.correction={};
                        rebuilding.reset();
                        unsent.clear();
                        for(auto& word:proof) p.field(word);
                        p.finish();
                        profile.save(proof);
                    } else if(type==4) {
                        Vec point{};
                        p.field(point);
                        if(sequence+30>=latest && sequence>=permissions && reports.size()<256) reports.push_back(point);
                    } else if(type==5) {
                        p.field(state.soil.environmentTicks);
                        if(state.soil.environmentTicks<0 || state.soil.environmentTicks>36600LL*8640000) throw Invalid{};
                        p.conditions(state.soil.weather);
                    } else if(type==9) {
                        Receipt outcome{};
                        p.field(outcome.sequence);
                        p.enumeration(outcome.result,Result::blocked);
                        if(outcome.sequence<=lastReceipt || outcome.sequence>tick) throw Invalid{};
                        lastReceipt=outcome.sequence;
                        if(receipts.size()==64) receipts.pop_front();
                        receipts.push_back(outcome);
                    } else if(type==1) {
                        p.field(state.inventory.revision);
                        if(rebasedHost) state.inventory.rebaseSnapshot(rebasedHost);
                        p.stock(state.inventory,host);
                        rebasedHost=host;
                        state.actors.refresh(state.inventory);
                    } else if(type==3) {
                        p.terrain(rebuilding ? *rebuilding : state.soil);
                    } else if(type==6) {
                        rebuilding=std::make_unique<Soil>();
                        rebuilding->start(state.soil.area);
                        rebuilding->revision=state.soil.revision+1;
                        forecast.pending.clear();
                    } else if(type==7) {
                        if(!rebuilding) throw Invalid{};
                        rebuilding->environmentTicks=state.soil.environmentTicks;
                        rebuilding->weather=std::move(state.soil.weather);
                        rebuilding->restoreEpoch=state.soil.restoreEpoch+1;
                        state.soil=std::move(*rebuilding);
                        rebuilding.reset();
                        forecast.pending.clear();
                        forecast.remaining=0;
                        forecast.correction={};
                        localReady=true;
                        if(applied) assigned=id;
                    } else if(type==2) {
                        Impact impact;
                        p.fields(impact.point,impact.born,impact.normal);
                        p.enumeration(impact.surface,Surface::timber);
                        p.contactFace(impact.face);
                        if(sequence+30>=latest && sequence>=permissions) state.contacts.append(impact);
                    } else if(type==10) {
                        if(sequence<=streakSequence || sequence<permissions || sequence+interval<latest) return;
                        int count{};
                        p.field(count);
                        if(count<0 || count>streakLimit) throw Invalid{};
                        observed.resize(count);
                        for(auto& s:observed) {
                            p.fields(s.tip,s.segment,s.profile,s.fade);
                            if(s.profile>assets().emitters.ammunition.size() || s.fade<0 || s.fade>1 ||
                               infantry::length(s.segment)>151) throw Invalid{};
                        }
                        streakSequence=sequence;
                        streakUntil=tick+interval-1;
                    } else if(type==0) {
                        if(!generation || sequence<=latest) return;
                        int ack{},grant{};
                        uint64_t required{};
                        bool renew{};
                        p.fields(ack,grant,required,renew);
                        if(required!=state.inventory.revision || grant<permissions || (grant>permissions && !renew)) return;
                        if(renew) {
                            received.clear();
                            permissions=grant;
                        }
                        if(!received.decode(p,image)) {applied=0;return;}
                        if(ack<0 || ack>tick) throw Invalid{};
                        auto predicted=state.player.feet+forecast.correction;
                        const int vehicle=state.player.vehicleHost;
                        const auto* old=state.vehicles.find(vehicle);
                        const auto previousGroup=old ? old->driving : ControlGroup{};
                        forecast.before(state);
                        Participant unused;
                        image.snapshot(state,w,id,unused);
                        image.finish();
                        received.remember(sequence,image);
                        applied=sequence;
                        auto* current=state.vehicles.find(state.player.vehicleHost);
                        const bool changed=vehicle!=state.player.vehicleHost ||
                            (current && current->driving!=previousGroup) || !state.health.vitals.awake();
                        if(changed) forecast.pending.clear();
                        forecast.reconcile(state,w,ack,smoothing,predicted,!assigned || changed);
                        if(localReady) assigned=id;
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
        auto& participants=state.participants;
        for(auto it=peers.begin();it!=peers.end();) {
            auto& [h,peer]=*it;
            if(peer.disconnected) {
                net->CloseConnection(h,0,"State resynchronisation repeatedly stalled",false);
                revoke(peer);
                it=peers.erase(it);
                continue;
            }
            try {
                receive(h,[&](Packet& p) {
                    if(!peer.ready) {
                        ReturnKey presented{};
                        for(auto& word:presented) p.field(word);
                        p.finish();
                        auto now=monotonicMs();
                        auto eligible=[&](int id) {
                            auto* patient=state.actors.patient(state.actors.get(id).host);
                            return patient && patient->vitals.life!=infantry::Life::dead;
                        };
                        // A credential can only reclaim its own slot. A fresh
                        // client never inherits an unexpired reservation.
                        if(presented!=ReturnKey{}) for(auto& [id,c]:claims) {
                            if(c.key!=presented) continue;
                            if(c.occupied || !eligible(id)) throw Invalid{};
                            if(c.reserved(now)) peer.slot=id;
                            break;
                        }
                        if(!peer.slot) for(int id:slots) {
                            auto& c=claims[id];
                            if(!c.occupied && !c.reserved(now) && eligible(id)) {peer.slot=id;break;}
                        }
                        if(!peer.slot) throw Invalid{};
                        auto& claim=claims.at(peer.slot);
                        if(!claim.assign(presented,freshKey(),now,policy)) throw Invalid{};
                        peer.ready=true;
                        peer.events=state.contacts.total();
                        peer.epoch=state.contacts.epoch();
                        std::erase(holding,peer.slot);
                        std::erase(revoked,peer.slot);
                        auto& actor=participants.try_emplace(peer.slot).first->second;
                        // An AI may have progressed during the absence. The
                        // fixed-step boundary preserves each finished commit.
                        actor.interrupt();
                        actor.intent={};
                        actor.connected=true;
                        peer.shots=actor.weapon.shots;
                        if(!grant(h,peer)) throw Invalid{};
                        return;
                    }
                    Input input;
                    int sequence{};
                    std::uint64_t lease{};
                    p.fields(lease,sequence);
                    if(sequence==-1) {
                        p.finish();
                        if(lease==claims.at(peer.slot).generation) peer.granted=true;
                        return;
                    }
                    if(!sequence) {
                        int target{};
                        p.field(target);
                        p.finish();
                        if(!allowHandover || lease!=claims.at(peer.slot).generation || target==peer.slot) return;
                        auto it=claims.find(target);
                        peer.wants=it!=claims.end() && it->second.occupied ? target : 0;
                        peer.requestedGeneration=peer.wants ? it->second.generation : 0;
                        peer.deadline=tick+1000;
                        checkOffers=true;
                        return;
                    }
                    int baseline{};
                    p.field(baseline);
                    p.intent(input);
                    p.finish();
                    if(!claims.at(peer.slot).accept(lease,sequence)) return;
                    peer.history.acknowledge(baseline);
                    if(!peer.queue.empty() && !input.discrete() && !peer.queue.back().second.discrete() &&
                       !input.mx && !input.my && !input.stanceSteps && !input.fine &&
                       !peer.queue.back().second.mx && !peer.queue.back().second.my &&
                       !peer.queue.back().second.stanceSteps && !peer.queue.back().second.fine)
                        peer.queue.pop_back();
                    if(peer.queue.size()>=64) throw Invalid{};
                    peer.queue.emplace_back(sequence,input);
                    peer.age=0;
                });
                if(++peer.age>500) throw Invalid{};
            } catch(Invalid&) {
                net->CloseConnection(h,0,peer.ready ? "Invalid command or timeout" : "No eligible slot or incompatible protocol 15 / content",false);
                revoke(peer);
                it=peers.erase(it);
                continue;
            }
            if(peer.ready) {
                // Preserve discrete commands across coalesced network deliveries.
                if(!peer.queue.empty()) {
                    std::tie(peer.acknowledged,peer.input)=peer.queue.front();
                    peer.queue.pop_front();
                    peer.receipt=peer.input.discrete();
                    // Convert recipient revisions only after validating the command
                    // against the last delivered view. Gameplay rechecks physical access.
                    auto translate=[&](uint64_t& r) {
                        if(r) r=r==peer.stockVersion ? peer.revision : UINT64_MAX;
                    };
                    translate(peer.input.transfer.expected);
                    translate(peer.input.use.revision);
                } else if(peer.age>25) peer.input={};
                auto& controller=participants.at(peer.slot);
                controller.connected=true;
                auto movement=peer.input;
                Participant::perspective(movement,state.actors.get(peer.slot).host);
                if((controller.care.active() || controller.work.active() || controller.weapon.loading)
                   && movement.use.action>=Action::dragPerson) movement.use={};
                auto target=state.actors.handle(peer.slot);
                if(state.actors.admit({target,state.actors.view().revision},movement,true)==Admission::accepted)
                    orders.push_back({target,movement});
                peer.input.consumeEdges();
            }
            ++it;
        }
        // Revocation is processed once, even while roster movement is frozen.
        for(int id:revoked) {
            auto& actor=participants.at(id);
            int worker=state.actors.get(id).host;
            for(size_t i=0;i<state.vehicles.size();++i) {
                auto& service=state.vehicles.at(i).service;
                if(service.line.porter==worker) service.line={};
                if(service.job.actor==worker) service.job.actor=0;
            }
            actor.connected=false;
            actor.intent={};
            actor.interrupt();
        }
        auto now=holding.empty() ? 0 : monotonicMs();
        std::erase_if(holding,[&](int id){return !claims.at(id).held(now);});
        for(int id:holding) {
            int host=state.actors.get(id).host;
            Input hold;
            hold.cancelWork=state.actors.motion(host).gripping();
            if(auto pair=state.rescues.find(host); pair && pair->helper==host) hold.emergency=true;
            if(state.actors.motion(host).boarding.portal>=0) hold.emergency=true;
            orders.push_back({state.actors.handle(id),hold});
        }
        for(int id:revoked) {
            if(std::find(holding.begin(),holding.end(),id)!=holding.end()) continue;
            int host=state.actors.get(id).host;
            if(state.rescues.find(host) || state.actors.motion(host).boarding.portal>=0 || state.actors.motion(host).gripping()) {
                Input release;
                release.emergency=release.cancelWork=true;
                orders.push_back({state.actors.handle(id),release});
            }
        }
        bool disconnect=!revoked.empty();
        revoked.clear();
        local.keys&=~reset;
        local.toggleInfantry=local.toggleFreeze=false;
        // Transport continues accepting connections while an empty dedicated
        // campaign is paused. Drain disconnect actions before sleeping.
        if(pauseEmpty && !disconnect && std::none_of(peers.begin(),peers.end(),[](auto& p){return p.second.ready;})) return true;
        auto before=state.soil.revision;
        int shots=state.weapon.shots;
        if(!state.tick(w,geo,local,orders)) return false;
        if(state.weapon.shots>shots) report(state,0,state.player.camera());
        for(auto& [h,peer]:peers) if(peer.ready) {
            auto count=participants.at(peer.slot).weapon.shots;
            if(count>peer.shots) report(state,peer.slot,state.actors.motion(state.actors.get(peer.slot).host).camera());
            peer.shots=count;
            if(peer.receipt) {
                Packet receipt;
                int kind=9;
                receipt.fields(compatibility,tick,peer.slot,kind,claims.at(peer.slot).generation,peer.acknowledged);
                auto result=participants.at(peer.slot).result;
                receipt.enumeration(result,Result::blocked);
                if(!send(h,receipt,true)) peer.disconnected=true;
                peer.receipt=false;
            }
        }
        if(checkOffers) handovers(state);
        if(before!=state.soil.revision) for(int tile:state.soil.published) {
            const auto& b=state.soil.changed.at(tile);
            if(b.revision<=before || b.x0==Soil::side || b.z0==Soil::side) continue;
            for(auto& entry:peers) if(entry.second.ready && entry.second.terrain(state.soil,tile)) {
                entry.second.dirty(tile,b,tick);
            }
        }
        if(tick%interval || peers.empty()) return true;
        candidates.prepare(state,w);
        for(auto& [h,peer]:peers) if(peer.ready && peer.granted) {
            auto message=[&](int type) {
                Packet packet;
                packet.fields(compatibility,tick,peer.slot,type,claims.at(peer.slot).generation);
                return packet;
            };
            peer.stalled=false;
            auto deliver=[&](const Packet& packet) {
                if(!peer.stalled) peer.stalled=!send(h,packet,true);
                return !peer.stalled;
            };
            auto pos=state.actors.motion(state.actors.get(peer.slot).host).feet;
            int x=int(std::floor(pos.x/32)),z=int(std::floor(pos.z/32));
            auto background=[&](const Packet& packet) {
                if(!peer.stalled) peer.stalled=!send(h,packet,true,2);
                return !peer.stalled;
            };
            if(!peer.located || (!peer.rebuilding && (x!=peer.zoneX || z!=peer.zoneZ))) {
                if(!background(message(6))) {peer.pressure(true,tick);continue;}
                peer.rebuilding=true;
                peer.nearPass=true;
                peer.patches.clear();
                peer.zoneX=x; peer.zoneZ=z; peer.located=true;
                peer.cursor=0;
            }
            if(peer.restart) {
                if(!background(message(6))) {peer.pressure(true,tick);continue;}
                peer.begin(tick);
                peer.nearPass=true;
                if(peer.disconnected) continue;
                peer.climateStep=-1;
                peer.revision=~state.inventory.revision;
                peer.events=state.contacts.total();
                peer.epoch=state.contacts.epoch();
            }
            auto& weather=state.soil.weather;
            if(weather.layout && peer.climateStep!=weather.step) {
                auto packet=message(5);
                packet.field(state.soil.environmentTicks);
                packet.conditions(weather);
                if(deliver(packet)) peer.climateStep=weather.step;
            }
            currentView.gather(state,w,geo,peer.slot,visibility,{},&candidates,&peer.rays,peer.input.observing);
            bool renew=peer.initial || !currentView.sameGrants(peer.view);
            if(renew || peer.revision!=state.inventory.revision) {
                stockScratch.words.clear();
                stockScratch.stock(state.inventory,currentView.host,&currentView);
                if(peer.initial || peer.stock.words!=stockScratch.words) {
                    auto update=message(1);
                    auto version=peer.stockVersion+1;
                    update.field(version);
                    update.words.insert(update.words.end(),stockScratch.words.begin(),stockScratch.words.end());
                    if(!deliver(update)) {peer.pressure(true,tick);continue;}
                    peer.stockVersion=version;
                    peer.stock.words.swap(stockScratch.words);
                }
                peer.revision=state.inventory.revision;
            }
            if(peer.stalled) {peer.pressure(true,tick);continue;}
            if(renew) {
                peer.history.clear();
                peer.permissions=tick;
            }
            image.words.clear();
            image.snapshot(state,w,peer.slot,participants.at(peer.slot),&currentView,peer.stockVersion);
            auto out=message(0);
            out.fields(peer.acknowledged,peer.permissions,peer.stockVersion,renew);
            bool delta=peer.history.encode(out,image);
            bool reliable=renew || !delta || out.words.size()>300;
            bool published=reliable?deliver(out):send(h,out,false,1);
            if(published) {
                peer.history.remember(tick,image);
                peer.initial=false;
                std::swap(currentView,peer.view);
            } else if(renew) peer.initial=true;
            // Effects are expiring observations. The global hit ID, ordinal
            // and projectile velocity never enter a guest packet.
            auto& log=state.contacts;
            if(peer.epoch!=log.epoch()) { peer.events=0; peer.epoch=log.epoch(); }
            auto host=state.actors.get(peer.slot).host;
            auto eyes=state.actors.motion(host);
            auto camera=eyes;
            if(eyes.seated) if(auto car=state.vehicles.find(eyes.vehicleHost))
                stationView(camera,eyes,car,host,peer.input.observing,geo);
            const bool awake=state.actors.actionPatient(host).vitals.awake();
            Queries ray{w,geo,{},state.objects,state.vehicles.enabled?&state.vehicles.truck:nullptr,&state.soil,state.vehicles.others};
            auto clear=[&](Vec point) {
                Vec d=point-camera.camera();
                float distance=infantry::length(d);
                return awake && state.contacts.air.transmission(camera.camera(),point,assets().emitters.air.visible)>=assets().emitters.air.cutoff && distance>=.01f && infantry::dot(d,camera.gaze())>=0 &&
                    ray.trace(camera.camera(),d*(1/distance),distance-.01f).distance<0;
            };
            // Send visible luminous endpoints only. No shooter, flight ID,
            // future path, weapon state or seed from the global event log.
            if(awake) {
                Packet trails;
                int count=0;
                size_t countIndex=0;
                auto observe=[&](Streak s) {
                    if(count>=streakLimit || !clear(s.tip) || !clear(s.tip-s.segment) ||
                       !clear(s.tip-s.segment*.5f)) return;
                    if(!count) { trails=message(10); countIndex=trails.words.size(); trails.field(count); }
                    trails.fields(s.tip,s.segment,s.profile,s.fade);
                    ++count;
                };
                state.flight.streaks(observe);
                for(auto& [id,actor]:participants) actor.flight.streaks(observe);
                if(count) {
                    trails.words[countIndex]=unsigned(count);
                    send(h,trails,false,1);
                }
            }
            peer.events=std::max<size_t>(peer.events,log.total()-std::min<size_t>(log.entries.size(),32));
            for(;peer.events<log.total();++peer.events) {
                auto& hit=log.entries[peer.events-log.first];
                if(!clear(hit.point)) continue;
                auto effect=message(2);
                effect.fields(hit.point,hit.born,hit.normal);
                effect.enumeration(hit.surface,Surface::timber);
                auto face=hit.face;
                // Do not expose an object identity through a position-only grant.
                auto granted=[&](const Audience& view) {
                    auto& levels=face.host<0?view.objects:view.cars;
                    auto index=face.host<0?unsigned(-(face.host+1)):unsigned(face.host-Truck::id);
                    return index<levels.size() && levels[index]>=Detail::exterior;
                };
                if(face.host && (!published || !granted(peer.view))) face.host=0;
                effect.contactFace(face);
                send(h,effect,false,1);
            }
            // Load collision around the recipient first. The second sweep
            // streams the outer region without holding up first control.
            int scanned=0;
            for(int sent=0;sent<2 && scanned++<512 && peer.cursor>=0 && !peer.stalled;) {
                auto tile=state.soil.tiles.lower_bound(peer.cursor);
                if(tile==state.soil.tiles.end()) {peer.cursor=-1;break;}
                auto key=tile->first;
                if(!peer.terrain(state.soil,key) || peer.terrain(state.soil,key,1)!=peer.nearPass) {
                    peer.cursor=key+1;
                    continue;
                }
                auto patch=message(3);
                patch.terrain(state.soil,key,{0,0,Soil::side-1,Soil::side-1},true);
                if(background(patch)) {peer.cursor=key+1;++sent;}
            }
            for(int i=0;i<4 && !peer.patches.empty() && !peer.stalled;++i) {
                auto it=peer.patches.begin();
                auto patch=message(3);
                patch.terrain(state.soil,it->first,it->second);
                if(background(patch)) peer.patches.erase(it);
            }
            if(peer.rebuilding && peer.cursor<0 && peer.patches.empty() && background(message(7))) {
                peer.rebuilding=false;
                peer.nearPass=false;
                peer.cursor=0;
            }
            peer.pressure(peer.stalled,tick);
        }
        return true;
    }
private:
    int latestArrival{};
};
}
