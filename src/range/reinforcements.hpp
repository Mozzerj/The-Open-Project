// RangeState owns this opt-in mission lifecycle. Consume committed medical
// transitions and real hits. Keep controller statistics separate from bodies.
#pragma once
#include "mission_orders.hpp"
#include "rescue.hpp"
namespace top::range {
struct Match {
    struct Slot {
        int team{},host{};
        unsigned life=1;
        int64_t kills{},deaths{},assists{},points{},due{},died{};
        std::vector<int64_t> hits;
        bool operator==(const Slot&)const=default;
    };
    struct Fallen {
        infantry::Body body;
        int owner;
        int64_t expiry;
        bool operator==(const Fallen& other)const{
            return body.handle==other.body.handle && body.joints.pelvis==other.body.joints.pelvis &&
                   owner==other.owner && expiry==other.expiry;
        }
    };
    std::vector<Slot> slots;
    std::vector<Fallen> fallen;
    std::array<int64_t,2> score{};
    std::vector<int64_t> expiry;
    std::shared_ptr<const Inventory> initial;
    uint64_t revision{},checked{};
    int64_t nextCleanup{};
    infantry::BodyView bodies(infantry::BodyView view,std::vector<infantry::Body>& scratch) const {
        if(fallen.empty()) return view;
        scratch.assign(view.bodies.begin(),view.bodies.end());
        for(const auto& f:fallen) {
            scratch.push_back(f.body);
            scratch.back().host=f.owner;
        }
        view.bodies=scratch;
        view.revision+=revision;
        return view;
    }
    bool operator==(const Match& b)const{
        return slots==b.slots && fallen==b.fallen && score==b.score && expiry==b.expiry && revision==b.revision;
    }
    void start(const infantry::Actors& actors,const Inventory& kit){
        *this={};
        initial=std::make_shared<Inventory>(kit);
        slots.resize(actors.size()+1);
        for(size_t i=0;i<slots.size();++i){
            auto& row=slots[i];
            row.host=i?actors.at(i-1).host:Store::player;
            row.team=i && actors.placement(i-1).subject==Subject::hostile;
            row.hits.assign(slots.size(),-1);
        }
    }
    static size_t index(int host){return host==0 || host==Store::player?0:size_t(RangeStock::host(0)-host+1);}
    void hit(int victim,int shooter,int64_t now){
        auto v=index(victim),s=index(shooter);
        if(v<slots.size() && s<slots.size() && s!=v && !slots[v].due)slots[v].hits[s]=now;
    }
    void death(size_t i,int64_t now,const Reinforcements& rule){
        auto& victim=slots[i];
        victim.died=now;victim.due=now+rule.delay;++victim.deaths;++revision;
        size_t killer=i;
        int64_t latest=-1;
        for(size_t j=0;j<slots.size();++j)if(victim.hits[j]>latest){
            latest=victim.hits[j];killer=j;
        }
        if(killer==i || now-latest>rule.credit)return;
        auto& attacker=slots[killer];
        bool friendly=victim.team==attacker.team;
        int award=friendly?-rule.penalty:rule.kill;
        score[attacker.team]+=award;attacker.points+=award;
        if(friendly)return;
        ++attacker.kills;
        for(size_t j=0;j<slots.size();++j)if(j!=killer && slots[j].team==attacker.team &&
            victim.hits[j]>=0 && now-victim.hits[j]<=rule.assist)++slots[j].assists;
    }
    template<class State> std::optional<Vec> choose(const State& s,const World& w,const Sight& geometry,size_t i)const{
        auto& row=slots[i];auto& rules=*w.replacements;
        auto& sites=rules.spawns[row.team];
        std::optional<Vec> best;
        float high=-1;
        for(size_t j=0;j<sites.size();++j){
            Vec v=sites[(i+j+row.life)%sites.size()];
            v.y=w.terrain.ground(v.x,v.z);
            if(!w.clear(v,1.85f))continue;
            float closest=1e8f;
            bool clear=true;
            for(size_t k=0;k<slots.size();++k){
                auto pos=k?s.actors.at(k-1).feet():s.player.feet;
                float distance=infantry::length(pos-v);
                if(distance<1.1f){clear=false;break;}
                if(slots[k].team==row.team || slots[k].due)continue;
                if(distance<rules.exclusion){clear=false;break;}
                auto eye=k?s.actors.motion(slots[k].host).camera():s.player.camera();
                auto d=v+Vec{0,1.55f,0}-eye;
                float length=infantry::length(d);
                if(length<.01f || geometry.trace(eye,d*(1/length),length)<0){clear=false;break;}
                closest=std::min(closest,distance);
            }
            if(clear && closest>high){best=v;high=closest;}
        }
        return best;
    }
    template<class State> void replace(State& s,const World& w,size_t i,Vec at){
        auto& row=slots[i];int host=row.host;
        auto& kit=s.inventory;
        auto body=i?s.actors.view().bodies[i-1]:s.rescues.localBody(s.player,w,kit,0);
        auto pos=body.joints.pelvis.o;
        auto count=kit.count();
        body.host=kit.replaceIssue(*initial,host,pos);
        body.subject=Subject::dead;
        body.handle.slot=unsigned(slots.size()+(-body.host));
        body.handle.generation=row.life;
        fallen.push_back({body,host,row.died+w.replacements->body});
        s.actors.extendEquipment(count,kit.count());
        auto& data=s.senses.data;
        for(auto& mind:data.minds)
            std::erase_if(mind.contacts,[&](auto& c){return c.key==host;});
        std::erase_if(data.reports,[&](auto& r){return r.evidence.key==host || (i && (r.sender==int(i-1) || r.receiver==int(i-1)));});
        for(auto& d:data.choices)if(d.focus==host){d.focus=0;d.next=0;d.task=ai::Task::duty;}
        if(s.care.current.target.host==host)s.care={};
        for(auto& [id,a]:s.participants)if(a.care.current.target.host==host)a.care={};
        if(!i){
            s.player={};s.player.feet=at;s.player.yaw=w.heading;s.player.armed=kit.hasRifle();
            s.health={};s.weapon={};s.care={};kit.work={};s.lastTransfer={};s.rescues.recovery={};
        }else{
            size_t k=i-1;
            auto id=s.actors.placement(k).id;
            s.actors.replaceLife(k,at,kit);
            if(auto it=s.participants.find(id);it!=s.participants.end()){
                auto& a=it->second;
                a.weapon={};a.care={};a.work={};a.intent={};a.result={};a.settling=false;
            }
            if(auto it=s.script.routes.find(id);it!=s.script.routes.end())it->second.next=0;
            if(k<data.routes.size())data.routes[k]={};
            if(k<data.choices.size()){auto& d=data.choices[k];int policy=d.policy;d={};d.policy=policy;}
            if(k<data.minds.size()){auto& m=data.minds[k];int policy=m.policy;m={};m.policy=policy;}
            if(k<data.samples.size())data.samples[k].clear();
        }
        row.due=0;++row.life;++revision;
        std::fill(row.hits.begin(),row.hits.end(),-1);
    }
    void cleanup(Inventory& kit,const Reinforcements& rule,int64_t now){
        expiry.resize(kit.count());
        std::erase_if(fallen,[&](auto& f){
            if(f.expiry>now)return false;
            for(int i=0;i<kit.count();++i)if(kit.where(i).host==f.body.host)
                expiry[i]=f.expiry-rule.body+rule.abandoned;
            kit.releaseIssue(f.body.host);++revision;return true;
        });
        if(checked==kit.revision && (!nextCleanup || now<nextCleanup))return;
        nextCleanup=0;
        for(int i=0;i<kit.count();++i){
            auto& end=expiry[i];
            if(kit.where(i)!=Store::ground){end=0;continue;}
            if(!end)end=now+rule.abandoned;
            if(end<=now){kit.retireTree(i);end=0;}
            else if(!nextCleanup || nextCleanup>end)nextCleanup=end;
        }
        for(auto& f:fallen)f.body.kit=infantry::Kit::read(kit,f.body.host);
        checked=kit.revision;
    }
    template<class State> void tick(State& s,const World& w,const Sight& geometry){
        auto& rule=*w.replacements;auto now=s.contacts.tick;
        for(size_t i=0;i<slots.size();++i){
            auto& row=slots[i];
            auto& patient=i?*s.actors.patient(row.host):s.health;
            if(!row.due && patient.vitals.life==infantry::Life::dead)death(i,now,rule);
        }
        for(size_t i=0;i<slots.size();++i){
            auto& row=slots[i];
            if(!row.due || now<row.due)continue;
            auto pos=choose(s,w,geometry,i);
            if(!pos || s.rescues.find(row.host)){row.due=now+rule.retry;continue;}
            replace(s,w,i,*pos);
        }
        cleanup(s.inventory,rule,now);
    }
};
}
