// LAN peers exchange explicit little-endian fields. Only the authority ticks
// gameplay. Guest snapshots rebuild the local camera and visible roster.
#pragma once
#include "observations.hpp"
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
    void field(uint64_t& value) {
        unsigned lo=unsigned(value),hi=unsigned(value>>32);
        fields(lo,hi);
        if(reading) value=lo|(uint64_t(hi)<<32);
    }
    void field(int64_t& value) {
        auto bits=uint64_t(value);
        field(bits);
        if(reading) value=int64_t(bits);
    }
    template<class E> void enumeration(E& value,E last) {
        int i=int(value);
        field(i);
        if(i<0 || i>int(last)) throw Invalid{};
        value=E(i);
    }
    // Quantise local radii, extinction and heat. No emitter identities,
    // fuel, future schedules or cosmetic particles cross this boundary.
    void atmosphere(AirState& air,const Audience* view) {
        auto count=[&](auto& out,auto member,size_t limit) {
            int n=reading?0:int((view->*member).size());
            field(n);
            if(n<0 || size_t(n)>limit) throw Invalid{};
            if(reading) out.resize(n);
            return n;
        };
        int n=count(air.clouds,&Audience::clouds,AirState::limit);
        for(int i=0;i<n;++i) {
            auto& c=air.clouds[reading?unsigned(i):view->clouds[i]];
            field(c.p);
            auto radius=[](float x){return unsigned(std::ceil(x*200));};
            unsigned packed=reading?0:radius(c.radius.x)|(radius(c.radius.y)<<10)|(radius(c.radius.z)<<20)|(unsigned(c.kind)<<30);
            unsigned extinction=reading?0:unsigned(std::ceil(c.extinction*1000));
            fields(packed,extinction);
            if(reading) {
                c.kind=Medium(packed>>30);
                c.radius={float(packed&1023)*.005f,float((packed>>10)&1023)*.005f,float((packed>>20)&1023)*.005f};
                if(c.kind>=Medium::fire || std::min({c.radius.x,c.radius.y,c.radius.z})<=0 || extinction>64000) throw Invalid{};
                c.extinction=extinction*.001f;
            }
        }
        n=count(air.fires,&Audience::fires,AirState::fireLimit);
        for(int i=0;i<n;++i) {
            auto& b=air.fires[reading?unsigned(i):view->fires[i]];
            unsigned q=reading?0:unsigned(std::round(b.heat*1000))*2+unsigned(b.fuel>0);
            fields(b.p,q);
            if(q>10001) throw Invalid{};
            if(reading) {b.heat=(q>>1)*.001f;b.fuel=float(q&1);}
        }
        n=count(air.scars,&Audience::scars,AirState::scarLimit);
        for(int i=0;i<n;++i) field(air.scars[reading?unsigned(i):view->scars[i]]);
    }
    void contactFace(ContactFace& f) {
        enumeration(f.skin,Skin::vegetation);
        field(f.host);
        if(f.host) {
            fields(f.part,f.local,f.axis);
            if(f.part<0 || infantry::length(f.axis)>1.01f) throw Invalid{};
        }
    }
    // Late join uses the current separated bodies. Never disclose private
    // reservoir levels or internal damage to an outside observer.
    void damage(Truck& v,bool crew) {
        int count=int(v.loose.size());
        field(count);
        if(count<0 || count>int(v.sections.size())) throw Invalid{};
        if(reading) v.loose.resize(count);
        for(auto& piece:v.loose) fields(piece.root,piece.body.pose,piece.body.velocity,piece.body.spin);
        for(int i=0;i<int(v.sections.size());++i) {
            auto& s=v.sections[i];
            if(count) field(s.detached);
            if(crew) fields(v.condition[i],s.bond);
            bool visible=s.dent>0 || s.fire>0;
            field(visible);
            if(visible) fields(s.dent,s.mark,s.fire);
            if(s.fire<0 || s.fire>1 || s.dent<0 || s.dent>v.spec().damage.dent ||
               v.condition[i]<0 || v.condition[i]>1 || s.bond<0 || s.bond>1) throw Invalid{};
        }
        if(!v.validPieces()) throw Invalid{};
    }
    void field(Store& store) {
        enumeration(store.slot,Store::facewear);
        field(store.host);
        if(store.host<-65536 || store.host>1000000) throw Invalid{};
    }
    void field(Transfer& t) { fields(t.id,t.from,t.to,t.target,t.single,t.expected); }
    void field(Use& use) {
        fields(use.target.host,use.target.mount,use.revision);
        enumeration(use.target.site,Site::rightLeg);
        enumeration(use.action,Action::configure);
    }
    void intent(Input& in) {
        auto& d=in.drive;
        fields(in.driveGeneration,in.fire,in.reload,in.observing,in.selectRifle,in.selectOptics,
               in.transfer,in.cancelWork,in.use,in.emergency);
        fields(in.keys,in.mx,in.my,in.freeLook,in.vDown,in.vReleased,in.stanceSteps,in.spaceHeld,in.traverse,in.fine,
               d.throttle,d.steer,d.brake,
               d.ignition,d.range,d.lock,d.pressure,d.shift,d.parking,d.camera,d.handbrake,d.reverse);
        if(!reading) return;
        in.remoteDrive=true;
        in.keys&=validKeys&~reset;
        in.mx=std::clamp(in.mx,-1000,1000);
        in.my=std::clamp(in.my,-1000,1000);
        in.stanceSteps=std::clamp(in.stanceSteps,-1,1);
        in.fine=std::clamp(in.fine,-1,1);
        if(in.transfer.id!=-1 && (!in.transfer.expected || in.transfer.id<0 || in.transfer.target< -1))
            throw Invalid{};
        d.throttle=std::clamp(d.throttle,-1.f,1.f);
        d.steer=std::clamp(d.steer,-1.f,1.f);
        d.brake=saturate(d.brake);
    }
    void motion(Player& m) {
        fields(m.feet,m.velocity,m.yaw,m.pitch,m.eye,m.lean,m.stride,m.gait,m.headYaw,m.headPitch,
               m.grounded,m.seated,m.cabin,m.vehicleHost,m.deck,m.passengerEye,m.seatLook,m.armed,m.packed,
               m.weaponZoom,m.focusZoom,m.aim,m.kick,m.lowered,m.lowReady,m.turnLag,m.landing,m.stepCycle,m.reloadPose,m.supported,m.stance,m.observing,m.holdTicks,m.stepOffset,m.stumble,
               m.rescuing,m.riding,m.lowCarry,m.passenger,m.rescueSpeed,m.gripPoints[0],m.gripPoints[1]);
        auto& g=m.grasp;
        fields(g.id,g.ticks,g.hands,g.load,g.yaw,g.side,g.point[0],g.point[1]);
        enumeration(g.action,Action::configure);
        auto& boarding=m.boarding;
        fields(boarding.portal,boarding.ticks,boarding.leaving,boarding.outside,boarding.inside,boarding.step);
        if(boarding.portal<-1 || boarding.portal>=4) throw Invalid{};
        auto& c=m.crossing;
        enumeration(c.kind,Crossing::descend);
        if(c.active()) fields(c.start,c.edge,c.end,c.direction,c.tick,c.duration,c.hands,c.eye,c.initialEye);
        if(c.active() && (c.duration<=0 || c.tick<0 || c.tick>=c.duration)) throw Invalid{};
        if(m.stance<0 || m.stance>=int(Player::heights.size())) throw Invalid{};
    }
    // Keep stable item indices. Reset undisclosed locations and cartridges on
    // every replacement, including the initial locally instantiated loadout.
    void stock(Inventory& kit,int host,const Audience* view=nullptr) {
        if(!reading && (!view || host!=view->host)) throw Invalid{};
        expect(kit.count());
        if(reading) {
            std::fill(kit.location.begin(),kit.location.end(),Store{});
            std::fill(kit.ground.begin(),kit.ground.end(),Vec{});
            for(auto& mag:kit.ammunition) {
                mag.count=0;
                std::fill(mag.order.begin(),mag.order.end(),0);
            }
            for(auto& gun:kit.weapons){gun.chamber=0;gun.selector={};}
        }
        int last=-1;
        for(int i=0;i<=kit.count();++i) {
            if(!reading && i<kit.count() && !view->items[i]) continue;
            int id=i==kit.count()?-1:i;
            field(id);
            if(id==-1) break;
            if(id<=last || !kit.valid(id)) throw Invalid{};
            last=id;
            auto& slot=kit.location[id];
            field(slot);
            if(slot.host>=kit.count() || slot.host< -int(kit.hosts.size())) throw Invalid{};
            if(slot==Store::ground) field(kit.ground[id]);
        }
        for(auto& mag:kit.ammunition) {
            if(reading ? kit.where(mag.id).slot==Store::none : !view->items[mag.id]) continue;
            int count=reading || view->items[mag.id]<2 ? 0 : mag.count;
            field(count);
            if(count<0 || count>int(mag.order.size())) throw Invalid{};
            if(reading) mag.count=count;
            for(int i=0;i<count;++i) field(mag.order[i]);
        }
        for(auto& gun:kit.weapons) if(reading ? kit.where(gun.id).slot!=Store::none : view->items[gun.id]!=0) {
            Cartridge chamber=reading || view->items[gun.id]<2 ? 0 : gun.chamber;
            field(chamber);
            FireSelector s=reading || view->items[gun.id]<2 ? FireSelector{} : gun.selector;
            fields(s.mode,s.zero,s.zoom,s.safe,s.backup,s.enabled);
            auto& mech=kit.info(gun.id).mechanism;
            if(s.mode<0 || s.mode>=mech.count || s.zero<0 || s.zero>mech.maxZero || s.zoom<0 || s.zoom>4)throw Invalid{};
            if(reading){gun.chamber=chamber;gun.selector=s;}
        }
        if(reading) {
            for(int i=0;i<kit.count();++i) if(kit.wouldNest(i,kit.location[i])) throw Invalid{};
            kit.rebaseSnapshot(host);
        }
    }
    void hands(Rifle& gun,InventoryAction& work,Result& result) {
        fields(gun.duration,gun.spacing,gun.fetching,gun.incoming,gun.removals,gun.insertions,
               gun.discard,gun.halfStep,gun.blocked,gun.emptyClicks,gun.cooldown,gun.loading,gun.shots,
               gun.bound,gun.burst,gun.fraction,gun.cycling,gun.report,gun.reportTicks,gun.deployed,
               work.transfer,work.ticks,work.duration);
        enumeration(result,Result::blocked);
        if(gun.duration<1 || work.duration<0) throw Invalid{};
    }
    void effects(RangeState& state,size_t& sent) {
        auto& log=state.contacts;
        // Preserve the original ordinal for deterministic particles after a gap.
        uint64_t first=std::max<uint64_t>(sent,log.first);
        if(!reading && first>log.total()) throw Invalid{};
        int n=reading?0:int(std::min<uint64_t>(log.total()-first,256));
        fields(first,n);
        if(reading && first!=log.total()) {
            log.reset();
            log.first=first;
        }
        sent=size_t(first);
        if(n<0 || n>256) throw Invalid{};
        for(int i=0;i<n;++i) {
            Impact hit=reading ? Impact{} : log.entries[sent-log.first];
            fields(hit.point,hit.soldierId,hit.born,hit.incident,hit.normal);
            enumeration(hit.surface,Surface::timber);
            contactFace(hit.face);
            if(reading) log.append(hit);
            ++sent;
        }
    }
    void field(infantry::Fracture& bend) { fields(bend.proximal,bend.distal,bend.tip); }
    void patient(infantry::Patient& p) {
        auto& v=p.vitals;
        enumeration(v.life,infantry::Life::dead);
        fields(v.blood,v.breathing,v.circulation,v.oxygen,v.pulse,v.pain,v.trauma,v.oxygenDebt,
               v.cardiac,v.bleeding,v.exertion,v.breathPhase,v.winded,v.stableTicks);
        for(int i=0;i<2;++i)
            fields(v.lung[i],v.arm[i],v.leg[i],v.armBend[i],v.legBend[i],v.armBrace[i],
                   v.legBrace[i],v.armBlocked[i],v.legBlocked[i]);
        for(auto& mark:p.applied) field(mark);
        int n=int(p.wounds.size());
        field(n);
        if(n<0 || n>int(words.size()/14)) throw Invalid{};
        if(reading) p.wounds.resize(n);
        for(auto& wound:p.wounds) {
            enumeration(wound.part,infantry::Part::weapon);
            fields(wound.side,wound.entry,wound.end,wound.structures,wound.severity,wound.loss,wound.tick,
                   wound.dressed,wound.compressed,wound.splinted,wound.sealed,wound.constricted);
            if(wound.side< -1 || wound.side>1) throw Invalid{};
        }
    }
    void treatment(Care& c) {
        fields(c.current,c.supply,c.wound,c.remaining,c.duration,c.reportTicks,c.origin);
        enumeration(c.result,Finding::regular);
    }
    void pose(infantry::Pose& p) {
        fields(p.pelvis,p.chest,p.head,p.weapon);
        for(int i=0;i<2;++i) fields(p.thigh[i],p.shin[i],p.boot[i],p.sleeve[i],p.forearm[i],p.hand[i]);
    }
    void conditions(Weather& weather) {
        if(!weather.layout) throw Invalid{};
        if(reading) {
            if(!weather.restore(std::span(words).subspan(cursor))) throw Invalid{};
            cursor=words.size();
        } else {
            auto packet=weather.snapshot();
            words.insert(words.end(),packet.begin(),packet.end());
        }
    }
    // Each patch belongs to one 80 × 80 contact tile. Baselines omit untouched nodes,
    // while subsequent patches include cleared nodes inside the dirty bounds.
    void terrain(Soil& soil,int tile=0,Soil::Dirty bounds={},bool initial=false) {
        constexpr int side=Soil::side;
        field(tile);
        if(tile<0 || tile>=soil.tileCount()) throw Invalid{};
        if(!reading) {
            for(int z=bounds.z0;z<=bounds.z1 && z<side;++z)
                for(int x=bounds.x0;x<=bounds.x1 && x<side;++x) {
                    auto n=soil.entry(tile,z*side+x);
                    if(initial && n==SoilNode{}) continue;
                    int index=z*side+x;
                    unsigned value=unsigned(n.depth+110)|(unsigned(n.packing)<<10)|(unsigned(n.churn)<<20);
                    fields(index,value);
                    if(soil.weather.layout) field(n.snow);
                }
            return;
        }
        unsigned stride=soil.weather.layout ? 3 : 2;
        if((words.size()-cursor)%stride || words.size()-cursor>stride*side*side) throw Invalid{};
        while(cursor<words.size()) {
            int index{};
            unsigned value{};
            fields(index,value);
            if(index<0 || index>=side*side) throw Invalid{};
            SoilNode node{int(value&1023)-110,int((value>>10)&1023),int(value>>20)};
            if(soil.weather.layout) field(node.snow);
            if(node.snow< -4000 || node.snow>4000) throw Invalid{};
            if(node.packing>1000 || node.churn>1000 || node.depth>910) throw Invalid{};
            soil.record(tile,index,node);
        }
        soil.publish();
    }
    // The guest's local seat and patient use the same wearer mapping.
    static int wearer(int id,int host) {
        return id==host ? Store::player : id==Store::player ? host : id;
    }
    void rescues(Rescues& active,int host,const Audience* view) {
        auto permitted=[&](const Rescue& r){return view->known(r.helper) && view->known(r.patient);};
        int count=reading?0:int(std::count_if(active.pairs.begin(),active.pairs.end(),permitted));
        field(count);
        if(count<0 || count>128) throw Invalid{};
        if(reading) active.pairs.resize(count);
        for(auto& r:active.pairs) {
            if(!reading && !permitted(r)) continue;
            fields(r.helper,r.patient,r.tick,r.lower,r.offer,r.urgent);
            enumeration(r.mode,Action::liftPerson);
            if(r.mode!=Action::dragPerson && r.mode!=Action::liftPerson) throw Invalid{};
            pose(r.pose);
            if(reading) {
                r.helper=wearer(r.helper,host);
                r.patient=wearer(r.patient,host);
            }
        }
    }
    static constexpr Vec absent{0,-100000,0};
    void snapshot(RangeState& state,const World& world,int slot,Participant& participant,
                  const Audience* view=nullptr,uint64_t revision=1) {
        auto& roster=state.actors;
        int host=roster.get(slot).host;
        if(!reading && (!view || view->host!=host)) throw Invalid{};
        fields(state.contacts.tick,state.actors.frozen,state.actors.active);
        atmosphere(state.contacts.air,view);
        if(reading) {
            treatment(state.care);
            hands(state.weapon,state.inventory.work,state.lastTransfer);
            Input relative;
            relative.use=state.care.current;
            relative.transfer=state.inventory.work.transfer;
            Participant::perspective(relative,host);
            state.care.current=relative.use;
            state.inventory.work.transfer=relative.transfer;
        } else {
            auto care=participant.care;
            auto work=participant.work;
            if(care.current.revision) care.current.revision=revision;
            if(work.transfer.expected) work.transfer.expected=revision;
            treatment(care);
            hands(participant.weapon,work,participant.result);
        }
        expect(int(roster.size()));
        auto viewer=roster.placement(size_t(Store::supply-1-host)).subject;
        if(reading) roster.examinationHost=0;
        rescues(state.rescues,host,view);
        // A guest uses its own roster entry to display the primary character.
        // Omitted entries always clear old motion and private medical state.
        for(int index=-1;index<int(roster.size());++index) {
            int id=index<0?Store::player:roster.at(index).host;
            auto level=reading?Detail::hidden:view->actor(id);
            enumeration(level,Detail::owner);
            if((level==Detail::owner)!=(id==host)) throw Invalid{};
            Player m{};
            infantry::Patient decoded;
            auto& health=reading?decoded:index<0?state.health:roster.actionPatient(id);
            if(level!=Detail::hidden && !reading) m=index<0?state.player:roster.motion(id);
            if(level==Detail::owner) motion(m);
            else if(level>=Detail::exterior) {
                fields(m.feet,m.velocity,m.yaw,m.pitch,m.eye,m.lean,m.stride,m.gait,m.stance,m.armed,m.aim,m.lowered,
                       m.turnLag,m.stepCycle,m.reloadPose,m.kick,m.headYaw,m.headPitch,m.grounded);
            } else if(level==Detail::position) field(m.feet);
            else m.feet=absent;
            if(level>=Detail::exam) patient(health);
            else if(level>=Detail::exterior) {
                auto life=health.vitals.life;
                if(life==infantry::Life::arrest) life=infantry::Life::unconscious;
                enumeration(life,infantry::Life::dead);
                if(reading) health.vitals.life=life;
                for(auto& mark:health.applied) field(mark);
            }
            m.physical=health.vitals.capabilities();
            bool fallen=false;
            infantry::Pose joints{};
            if(index>=0 && level>=Detail::exterior && level!=Detail::owner) {
                fallen=!reading && roster.active && (m.riding || !health.vitals.awake() || !m.physical.stand());
                field(fallen);
                if(fallen) {
                    if(!reading) joints=roster.view().bodies[roster.handle(roster.placement(index).id).slot].joints;
                    pose(joints);
                }
            }
            if(!reading) continue;
            if(id==host) {
                m.passenger=wearer(m.passenger,host);
                state.player=m;
                state.health=std::move(decoded);
            } else {
                int remote=index<0?host:id;
                if(level==Detail::inspect) roster.examinationHost=remote;
                auto side=index<0?viewer:infantry::Actors::relation(viewer,roster.placement(index).subject);
                roster.replicatePatient(remote,std::move(decoded),side);
                auto pair=state.rescues.find(remote);
                roster.relocate(remote,m,world,fallen?&joints:pair && pair->patient==remote && !pair->offer?&pair->pose:nullptr,false,&state.inventory);
            }
        }
        auto& cars=state.vehicles;
        expect(int(cars.size()));
        for(size_t i=0;i<cars.size();++i) {
            auto& v=cars.at(i);
            auto level=reading?Detail::hidden:view->cars[i];
            enumeration(level,Detail::owner);
            if(reading) {
                v.service={};
                v.loose.clear();
                std::fill(v.sections.begin(),v.sections.end(),SectionState{});
                std::fill(v.condition.begin(),v.condition.end(),1.f);
                v.driving={}; v.clearRequest(); std::fill(v.occupants.begin(),v.occupants.end(),0);
                v.operatorIncapacitated=false; v.rpm=v.steer=0; v.park=false;
                v.body={}; v.body.pose.o=absent;
                v.panels={}; std::fill(v.wheels.begin(),v.wheels.end(),WheelState{}); v.turretYaw=0; v.running=false;
                for(auto& wheel:v.wheels) wheel.pose.o=absent;
            }
            if(level==Detail::hidden) continue;
            if(level==Detail::position) {field(v.body.pose.o);continue;}
            fields(v.body.pose,v.body.velocity,v.running,v.external,v.turretYaw);
            for(auto& p:v.panels) fields(p.amount,p.opened);
            for(int j=0;j<v.spec().count;++j) field(v.wheels[j].pose);
            damage(v,level==Detail::owner);
            auto& a=v.service;
            field(a.cargoLayout);
            int part=reading || view->serviceHost!=v.host?-1:view->servicePart;
            field(part);
            if(part>=0) {
                if(part>=int(v.sections.size())) throw Invalid{};
                unsigned mask=reading?0:view->allowedService;
                field(mask);
                if(reading) {a.offered=part;a.mask=mask;}
            }
            // A cable never reveals a hidden second vehicle or another worker.
            bool connected=a.line.point>=0 && (!a.line.porter || a.line.porter==host);
            if(!reading && connected && a.line.target)
                connected=view->cars.at(a.line.target-Truck::id)>=Detail::exterior;
            field(connected);
            if(connected) {
                auto& c=a.line;
                fields(c.point,c.porter,c.target,c.socket,c.fixed,c.length,c.reeling,c.bar,c.secured);
                if(c.point<0 || size_t(c.point)>=v.spec().service.points.size() || c.length<0 || c.length>200) throw Invalid{};
                if(reading && c.porter) c.porter=Store::player;
            }
            bool worker=a.job.actor==host;
            field(worker);
            if(worker) {
                fields(a.job.elapsed,a.job.duration,a.job.part);
                if(a.job.duration<=0 || a.job.elapsed<0 || a.job.elapsed>a.job.duration) throw Invalid{};
                if(reading) a.job.actor=Store::player;
            }
            bool inspecting=a.observer==host && a.reportTicks>0;
            field(inspecting);
            if(inspecting) {
                fields(a.inspected,a.reportTicks);
                if(a.inspected<0 || a.inspected>=int(v.sections.size())) throw Invalid{};
                if(reading) a.observer=Store::player;
                if(level!=Detail::owner) {
                    float& health=v.condition[a.inspected];
                    int severity=health<=0?0:health<.5f?1:health<1?2:3;
                    field(severity);
                    if(reading) health=severity/3.f;
                }
            }
            if(level==Detail::owner) fields(a.fuel,a.supply,a.charge,a.foam,a.kits);
            if(level!=Detail::owner) continue;
            fields(v.driving.owner,v.driving.generation,v.requestedBy,v.requestTicks,v.operatorIncapacitated,v.rpm,v.park,v.steer);
            if(reading) {
                v.driving.owner=wearer(v.driving.owner,host);
                v.requestedBy=wearer(v.requestedBy,host);
            }
            for(auto& occupant:v.occupants) {
                field(occupant);
                if(reading) occupant=wearer(occupant,host);
            }
        }
        expect(int(state.objects.size()));
        size_t index=0;
        for(auto& o:state.objects) {
            auto level=reading?Detail::hidden:view->objects[index++];
            enumeration(level,Detail::owner);
            if(reading) {
                o.center=absent; o.yaw=0; o.owner=0; o.revision=0;
                o.latched=o.locked=o.driving=o.lowering=o.secured=false;
            }
            if(level==Detail::hidden) continue;
            field(o.center);
            if(level==Detail::position) continue;
            int owner=reading?0:view->known(o.owner);
            fields(o.yaw,owner,o.revision,o.latched,o.locked,o.driving,o.lowering,o.secured);
            if(reading) o.owner=wearer(owner,host);
        }
        if(state.player.grasp.id< -1 || state.player.grasp.id>=int(state.objects.size())) throw Invalid{};
        auto& text=state.script.objective;
        int n=reading || !view->policy.objective?0:int(text.size());
        field(n);
        if(n<0 || n>4096) throw Invalid{};
        if(reading) text.resize(n);
        for(int i=0;i<n;++i) {int c=static_cast<unsigned char>(text[i]);field(c);if(reading) text[i]=char(c);}
    }
};
}
