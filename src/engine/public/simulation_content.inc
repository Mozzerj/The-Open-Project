// Included in the public mission compiler after resource path validation.
// Resolve package-defined responses once, before the world or its workers start.
inline sim::Stage simulationStage(const Catalog& c,const Record& m,const std::string& field){
    auto key=field.substr(11);
    key.resize(std::min(key.size(),key.find('.')));
    for(int i=0;i<sim::count;++i)if(sim::contracts[i].name==key){
        if(m.get(field)!="native"){
            auto& p=c.link(m,field,"simulation_provider");
            check(p.get("contract")==key && p.get("api")=="1",m.id+" expected "+key+" API 1 for "+field);
            c.link(p,"program","resource");
        }
        return sim::Stage(i);
    }
    throw std::runtime_error(m.id+" unknown simulation stage "+field);
}
struct SimulationCompiler {
    std::shared_ptr<sim::Plan> plan;
    std::map<std::string,sim::Curve> curves;
    std::map<std::string,size_t> decisions;
    std::map<std::string,std::map<sim::Stage,sim::Curve>> overrides;
    std::set<std::string> used;
    SimulationCompiler(const Catalog& c,const Record& m){
        size_t budget=1024*1024;
        for(auto& [field,id]:m.values)if(field.starts_with("simulation.")){
            auto stage=simulationStage(c,m,field);
            auto scope=field.substr(11+sim::contracts[stage].name.size());
            if(!plan)plan=std::make_shared<sim::Plan>();
            plan->mix(field);plan->mix(id);
            if(id!="native" && !curves.contains(id) && !decisions.contains(id)){
                check(curves.size()+decisions.size()+size_t(!plan->flight.id.empty())<64,m.id+" too many simulation programs");
                auto& p=c.records.at(id);
                fs::path path=resource(c,p,"program");
                bool wasm=path.extension()==".wasm";
                check(wasm || path.extension()==".js",id+" requires .js or .wasm");
                auto n=fs::file_size(path);
                check(n && n<=65536 && n<=budget,id+" simulation source exceeds limit or empty");
                budget-=n;
                sim::Program code{id,std::string(size_t(n),'\0'),wasm};
                std::ifstream f(path,std::ios::binary);
                check(bool(f.read(code.source.data(),std::streamsize(n))),id+" unreadable simulation program");
                if(!wasm){
                    // Git checkouts may use CRLF. Leave every byte of Wasm untouched.
                    for(size_t pos=0;(pos=code.source.find("\r\n",pos))!=std::string::npos;)code.source.erase(pos,1);
                }
                plan->mix(code.source);
                auto vm=sim::open(code);
                if(stage==sim::trajectory){
                    sim::Row probe{0,0,1,0,0,0,0,0};
                    vm->run({&probe,1});
                    check(probe[7]==1 && probe[0]*probe[0]+probe[1]*probe[1]+probe[2]*probe[2]<=1e8,id+" trajectory must mark completed rows");
                    plan->flight=std::move(code);
                }else if(stage==sim::decision){
                    sim::Row test{};
                    test[7]=-1;
                    vm->run({&test,1});
                    check(test[7]==0 && std::abs(test[6])<=1e9,id+" must choose duty for an empty decision");
                    decisions[id]=plan->decisions.size()+1;
                    plan->decisions.push_back(std::move(code));
                }else{
                    auto curve=sim::sample(*vm,stage,id);
                    plan->mix(std::string_view(reinterpret_cast<const char*>(curve->y.data()),sizeof(curve->y)));
                    curves.emplace(id,std::move(curve));
                }
            }
            int actor=0;
            if(scope.starts_with(".actor.") && stage<=sim::hearing){
                auto begin=scope.data()+7,end=scope.data()+scope.size();
                auto parsed=std::from_chars(begin,end,actor);
                check(parsed.ec==std::errc{} && parsed.ptr==end && actor>0 && scope.substr(7)==std::to_string(actor),field+" invalid actor");
            }else if(!scope.empty()){
                check(stage>=sim::drive && stage<=sim::fuel && (scope.starts_with(".type.") || scope.starts_with(".vehicle.")),field+" invalid scope");
                overrides[scope][stage]=id=="native"?nullptr:curves.at(id);
                continue;
            }
            if(stage==sim::trajectory)continue;
            if(stage==sim::decision)plan->choice[actor]=id=="native"?0:decisions.at(id);
            else if(actor){
                plan->actors[actor][stage]=id=="native"?nullptr:curves.at(id);
                if(id=="native")plan->native[actor][stage]=true;
            }
            else plan->defaults[stage]=id=="native"?nullptr:curves.at(id);
        }
    }
    void vehicle(VehicleSpec& spec,const std::string& type,const std::string& slot){
        if(!plan)return;
        sim::Set set{};
        for(int i=sim::drive;i<=sim::fuel;++i)set[i]=plan->defaults[i];
        for(auto& key:{".type."+type,".vehicle."+slot})if(auto it=overrides.find(key);it!=overrides.end()){
            used.insert(key);
            for(auto& [stage,curve]:it->second)set[stage]=curve;
        }
        if(std::any_of(set.begin(),set.end(),[](auto& p){return bool(p);}))spec.responses=std::make_shared<const sim::Set>(std::move(set));
    }
    template<class Cast> void finish(const Cast& cast,bool enabled) const {
        if(!plan)return;
        check(plan->flight.id.empty() || !plan->defaults[sim::drag],"Choose trajectory or drag, not both");
        for(auto& [key,set]:overrides)check(used.contains(key),"No vehicle matches "+key);
        auto validate=[&](int id){check(!id || std::any_of(cast.begin(),cast.end(),[&](auto& a){return int(a.id)==id;}),"Unknown simulation actor "+std::to_string(id));};
        for(auto& [id,set]:plan->actors)validate(id);
        for(auto& [id,key]:plan->choice){validate(id);check(!key || enabled,"Simulation decision requires enabled AI decisions");}
    }
};
