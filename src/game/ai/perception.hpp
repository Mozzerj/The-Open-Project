// RangeState supplies current bodies, existing world queries and physical
// events. Only Knowledge survives save/restore. Grid and samples are scratch.
#pragma once
#include "senses.hpp"
#include "../../range/queries.hpp"
#include "../../range/meridia.hpp"
#include "../../range/contacts.hpp"
#include "../../range/moon.hpp"
#include "../../range/optical_path.hpp"
#include <span>
namespace top::range::ai {
struct Sample {
    int key{},team{},group{},vehicle{};
    Vec eye{},axis{},chest{},leg{},arm{};
    float hearingGain=1;
    float motion{},height=1.7f,condition=1,zoom=1,contrast=1;
    bool awake=true,radio{},human{};
    int identity{};
};
struct Event {Vec position;Cue cue;int owner;float gain;};
struct Stats {unsigned candidates{},rays{},observers{},heard{},overdue{},deferred{},evictions{};};
enum class Reason { idle,clear,range,angle,solid,obscured,dark,incapacitated,budget };
struct Trace {Vec point;Reason reason;float value;};
struct Cell {
    int x,z,index;
    bool operator<(const Cell& b)const{
        return x!=b.x?x<b.x:z!=b.z?z<b.z:index<b.index;
    }
};
struct Grid {
    std::vector<Cell> sorted;
    float inverse=1;
    int at(float x)const{return int(std::floor(x*inverse));}
    void add(Vec p,int i){sorted.push_back({at(p.x),at(p.z),i});}
    template<class Visit> void around(Vec p,float r,Visit visit)const{
        int x0=at(p.x-r),x1=at(p.x+r),z0=at(p.z-r),z1=at(p.z+r);
        auto it=std::lower_bound(sorted.begin(),sorted.end(),Cell{x0,z0,-1});
        while(it!=sorted.end() && it->x<=x1){
            if(it->z>=z0 && it->z<=z1)visit(it->index);
            ++it;
        }
    }
};
struct Perception {
    Knowledge data;
    Stats cost;
    Grid grid,trees;
    Forest indexed;
    Snapshot stands;
    float standRadius{};
    std::vector<Sample> subjects;
    std::vector<int> nearby;
    std::vector<Event> events;
    std::vector<Trace> traces;
    int inspect=-1;
    bool operator==(const Perception& b)const{return data==b.data;}
    void note(int i,Vec point,Reason why,float score=0){
        if(i==inspect && traces.size()<128)traces.push_back({point,why,score});
    }
    void begin(const Plan& plan,int64_t tick,size_t count){
        cost={};data.now=tick;subjects.clear();events.clear();grid.sorted.clear();
        grid.inverse=1/plan.cell;
        if(plan.script)data.samples.resize(count);
        if(plan.decisions.enabled()){
            size_t start=data.choices.size();
            data.choices.resize(count);
            for(size_t j=start;j<count;++j)data.choices[j].policy=plan.decisions.assignment[j];
        }
        auto old=data.minds.size();
        data.minds.resize(count);
        for(size_t i=old;i<data.minds.size();++i){
            auto& m=data.minds[i];
            m.policy=plan.assignment[i];
            m.next=tick+i%plan.presets[m.policy].routine;
        }
    }
    void index(const World& w){
        for(size_t i=0;i<subjects.size();++i)grid.add(subjects[i].chest,int(i));
        std::sort(grid.sorted.begin(),grid.sorted.end());
        // Regional scenes keep roots in physical stands, independently of
        // presentation. An explicit forest is always the sole source if set.
        auto cells=w.terrain.landmarks;
        if(w.forest && w.forest->empty() && cells && cells->stream==island::regionalSolids){
            if(stands!=w.definitions()){
                stands=w.definitions();
                BindingScope scope(stands);
                standRadius=1.5f*island::maximumStandScale(assets());
            }
        }else stands.reset();
        if(indexed!=w.forest){
            indexed=w.forest;trees.sorted.clear();trees.inverse=1.f/12;
            if(indexed)for(size_t i=0;i<indexed->size();++i)trees.add(indexed->at(i).root,int(i));
            std::sort(trees.sorted.begin(),trees.sorted.end());
        }
    }
    // Dynamic doors, soil and vehicles are always checked at observation time.
    bool blocked(const Queries& q,Vec a,Vec b,int hull=0){
        Vec d=b-a;
        float r=infantry::length(d);
        if(r<.03f)return false;
        ++cost.rays;
        auto hit=q.trace(a,d*(1/r),r-.02f);
        return hit.distance>=0 && (!hull || hit.vehicleHost!=hull);
    }
    float vegetation(Vec a,Vec b,float reduction)const{
        if(!indexed || !reduction)return 1;
        Vec d=b-a;
        float n=length2(d.x,d.z);
        if(n<.01f)return 1;
        float factor=1;
        auto attenuate=[&](const Tree& t,Vec v){
            float f=std::clamp((v.x*d.x+v.z*d.z)/n,0.f,1.f);
            Vec local=d*f-v;
            if(local.y>0 && local.y<12*t.scale && length2(local.x,local.z)<2.25f*t.scale*t.scale)factor*=1-reduction;
        };
        if(!stands){
            trees.around((a+b)*.5f,std::sqrt(n)*.5f+4,[&](int i){
                if(factor<.03f)return;
                auto& tree=indexed->at(i);
                attenuate(tree,tree.root-a);
            });
            return factor;
        }
        // Clip to successive 64 m strips on the longer axis. Include crown
        // overhang on both axes without revisiting a cell on a diagonal.
        BindingScope scope(stands);
        // Cull by horizontal distance to the infinite line before doing a
        // division per root. A 10 cm margin keeps borderline hits for the
        // exact segment test, which alone changes the visibility factor.
        float halfWidth=std::sqrt(n)*(standRadius+.1f);
        Vec start=a;
        bool alongZ=std::abs(d.z)>std::abs(d.x);
        if(alongZ){std::swap(a.x,a.z);std::swap(b.x,b.z);}
        if(a.x>b.x)std::swap(a,b);
        float slope=(b.z-a.z)/(b.x-a.x),pad=standRadius;
        for(int i=Landmarks::index(a.x-pad);i<=Landmarks::index(b.x+pad);++i){
            float left=a.z+std::max(0.f,64*i-pad-a.x)*slope;
            float right=b.z+std::min(0.f,64*(i+1)+pad-b.x)*slope;
            if(left>right)std::swap(left,right);
            for(int j=Landmarks::index(left-pad);j<=Landmarks::index(right+pad);++j){
                auto& cell=alongZ?island::stand(j,i):island::stand(i,j);
                if(cell.high<std::min(a.y,b.y) || cell.low>std::max(a.y,b.y))continue;
                for(auto& t:cell.trees){
                    Vec v=t.root-start;
                    if(std::abs(v.x*d.z-v.z*d.x)>halfWidth)continue;
                    attenuate(t,v);
                    if(factor<.03f)return factor;
                }
            }
        }
        return factor;
    }
    // Expensive queries follow cheap geometric tests. Use a second point
    // to distinguish a full view from an exposed head or limb.
    float vision(int i,const Sample& target,const Policy& p,const Queries& q,const OpticalScene::View& view,float light,float weather){
        auto& s=subjects[i];
        Vec d=target.chest-s.eye;
        float n=infantry::dot(d,d),limit=p.range*s.zoom*weather;
        if(n>limit*limit){note(i,target.chest,Reason::range);return 0;}
        float dist=std::sqrt(n);
        float cosine=dist>.001f?infantry::dot(d,s.axis)/dist:1;
        float edge=std::cos(p.cone*.00872664626f/s.zoom);
        if(cosine<edge){note(i,target.chest,Reason::angle);return 0;}
        auto& optics=assets().emitters.air;
        Reason why=Reason::solid;
        auto clear=[&](Vec end){
            if(blocked(q,s.eye,end,target.key>0?target.key:0))return 0.f;
            float trans=view.transmission(end,optics.visible);
            if(trans<optics.cutoff){why=Reason::obscured;return 0.f;}
            return trans;
        };
        float torso=clear(target.chest),head=clear(target.eye);
        float exposure=torso*.68f+head*.32f;
        if(!exposure)exposure=.12f*(clear(target.leg)+clear(target.arm));
        if(!exposure){note(i,target.chest,why);return 0;}
        float peripheral=p.edge+(1-p.edge)*saturate((cosine-edge)/std::max(.001f,1-edge));
        float stance=p.prone+(1-p.prone)*saturate((target.height-.4f)/1.2f);
        float visibility=std::max(p.night,light)*s.condition*exposure*peripheral*stance;
        float foliage=vegetation(s.eye,target.chest,p.foliage);
        visibility*=foliage*target.contrast*(1+p.motion*target.motion);
        float signal=saturate(visibility*(1-dist/limit));
        auto rule=responseCurve(sim::sight,s.identity);
        float value=rule?(*rule)(signal):p.response(0,signal);
        if(!data.samples.empty() && signal>0){
            float radius=(1-value)*dist*p.error;
            sample(i,{0,target.chest+offset(i,data.now,radius*.5f),value,radius,data.now,
                      signal,exposure*foliage,saturate(light),0});
        }
        note(i,target.chest,value>0?Reason::clear:Reason::dark,value);
        return value;
    }
    void emit(Vec at,Cue cue,int owner=0,float gain=1){events.push_back({at,cue,owner,gain});}
    // Stable directional error. A sound never supplies identity or a live handle.
    static Vec offset(int i,int64_t now,float error){
        unsigned hash=unsigned(now)*2654435761u+unsigned(i)*2246822519u;
        float angle=(hash>>16)*.0000958738f;
        return Vec{std::sin(angle),0,std::cos(angle)}*error;
    }
    void sample(int i,Stimulus v){
        if(data.samples.empty())return;
        auto& list=data.samples[i];
        if(list.size()>=64)list.erase(list.begin());
        list.push_back(v);
    }
    void hear(int i,const Event& e,const Policy& p,const Queries& q,float mask){
        auto& s=subjects[i];
        if(!s.awake || s.human || s.key==e.owner)return;
        float r=p.reach[size_t(e.cue)]*p.hearing*s.hearingGain*e.gain*s.condition*(1-mask*p.mask);
        float distance=infantry::length(s.eye-e.position);
        if(distance>=r)return;
        bool muffled=blocked(q,s.eye,e.position);
        if(muffled)r*=p.wall;
        if(distance>=r)return;
        float signal=1-distance/r;
        auto rule=responseCurve(sim::hearing,s.identity);
        float strength=rule?(*rule)(signal):p.response(1,signal);
        float error=std::max(1.f,distance*p.error*(muffled?2:1));
        Vec estimate=e.position+offset(i,data.now,error*.75f);
        Contact c{0,1,0,s.key,Source::noise,estimate,data.now,-1,strength*.6f,error,int(e.cue)};
        sample(i,{1+int(e.cue),estimate,strength,error,data.now,signal,muffled?p.wall:1.f,0,mask});
        if(strength<=0)return;
        remember(i,p,c);
        data.minds[i].next=std::min(data.minds[i].next,data.now+p.alert);
        ++cost.heard;
    }
    Contact* find(Mind& m,int key){
        if(key)for(auto& c:m.contacts)if(c.key==key)return &c;
        return nullptr;
    }
    void remember(int i,const Policy& p,Contact c){
        auto& list=data.minds[i].contacts;
        if(!data.choices.empty()){
            auto& choice=data.choices[i];
            auto prior=find(data.minds[i],c.key);
            if(!prior || prior->team!=c.team || prior->stage!=c.stage || (choice.focus && choice.focus==c.key && c.source!=Source::sight))
                choice.next=data.now;
        }
        if(!c.key)for(auto& old:list)if(!old.key && old.source==c.source && old.cue==c.cue &&
           infantry::length(old.position-c.position)<std::max(c.radius,old.radius)){
            old=c;return;
        }
        if(auto* old=find(data.minds[i],c.key)){
            if(old->seen<c.seen || (old->seen==c.seen && c.belief>old->belief))*old=c;
            return;
        }
        if(list.size()>=size_t(p.capacity)){
            auto weakest=std::min_element(list.begin(),list.end(),[&](auto& a,auto& b){
                return Knowledge::aged(a,p,data.now).belief<Knowledge::aged(b,p,data.now).belief;
            });
            ++cost.evictions;
            if(Knowledge::aged(*weakest,p,data.now).belief<c.belief)*weakest=c;
        }else list.push_back(c);
    }
    void recognise(int i,const Sample& target,const Policy& p,float evidence,float elapsed){
        auto& m=data.minds[i];
        auto old=find(m,target.key);
        float prior=old?Knowledge::aged(*old,p,data.now).belief:0;
        float value=saturate(prior+p.response(3,evidence)*elapsed/p.acquisition);
        int stage=int(value>=p.notice)+int(value>=p.detect)+int(value>=p.recognise)+int(value>=p.identify);
        float radius=(1-value)*infantry::length(subjects[i].eye-target.chest)*p.error;
        remember(i,p,{target.key,stage,stage==4?(target.awake?target.team:int(Subject::unconscious)+1):0,subjects[i].key,Source::sight,
            target.chest+offset(i,data.now,radius*.5f),data.now,old?old->shared:-1,value,radius});
    }
    void scan(int i,const Policy& p,const Queries& q,const OpticalScene::View& view,float light,float weather){
        auto& m=data.minds[i];auto& s=subjects[i];
        if(m.next>data.now)return;
        ++cost.observers;
        if(m.next<data.now)++cost.overdue;
        if(inspect==i)traces.clear();
        std::erase_if(m.contacts,[&](auto& c){return Knowledge::aged(c,p,data.now).belief<=0;});
        float elapsed=m.lastScan<0?.01f*p.routine:.01f*std::min<int64_t>(data.now-m.lastScan,p.routine);
        m.lastScan=data.now;
        m.next=data.now+p.routine;
        if(!s.awake || s.human){note(i,s.eye,Reason::incapacitated);return;}
        nearby.clear();
        float range=p.range*s.zoom*weather;
        float edge=std::cos(p.cone*.00872664626f/s.zoom);
        grid.around(s.eye,range,[&](int j){
            if(j==i || (s.vehicle && subjects[j].key==s.vehicle))return;
            Vec d=subjects[j].chest-s.eye;
            float distance=infantry::dot(d,d);
            if(distance>range*range)return;
            if(infantry::dot(d,s.axis)<edge*std::sqrt(distance)){
                if(i==inspect)note(i,subjects[j].chest,Reason::angle);
                return;
            }
            nearby.push_back(j);
        });
        cost.candidates+=unsigned(nearby.size());
        int n=std::min(p.burst,int(nearby.size()));
        cost.deferred+=unsigned(nearby.size()-n);
        // Keep a rotating tail even under overload. No ordering by secret
        // affiliation or aim. Stable grid order breaks equal-distance ties.
        int priority=0;
        if(n<int(nearby.size())){
            priority=std::min(p.reserve,n-1);
            auto dist=[&](int j){Vec d=subjects[j].chest-s.eye;return infantry::dot(d,d);};
            for(int k=0;k<priority;++k){
                auto best=std::min_element(nearby.begin()+k,nearby.end(),[&](int a,int b){return dist(a)<dist(b);});
                std::iter_swap(nearby.begin()+k,best);
            }
        }
        int tail=int(nearby.size())-priority;
        for(int k=0;k<n;++k){
            int pos=k<priority?k:priority+(m.cursor+k-priority)%tail;
            auto& target=subjects[nearby[pos]];
            float evidence=vision(i,target,p,q,view,light,weather);
            if(evidence>0)recognise(i,target,p,evidence,elapsed);
        }
        m.cursor=tail?(m.cursor+n-priority)%tail:0;
        if(n<int(nearby.size()))m.next=data.now+p.tracking;
        for(auto& c:m.contacts)if(c.stage>0){
            m.next=std::min(m.next,data.now+(c.seen==data.now && c.stage>=2?p.tracking:p.alert));
        }
    }
    Source channel(const Sample& a,const Sample& b,const Policy& p,const Queries& q,const OpticalScene& optics){
        if(!a.awake || !b.awake || a.group!=b.group || a.team!=b.team)return Source::sight;
        if(a.vehicle && a.vehicle==b.vehicle)return Source::intercom;
        float r=infantry::length(a.eye-b.eye);
        if(a.radio && b.radio && r<=p.radio)return Source::radio;
        if(r<=p.gesture && infantry::dot(b.axis,a.eye-b.eye)>0 && !blocked(q,a.eye,b.eye)){
            auto& sensors=assets().emitters.air;
            if(optics.from(b.eye).transmission(a.eye,sensors.visible)>=sensors.cutoff)return Source::gesture;
        }
        if(r<=p.voice && !blocked(q,a.eye,b.eye))return Source::voice;
        return Source::sight;
    }
    void communicate(const Plan& plan,const Queries& q,const OpticalScene& optics){
        auto& queue=data.reports;
        size_t keep=0;
        for(auto& r:queue){
            if(r.due>data.now){queue[keep++]=r;continue;}
            auto& from=subjects[r.sender];auto& to=subjects[r.receiver];
            if(to.human || channel(from,to,plan.presets[data.minds[r.sender].policy],q,optics)!=r.evidence.source)continue;
            auto& p=plan.presets[data.minds[r.receiver].policy];
            if(Knowledge::aged(r.evidence,p,data.now).belief>0)remember(r.receiver,p,r.evidence);
        }
        queue.resize(keep);
        for(int i=0;i<int(data.minds.size());++i){
            auto& m=data.minds[i];auto& p=plan.presets[m.policy];
            if(m.lastScan!=data.now || subjects[i].human || !subjects[i].awake || m.nextReport>data.now)continue;
            for(auto& c:m.contacts){
                if((c.team && c.team==subjects[i].team) || c.source!=Source::sight || c.stage<3 || c.seen!=data.now || (c.shared>=0 && data.now-c.shared<p.delay))continue;
                c.shared=data.now;m.nextReport=data.now+p.delay;
                bool spoken=false;
                for(int j=0;j<int(data.minds.size());++j){
                    if(i==j || subjects[j].human)continue;
                    auto path=channel(subjects[i],subjects[j],p,q,optics);
                    if(path==Source::sight)continue;
                    if(path==Source::voice && !spoken){
                        spoken=true;
                        auto source=subjects[i];
                        grid.around(source.eye,p.voice,[&](int k){
                            if(size_t(k)<data.minds.size() && subjects[k].team!=source.team)
                                hear(k,{source.eye,Cue::speech,source.key,1},plan.presets[data.minds[k].policy],q,0);
                        });
                    }
                    auto copy=c;copy.source=path;copy.belief=p.response(5,c.belief*p.reportQuality);
                    copy.radius+=1;
                    queue.push_back({i,j,data.now+p.delay,copy});
                }
                break;
            }
        }
    }
};
}
