// Compare V06–V08 draw preparation with the former Truck copy and rebuild.
// Exercise the same model and ordered transforms on both paths. This is a
// CPU fixture, independent of driver timing, physics and the Vulkan device.
#include "../../src/range/scene.hpp"
#include "../../src/range/vehicle_view.hpp"
#include <iostream>
using namespace top::range;

int main() {
    UtilityModel model(VehicleType::walk);
    std::cout<<"vehicles,workload,parts,old_us,new_us,old_transform_bytes,new_transform_bytes\n";
    for(int n:{1,5,20,50,150}) {
        std::vector<Truck> fleet;
        for(int i=0;i<n;++i)
            fleet.emplace_back(VehicleType::walk,Vec{float(i%15)*6,1,float(i/15)*8});
        std::vector<Truck> previous;
        std::vector<VehicleVisual> cache(n);
        std::vector<RigidDraw> reference,draws;
        std::vector<infantry::BodyVertex> mesh;
        std::vector<ParticleSprite> oldPoses,poses;
        for(auto name:{"fuel","one_wheel","all_wheels"}) {
            std::vector<double> before,after;
            size_t oldBytes=0,newBytes=0;
            for(int tick=0;tick<=100;++tick) {
                for(int i=0;i<n;++i) {
                    fleet[i].fuel-=.001;
                    if(*name=='a' || (*name=='o' && i==0)) {
                        for(auto& w:fleet[i].wheels) {
                            w.pose=w.pose.turn(.01f);
                            if(*name=='o') break;
                        }
                    }
                }
                auto start=profileStart();
                if(previous!=fleet) {
                    reference.clear();
                    mesh.clear();
                    for(auto& v:fleet) model.append(mesh,v,false,&reference);
                    previous=fleet;
                    if(tick) oldBytes+=reference.size()*sizeof(ParticleSprite);
                }
                double old=millisecondsSince(start);
                start=profileStart();
                bool changed=false;
                for(int i=0;i<n;++i) {
                    auto& c=cache[i];
                    if(!c.update(fleet[i],false,model.model.has_value())) continue;
                    c.deformed.clear();
                    c.parts.clear();
                    model.append(c.deformed,fleet[i],false,&c.parts);
                    changed=true;
                }
                if(changed) {
                    draws.clear();
                    for(auto& c:cache) draws.insert(draws.end(),c.parts.begin(),c.parts.end());
                }
                double current=millisecondsSince(start);
                if(!mesh.empty() || draws.size()!=reference.size()) throw std::runtime_error("Unexpected geometry");
                poses.clear();
                for(size_t j=0;j<draws.size();++j) {
                    auto& p=draws[j].pose;
                    if(draws[j].mesh!=reference[j].mesh || p!=reference[j].pose)
                        throw std::runtime_error("Stale draw");
                    poses.push_back({p.o,p.x,p.y,p.z,{-1,0,0}});
                }
                if(tick) {
                    before.push_back(old*1000);
                    after.push_back(current*1000);
                    size_t first=0,end=poses.size();
                    while(first<end && poses[first]==oldPoses[first]) ++first;
                    while(first<end && poses[end-1]==oldPoses[end-1]) --end;
                    newBytes+=(end-first)*sizeof(ParticleSprite);
                }
                oldPoses=poses;
            }
            std::sort(before.begin(),before.end());
            std::sort(after.begin(),after.end());
            std::cout<<n<<','<<name<<','<<draws.size()<<','<<before[50]<<','<<after[50]
                     <<','<<oldBytes/100<<','<<newBytes/100<<std::endl;
        }
    }
}
