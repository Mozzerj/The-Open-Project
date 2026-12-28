// RangeState runs this local mission controller on the simulation clock.
// CrewStep owns doors and occupants. Actors and Care own movement and injury.
#pragma once
#include "mission_orders.hpp"
#include "care.hpp"

namespace top::range {
struct RescueDispatch {
    static float distance(Vec a,Vec b){return std::hypot(a.x-b.x,a.z-b.z);}
    static bool landed(const World& world,const Truck& v) {
        auto p=v.body.pose.o;
        return v.speed()<.35f && v.body.pose.y.y>.97f &&
            std::abs(p.y-world.support(p,p.y)-v.cabinLayout()->clearance)<.12f;
    }
    static void service(const ResponsePlan& plan,Truck& v) {
        if(v.running || v.rotor.speed>1 || distance(v.body.pose.o,plan.base)>plan.padRadius)return;
        if(v.function(2)>0)v.fuel=std::min<double>(v.spec().fuelLitres,v.fuel+plan.fuelRate*.01);
        if(v.function(v.spec().damage.battery)>0)
            v.chargeAh=std::min(v.spec().capacityAh,v.chargeAh+plan.chargeRate*.01f);
    }
    enum Phase { dispatch, outbound, deploy, walkOut, care, escort, recover, inbound, transfer, release, standby, failed };
    Phase phase=dispatch;
    int site=-1,stable{},timer{};
    unsigned sequence{};
    Care treatment;
    bool operator==(const RescueDispatch&) const=default;

    // Draw only at dispatch. Sites are authored landing clearings, not random
    // coordinates in open water or under tree cover. Do not repeat a call.
    void select(const ResponsePlan& plan,const World& w,const Soil& soil,int64_t tick) {
        if(site<0){site=0;sequence=plan.seed;return;}
        if(plan.sites.size()==1)return;
        float hour=w.daylight.sample(tick);
        std::array<float,128> weights{};
        float sum=0;
        for(int i=0;i<int(plan.sites.size());++i)if(i!=site){
            auto& a=plan.sites[i];
            bool wet=soil.weather.layout && soil.weather.air(a.point.x,a.point.z).precip>0;
            weights[i]=(wet?a.wetWeight:1.f)*((hour<6 || hour>=18)?a.nightWeight:1.f);
            sum+=weights[i];
        }
        sequence=1664525u*sequence+1013904223u;
        double draw=sequence*(double(sum)/4294967296.);
        for(int i=0;i<int(plan.sites.size());++i)if(weights[i]>0){
            site=i;
            if((draw-=weights[i])<0)break;
        }
    }
    // The shared navigation system handles the trip. Finish the last
    // metre by aligning with the seat and looking at the door handle.
    static Input approach(const Truck& v,int seat,const CharacterMotion& m,uint64_t revision) {
        Input cmd;
        auto& f=v.body.pose;
        auto mount=v.spec().seats[seat];
        Vec target{std::copysign(v.spec().halfWidth+1.f,mount.x),0,mount.z};
        Vec delta=f.point(target)-m.feet;
        const bool atDoor=std::hypot(delta.x,delta.z)<.36f;
        if(atDoor){
            auto door=v.cabinLayout()->doors[v.cabinLayout()->access[seat]].centre;
            door.z=mount.z;
            delta=f.point(door)-m.camera();
            float pitch=std::atan2(delta.y,std::hypot(delta.x,delta.z));
            cmd.my=std::clamp(int(std::round((m.pitch-pitch)/.0022f)),-30,30);
            cmd.use={{v.host,{},seat},Action::ride,revision};
        }
        float yaw=std::remainder(std::atan2(delta.x,-delta.z)-m.yaw,2*infantry::pi);
        cmd.mx=std::clamp(int(std::round(yaw/.0022f)),-30,30);
        if(!atDoor && std::abs(yaw)<.32f)cmd.keys=forward;
        return cmd;
    }

    void tick(const World& w,VehiclePhysics& fleet,infantry::Actors& actors,Inventory& kit,
              const Soil& soil,int64_t now,nav::Cache& cache,ai::Knowledge& data,
              std::vector<infantry::MotionOrder>& orders) {
        auto& plan=*w.response;
        auto& v=fleet.truck;
        auto& cue=v.guidance;
        auto report=[&](std::string_view label,Vec point){
            cue.target=point;
            if(label!=cue.label.data()){
                cue.label.fill(0);
                label.copy(cue.label.data(),cue.label.size()-1);
            }
        };
        if(phase==failed)return;
        if(!actors.active)return;
        const int medic=actors.get(plan.medic).host,patient=actors.get(plan.patient).host;
        const int door=v.cabinLayout()->access[plan.medicSeat];
        auto& panel=v.panels[door];
        auto order=[&](unsigned id,Input cmd){
            auto handle=actors.handle(id);
            for(auto& other:orders)if(other.target==handle)return;
            orders.push_back({handle,cmd});
        };
        auto use=[&](bool attendant,Action action){
            Input cmd;
            cmd.use={{v.host,{},attendant?plan.medicSeat:plan.patientSeat},action,kit.revision};
            order(attendant?plan.medic:plan.patient,cmd);
        };
        auto stop=[&](const char* reason){phase=failed;report(reason,plan.base);};
        bool down=landed(w,v);
        if(down)service(plan,v);
        if(phase==dispatch){
            if(site<0){
                if(v.occupants[plan.medicSeat] || actors.motion(medic).aboard())
                    return stop("MEDIC SEAT BUSY");
                MissionScript boarding;
                boarding.seats.push_back({int(plan.medic),0,plan.medicSeat});
                startCrew(boarding,actors,fleet,w);
            }
            if(actors.motion(patient).occupied())return stop("PATIENT BUSY");
            select(plan,w,soil,now);
            auto& call=plan.sites[site];
            Vec at=call.point;
            at.y=w.support(at,w.terrain.ground(at.x,at.z)+1.f);
            if(!w.clear(at,1.8f))return stop("SITE BLOCKED");
            actors.replaceLife(actors.handle(plan.patient).slot,at,kit);
            actors.actionPatient(patient).add({infantry::Part::forearm,1,{},{},0,call.injury,call.bleed,now});
            phase=outbound;stable=0;
            report(call.label,call.point);
        }
        if(!actors.patient(medic)->vitals.capabilities().hands() ||
           ((phase==outbound || phase>=inbound) && v.seat(medic)!=plan.medicSeat))
            return stop("MEDIC UNAVAILABLE");
        auto& casualty=*actors.patient(patient);
        if(phase!=standby && !casualty.vitals.awake())return stop("PATIENT CRITICAL");
        if(phase==standby){
            if(panel.opened && down)use(true,Action::shut);
            if(--timer<=0)phase=dispatch;
            return;
        }
        auto& call=plan.sites[site];
        bool home=phase==inbound || phase==transfer || phase==release;
        Vec target=home?plan.hospital:call.point;
        // The pilot chooses the landing site. Never send the crew walking
        // from the service or hospital pad while awaiting a departure.
        bool parked=down && v.driving.owner==Store::player;
        bool ready=parked && (home ? distance(v.body.pose.o,target)<=plan.padRadius :
            distance(v.body.pose.o,plan.base)>plan.padRadius &&
            distance(v.body.pose.o,plan.hospital)>plan.padRadius);
        auto walk=[&](unsigned id,Vec goal){
            auto i=actors.handle(id).slot;
            auto& settings=assets().perception.navigation;
            auto& profile=settings.profiles[settings.assignment[i]];
            auto& route=data.routes[i];
            Input cmd;
            auto motion=actors.motion(actors.get(id).host);
            // Do not ask a terrain tile to route through the aircraft.
            // Approach the two front corners in order on a side change.
            auto pos=v.local(motion.feet),dest=v.local(goal);
            float side=std::copysign(1.f,dest.x);
            float edge=v.spec().halfWidth+1.4f;
            float nose=v.spec().halfLength+1.6f;
            if(std::abs(dest.x)<edge-.55f && std::abs(dest.z)>nose && std::abs(pos.z)<nose-.5f){
                goal=v.body.pose.point({std::copysign(edge,pos.x),0,std::copysign(nose,dest.z)});
            }else if(pos.z<-nose+.5f && std::abs(pos.x)<edge-.55f && std::abs(dest.x)>v.spec().halfWidth){
                goal=v.body.pose.point({side*edge,0,-nose});
            }else if(pos.x*side<edge-.55f && dest.z<nose-.5f && std::abs(dest.x)>v.spec().halfWidth &&
                     (pos.x*side<=0 || pos.z>nose-.5f)){
                bool cross=pos.z>nose-.5f || pos.x*side>=0;
                goal=v.body.pose.point({cross?side*edge:-side*edge,0,nose});
            }
            nav::follow(cache,w,profile,route,motion,goal,cmd,now,data.routes,i);
            if(route.status==nav::Status::moving && std::string_view(cue.label.data())=="ROUTE BLOCKED")
                report(phase==walkOut?"MEDIC EN ROUTE":phase==escort?"ESCORTING":"BOARDING",target);
            if(route.status==nav::Status::failed){
                report("ROUTE BLOCKED",goal);
                if(now-route.progress>profile.timeout+profile.retry)route.status=nav::Status::idle;
            }
            order(id,cmd);
        };
        if(phase==release && v.seat(patient)<0){
            // Hospital returns the expended dressing to its original slot.
            // Reuse that slot so long shifts cannot grow the inventory.
            kit.replenishMedical(treatment.supply,treatment.origin);
            treatment={};
            ++cue.delivered;
            phase=standby;timer=plan.interval;
            report("HANDOVER OK",plan.base);
            use(true,Action::shut);
            return;
        }
        if(phase==deploy && v.seat(medic)<0){
            phase=walkOut;
            report("MEDIC EN ROUTE",target);
        }
        if(phase==walkOut || phase==care){
            auto from=actors.motion(medic).feet,to=actors.motion(patient).feet;
            if(infantry::length(from-to)>plan.reach){
                phase=walkOut;
                treatment={};
                walk(plan.medic,to);
                return;
            }
            phase=care;
            report("MEDIC TREATING",target);
            if(casualty.vitals.bleeding>0){
                if(!treatment.active()){
                    auto siteId=infantry::siteOf(casualty.wounds.front());
                    treatment.begin({{patient,siteId},Action::dress,kit.revision},casualty,kit,medic);
                    if(!treatment.active())return stop("NEED DRESSING");
                }
                if(--treatment.remaining>0)return;
                if(!actors.treat(treatment.current,treatment.wound,kit,treatment.supply,treatment.origin))
                    return stop("CARE INTERRUPTED");
            }
            phase=escort;
            report("ESCORTING",target);
        }
        if(phase==escort || phase==recover){
            if(!parked){report("LAND FOR CREW",actors.motion(medic).feet);return;}
            if(!panel.opened){
                // Crew outside cannot operate the door remotely.
                report("OPEN REAR DOOR",actors.motion(medic).feet);
                return;
            }
            if(panel.amount<.99f)return;
            auto board=[&](unsigned id,int host,int seat){
                if(v.occupants[seat]){report("SEAT BLOCKED",target);return;}
                auto m=actors.motion(host);
                auto mount=v.spec().seats[seat];
                mount.x=std::copysign(v.spec().halfWidth+1.f,mount.x);
                auto doorPoint=v.body.pose.point(mount);
                if(distance(m.feet,doorPoint)>1.6f)walk(id,doorPoint);
                else order(id,approach(v,seat,m,kit.revision));
            };
            // The medic leads. Leave room for the turn after treatment
            // and wait for the patient before passing through the door.
            if(v.seat(medic)!=plan.medicSeat){
                auto lead=actors.motion(medic).feet,follow=actors.motion(patient).feet;
                float gap=distance(lead,follow);
                if(gap<plan.wait)board(plan.medic,medic,plan.medicSeat);
                if(gap>plan.spacing)walk(plan.patient,lead);
                return;
            }
            if(v.seat(patient)!=plan.patientSeat){
                phase=recover;
                report("BOARDING",target);
                board(plan.patient,patient,plan.patientSeat);
                return;
            }
            use(true,Action::shut);
            phase=inbound;stable=0;
            report("HOSPITAL",plan.hospital);
            return;
        }
        if(!ready){
            stable=0;
            if(phase==deploy || phase==transfer || phase==release){
                phase=home?inbound:outbound;
                report("LAND AND HOLD",target);
            }
            return;
        }
        if(stable<plan.settle){++stable;return;}
        if(phase==outbound || phase==inbound){
            phase=home?transfer:deploy;
            timer=plan.unload;
            report(home?"HANDOVER":"MEDIC EXITING",target);
        }
        if(!panel.opened){use(true,Action::swing);return;}
        if(panel.amount<.99f)return;
        if(phase==deploy){
            use(true,Action::leave);
        }else if(phase==release || --timer<=0){
            if(v.seat(patient)!=plan.patientSeat)return stop("PATIENT MISSING");
            phase=release;
            use(false,Action::leave);
        }
    }
};
} // namespace top::range
