// The desktop host and dedicated process share this fixed-step authority.
// GNS owns connections. Mission data lists the only roster slots peers may claim.
#pragma once
#include "replication.hpp"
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
    add("top-lan-1");
    add(mission.id);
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
    struct Peer {
        int slot{},age{};
        bool ready{};
        Input input{};
    };
    std::map<HSteamNetConnection,Peer> peers;
    std::vector<int> slots;
    ISteamNetworkingSockets* net{};
    HSteamListenSocket listen{};
    HSteamNetConnection server{};
    unsigned compatibility;
    bool connected{},lost{};
    int tick{},latest{},assigned{};
    inline static Session* active{};
    static void status(SteamNetConnectionStatusChangedCallback_t* event) {
        auto& self=*active;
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
    void send(HSteamNetConnection h,const Packet& p,bool reliable) {
        net->SendMessageToConnection(h,p.words.data(),uint32(p.words.size()*4),
            reliable?k_nSteamNetworkingSend_ReliableNoNagle:k_nSteamNetworkingSend_UnreliableNoDelay,nullptr);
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
        : slots(mission.slots),compatibility(fingerprint(library,mission)) {
        if(active || slots.empty()) throw std::runtime_error("No available network roster");
        SteamDatagramErrMsg error{};
        if(!GameNetworkingSockets_Init(nullptr,error)) throw std::runtime_error(error);
        active=this;
        net=SteamNetworkingSockets();
        SteamNetworkingConfigValue_t opt;
        opt.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged,(void*)status);
        SteamNetworkingIPAddr ip;
        ip.Clear();
        if(endpoint=="host") {
            ip.m_port=27020;
            listen=net->CreateListenSocketIP(ip,1,&opt);
        } else if(ip.ParseString(endpoint.c_str())) {
            if(!ip.m_port) ip.m_port=27020;
            server=net->ConnectByIPAddress(ip,1,&opt);
        }
        if(!server && !listen) {
            GameNetworkingSockets_Kill();
            active=nullptr;
            throw std::runtime_error("Cannot open LAN session. Check IP and UDP port 27020");
        }
    }
    Session(const Session&)=delete;
    ~Session() {
        if(listen) net->CloseListenSocket(listen);
        if(server) net->CloseConnection(server,0,nullptr,false);
        GameNetworkingSockets_Kill();
        active=nullptr;
    }
    int slot() const { return assigned; }
    int time() const { return server?latest:tick; }
    bool step(const World& w,const Sight& geo,RangeState& state,Input local) {
        if(w.preview) throw std::logic_error("Network preview disabled");
        ++tick;
        net->RunCallbacks();
        if(server) {
            if(lost || tick-latestArrival>1000) throw std::runtime_error("Connection lost. Check server, free slots and matching packages");
            if(!connected) return true;
            Packet out;
            out.field(compatibility);
            out.intent(local);
            send(server,out,true);
            try {
                receive(server,[&](Packet& p) {
                    int sequence{},id{};
                    p.fields(sequence,id);
                    if(sequence<=latest) return;
                    if(std::find(slots.begin(),slots.end(),id)==slots.end() || (assigned && assigned!=id)) throw Invalid{};
                    p.snapshot(state,w,id);
                    p.finish();
                    assigned=id;
                    latest=sequence;
                    latestArrival=tick;
                });
            } catch(Invalid&) { throw std::runtime_error("Incompatible server snapshot"); }
            return true;
        }
        std::vector<infantry::MotionOrder> orders;
        for(auto it=peers.begin();it!=peers.end();) {
            auto& [h,peer]=*it;
            try {
                receive(h,[&](Packet& p) {
                    Input input;
                    p.intent(input);
                    p.finish();
                    if(!peer.ready) {
                        for(int id:slots) if(std::none_of(peers.begin(),peers.end(),[&](auto& item){return item.second.slot==id;})) {
                            peer.slot=id;
                            break;
                        }
                        if(!peer.slot) throw Invalid{};
                        peer.ready=true;
                    }
                    auto& old=peer.input;
                    input.mx+=old.mx;
                    input.my+=old.my;
                    if(input.use.action==Action::none) input.use=old.use;
                    input.use.revision=state.inventory.revision;
                    input.vReleased|=old.vReleased;
                    input.drive.ignition|=old.drive.ignition;
                    input.drive.parking|=old.drive.parking;
                    input.drive.range|=old.drive.range;
                    input.drive.lock|=old.drive.lock;
                    input.drive.pressure|=old.drive.pressure;
                    input.drive.shift|=old.drive.shift;
                    input.drive.camera|=old.drive.camera;
                    input.keys|=old.keys&jump;
                    if(!input.stanceSteps) input.stanceSteps=old.stanceSteps;
                    old=input;
                    peer.age=0;
                });
                if(++peer.age>500) throw Invalid{};
            } catch(Invalid&) {
                net->CloseConnection(h,0,"Content mismatch or timeout",false);
                it=peers.erase(it);
                continue;
            }
            if(peer.ready) {
                if(peer.age>25) peer.input={};
                orders.push_back({state.actors.handle(peer.slot),peer.input});
                auto& held=peer.input;
                held.mx=held.my=held.stanceSteps=0;
                held.keys&=~jump;
                held.vReleased=false;
                held.use={};
                auto& d=held.drive;
                d.ignition=d.range=d.lock=d.pressure=d.shift=d.parking=d.camera=false;
            }
            ++it;
        }
        local.keys&=~reset;
        local.toggleInfantry=local.toggleFreeze=false;
        if(!state.tick(w,geo,local,orders)) return false;
        if(tick%5==0) for(auto& [h,peer]:peers) if(peer.ready) {
            Packet out;
            out.fields(compatibility,tick,peer.slot);
            out.snapshot(state,w,peer.slot);
            send(h,out,out.words.size()>3000);
        }
        return true;
    }
private:
    int latestArrival{};
};
}
