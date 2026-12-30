// Public simulation contract shared by content compilation, authority and mod kernels.
// Normalised responses compile once. Only live batches retain a runtime in a session.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace top::range::sim {
enum Stage { decision,sight,hearing,travel,snow,bleeding,exertion,recoil,drag,drive,lift,damage,repair,winch,fuel,trajectory,count };
struct Contract {std::string_view name; float limit;};
inline constexpr Contract contracts[count]{
    {"decision",5},{"sight",1},{"hearing",1},{"travel",8},{"snow",1},{"bleeding",4},
    {"exertion",1},{"recoil",.1f},{"drag",1},{"drive",1},{"lift",2},{"damage",4},
    {"repair",4},{"winch",2},{"fuel",4},{"trajectory",0}
};
struct Program {
    std::string id,source;
    bool wasm{};
};
// Rows have eight doubles. Cell seven is always an output. Providers get a copy.
using Row=std::array<double,8>;
struct Kernel {
    virtual ~Kernel()=default;
    virtual void run(std::span<Row>)=0;
};
std::unique_ptr<Kernel> open(const Program&);
struct Response {
    static constexpr int intervals=256;
    std::array<float,intervals+1> y;
    float operator()(float x) const {
        if(!std::isfinite(x))return 0;
        float u=std::clamp(x,0.f,1.f)*intervals;
        int i=std::min(int(u),intervals-1);
        return y[i]+(y[i+1]-y[i])*(u-i);
    }
};
using Curve=std::shared_ptr<const Response>;
using Set=std::array<Curve,count>;
struct Plan {
    Set defaults{};
    std::map<int,Set> actors;
    std::map<int,std::array<bool,count>> native;
    Program flight;
    std::vector<Program> decisions;
    std::map<int,size_t> choice;
    std::uint64_t fingerprint=14695981039346656037ull;
    void mix(std::string_view s){
        for(unsigned char c:s) fingerprint=(fingerprint^c)*1099511628211ull;
        fingerprint*=1099511628211ull;
    }
    const Response* get(Stage stage,int actor=0) const {
        if(actor && !actors.empty()){
            auto bypass=native.find(actor);
            if(bypass!=native.end() && bypass->second[stage])return nullptr;
            auto it=actors.find(actor);
            if(it!=actors.end() && it->second[stage])return it->second[stage].get();
        }
        return defaults[stage].get();
    }
};
inline Curve sample(Kernel& vm,Stage key,const std::string& id){
    auto curve=std::make_shared<Response>();
    std::array<Row,Response::intervals+1> rows{};
    for(size_t i=0;i<rows.size();++i) {
        rows[i][0]=double(i)/Response::intervals;
        rows[i][7]=-1;
    }
    vm.run(rows);
    for(size_t i=0;i<rows.size();++i){
        auto y=rows[i][7];
        if(!(y>=0 && y<=contracts[key].limit))throw std::runtime_error(id+" invalid response at sample "+std::to_string(i));
        curve->y[i]=float(y);
    }
    return curve;
}
}

namespace top::range::sim {
// A session owns scratch rows and isolated module instances. Keep partial output
// private. A failed authority cannot resume with the default behaviour.
struct SimulationBatches {
    struct Batch {
        std::unique_ptr<Kernel> vm;
        std::vector<Row> rows;
        std::vector<size_t> slots;
        std::string id;
    };
    std::vector<Batch> batches;
    std::vector<size_t> assignment;
    std::vector<int> result;
    std::vector<double> memory;
    std::unique_ptr<Kernel> trajectoryVM;
    std::vector<Row> projectiles;
    std::string fault,trajectoryName;
    template<class Ids> SimulationBatches(const Plan& plan,const Ids& ids){
        for(auto& p:plan.decisions)batches.push_back({open(p),{},{},p.id});
        for(auto id:ids){
            auto it=plan.choice.find(int(id));
            if(it==plan.choice.end())it=plan.choice.find(0);
            assignment.push_back(it==plan.choice.end()?0:it->second);
        }
        if(!plan.flight.id.empty()){
            trajectoryName=plan.flight.id;
            trajectoryVM=open(plan.flight);
        }
        if(!batches.empty()){
            result.resize(ids.size(),-1);
            memory.resize(ids.size());
            std::vector<size_t> sizes(batches.size());
            for(auto n:assignment)if(n)++sizes[n-1];
            for(size_t i=0;i<sizes.size();++i){
                batches[i].rows.reserve(sizes[i]);batches[i].slots.reserve(sizes[i]);
            }
        }
    }
    // Game-owned collision tracing consumes validated velocities in the original order.
    void integrate(){
        if(!fault.empty())throw std::runtime_error(fault);
        try{
            for(size_t i=0;i<projectiles.size();i+=1024)
                trajectoryVM->run(std::span<Row>(projectiles).subspan(i,std::min<size_t>(1024,projectiles.size()-i)));
            for(auto& row:projectiles)
                if(row[7]!=1 || !(row[0]*row[0]+row[1]*row[1]+row[2]*row[2]<=1e8))
                    throw std::runtime_error(trajectoryName+" invalid velocity or missing completion flag");
        }catch(const std::exception& e){fault=e.what();throw;}
    }
    void clear(){
        if(!fault.empty())throw std::runtime_error(fault);
        std::fill(result.begin(),result.end(),-1);
        for(auto& b:batches){b.slots.clear();b.rows.clear();}
    }
    void push(size_t i,const Row& row){
        auto& b=batches.at(assignment.at(i)-1);
        b.rows.push_back(row);b.rows.back()[6]=memory[i];b.slots.push_back(i);
    }
    void run(){
        try{
            for(auto& b:batches){
                for(size_t i=0;i<b.rows.size();i+=1024)
                    b.vm->run(std::span<Row>(b.rows).subspan(i,std::min<size_t>(1024,b.rows.size()-i)));
                for(auto& row:b.rows){
                    auto task=row[7];
                    if(!(std::abs(row[6])<=1e9 && task>=0 && task<=5 && task==int(task)))throw std::runtime_error(b.id+" invalid decision");
                }
            }
            for(auto& b:batches)for(size_t i=0;i<b.rows.size();++i){
                result[b.slots[i]]=int(b.rows[i][7]);
                memory[b.slots[i]]=b.rows[i][6];
            }
        }catch(const std::exception& e){fault=e.what();throw;}
    }
};
}
