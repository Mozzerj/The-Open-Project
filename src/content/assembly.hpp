// content.hpp uses this file to validate named mechanical connections and evaluate the unloaded bench.
// It uses catalog.hpp to resolve package dependencies, namespaces and preset inheritance.
#pragma once
#include "catalog.hpp"
#include <array>

namespace top::content {
struct Part {
    std::string id,type,mesh,role;
    int input=-1,starter=-1,parent=-1;
    float massKg{};
    float capacityAh{},initialAh{},startAh{},chargeA{};
    std::array<float,3> centre{},half{};
    float idle{},maximum{},ratio=1,torque{},idleBurn{},burn{},cold{},hot{},seconds{},litres{};
};
struct Assembly {
    std::vector<Part> parts; // Fuel and mechanical sources always precede consumers.
    std::map<std::string,int> indices;
    const Part& at(const std::string& key) const {return parts.at(indices.at(key));}
    // Attachments are independent of energy flow. Only damage events
    // need to walk this independent ownership tree.
    std::vector<int> branch(int root) const {
        check(root>=0 && size_t(root)<parts.size(),"Invalid section");
        std::vector<int> result;
        for(int i=0;i<int(parts.size());++i)
            for(int k=i;k>=0;k=parts[k].parent)
                if(k==root) {result.push_back(i);break;}
        return result;
    }
    static Assembly compile(const Record& record) {
        Assembly result;
        std::map<std::string,Record> nodes;
        for(auto& [field,v]:record.values) if(field.starts_with("part.")) {
            auto pos=field.find('.',5);
            check(pos!=field.npos && pos>5,record.id+" invalid part "+field);
            auto name=field.substr(5,pos-5);
            auto& node=nodes[name];
            node.id=record.id+"."+name;
            node.values[field.substr(pos+1)]=v;
        }
        check(!nodes.empty() && nodes.size()<=256,record.id+" needs 1 to 256 parts");
        std::set<std::string> active;
        std::map<std::string,std::vector<std::string>> providers;
        for(auto& [id,node]:nodes) providers[node.require("type")].push_back(id);
        auto visit=[&](auto& self,const std::string& name)->int {
            if(result.indices.contains(name)) return result.indices.at(name);
            check(nodes.contains(name),record.id+" missing part "+name);
            check(active.insert(name).second,record.id+" loop at "+name);
            auto& n=nodes.at(name);
            Part p;
            p.id=name; p.type=n.require("type"); p.mesh=n.get("mesh");
            if(p.type=="seat") p.role=n.require("role");
            auto value=[&](std::string k,double lo,double hi){return float(n.number(k,lo,hi));};
            for(int a=0;a<3;++a) {
                std::string k(1,"xyz"[a]);
                if(n.values.contains(k) || p.type=="seat" || p.type=="door" || p.type=="box" || p.type=="wheel")
                    p.centre[a]=value(k,-500,500);
                if(n.values.contains("hx") || n.values.contains("hy") || n.values.contains("hz") || p.type=="box" || p.type=="door")
                    p.half[a]=value("h"+k,.001,500);
            }
            std::string source;
            if(p.type=="battery") {
                p.capacityAh=value("capacity_ah",.01,100000);
                p.initialAh=value("charge_ah",0,p.capacityAh);
                p.startAh=value("start_ah",0,p.capacityAh);
                p.chargeA=value("charge_a",0,10000);
            } else if(p.type=="tank") p.litres=value("litres",.01,1000000);
            else if(p.type=="engine") {
                source="tank";
                p.idle=value("idle_rpm",1,100000);
                p.maximum=value("max_rpm",p.idle+1,200000);
                if(n.values.contains("thrust_n")) {
                    check(!n.values.contains("torque_nm") && record.get("motion")=="thrust",n.id+" expects thrust propulsion only");
                    value("thrust_n",1,1000000);
                } else p.torque=value("torque_nm",1,1000000);
                p.idleBurn=value("idle_lph",0,100000);
                p.burn=value("loaded_lph",p.idleBurn,100000);
                p.cold=value("ambient_c",-80,80);
                p.hot=value("operating_c",p.cold,2000);
                p.seconds=value("thermal_seconds",.1,86400);
            } else if(p.type=="transmission") {
                source="engine";
                p.ratio=value("ratio",.01,1000);
            } else if(p.type=="rotor" || p.type=="axle") source="transmission";
            else if(p.type=="wheel") source=record.get("motion")=="thrust" ? "landing_gear" : "axle";
            else if(p.type=="landing_gear") check(record.get("motion")=="thrust",n.id+" requires thrust propulsion");
            else check(p.type=="section" || p.type=="surface" || p.type=="rack" || p.type=="cooling" ||
                       p.type=="steering" || p.type=="brakes" || p.type=="ammunition" || p.type=="door" || p.type=="seat" || p.type=="box",n.id+" unsupported component "+p.type);
            static const std::map<std::string,std::set<std::string>> fields{
                {"tank",{"litres"}},{"battery",{"capacity_ah","charge_ah","start_ah","charge_a"}},{"engine",{"starter","idle_rpm","max_rpm","torque_nm","thrust_n","idle_lph","loaded_lph","ambient_c","operating_c","thermal_seconds"}},
                {"axle",{"radius_m","width_m","track_pitch_m","wheel_kg","pressure_kpa","reduced_kpa","brake_nm","parking_nm","second_steer_rad","low_ratio"}},
                {"surface",{"area_m2","slope","incidence_rad","stall_rad","induced","pitch_rad","roll_rad","yaw_rad","vertical","retained_area"}},
                {"landing_gear",{"width_m","wheel_kg","pressure_kpa","parking_nm"}},
                {"wheel",{"steer_rad","parking","drive_weight","radius_m","brake_nm","spring_mass_kg","retract_pitch_rad","retract_roll_rad","door_mesh","door_roll_rad","hinge_x","hinge_y","hinge_z"}},
                {"transmission",{"ratio","forward","reverse","downshift","upshift"}},{"seat",{"role","facing_rad"}},{"door",{"angle_rad"}},{"box",{"damage","colour","target"}}};
            static const std::set<std::string> common{"type","input","parent","mass_kg","slot","mesh","x","y","z","hx","hy","hz",
                "impact","exposure","armour","resistance","strength","ignition","resource","loss","heat","spread"};
            for(auto& [key,v]:n.values)
                check(common.contains(key) || (fields.contains(p.type) && fields.at(p.type).contains(key)),n.id+" unknown field "+key);
            if(!source.empty()) {
                auto input=n.get("input");
                if(input.empty()) {
                    auto& choices=providers[source];
                    check(choices.size()==1,n.id+" needs an explicit "+source+" input");
                    input=choices.front();
                }
                p.input=self(self,input);
                check(result.parts.at(p.input).type==source,n.id+" expects "+source);
            } else check(!n.values.contains("input"),n.id+" has no power input");
            if(p.type=="engine" && n.values.contains("starter")) {
                p.starter=self(self,n.require("starter"));
                check(result.parts.at(p.starter).type=="battery",n.id+" starter expects battery");
            }
            if(n.values.contains("mass_kg")) p.massKg=value("mass_kg",0,1000000);
            active.erase(name);
            int i=int(result.parts.size());
            result.indices.emplace(name,i);
            result.parts.push_back(p);
            return i;
        };
        for(auto& entry:nodes) visit(visit,entry.first);
        for(auto& [name,n]:nodes) if(n.values.contains("parent")) {
            auto parent=n.require("parent");
            check(result.indices.contains(parent),n.id+" missing parent "+parent);
            int i=result.indices.at(name);
            result.parts[i].parent=result.indices.at(parent);
            for(int k=result.parts[i].parent;k>=0;k=result.parts[k].parent)
                check(k!=i,n.id+" physical parent cycle");
        }
        return result;
    }
};
// An unloaded bench for checking component connections, not a flight model.
struct Bench {
    struct State { double rpm{},temperature{},litres{}; };
    std::vector<State> states;
    explicit Bench(const Assembly& a) {
        for(auto& p:a.parts) states.push_back({0,p.cold,p.litres});
    }
    void step(const Assembly& a,double throttle,double dt) {
        check(throttle>=0 && throttle<=1 && dt>0 && dt<=1,"Invalid bench inputs");
        for(size_t i=0;i<a.parts.size();++i) {
            auto& p=a.parts[i]; auto& s=states.at(i);
            if(p.input<0) continue;
            auto& in=states.at(p.input);
            if(p.type=="engine") {
                double use=(p.idleBurn+(p.burn-p.idleBurn)*throttle)*dt/3600;
                bool running=in.litres>0 && in.litres>=use;
                in.litres=std::max(0.,in.litres-use);
                s.rpm=running ? p.idle+throttle*(p.maximum-p.idle) : 0;
                s.temperature+=((running ? p.hot : p.cold)-s.temperature)*(1-std::exp(-dt/p.seconds));
            } else s.rpm=in.rpm/p.ratio;
        }
    }
};
}
