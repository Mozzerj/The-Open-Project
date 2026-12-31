// FW05 headless regression. Load the public airframe and use the ordinary
// damage graph and wing solver to isolate separation from pilot corrections.
#include "../src/range/content.hpp"
#include "../src/range/fixed_wing.hpp"
#include <iostream>

using namespace top::range;
using top::content::check;
namespace {
float flat(int,int){return 0;}

// The child has the visual and aerodynamic binding. Its parent owns the
// mass and hit box, so losing both must yield just one physical body.
void detach(Truck& v,const std::string& root,const std::string& child,float kg) {
    const auto& damage=v.spec().damage;
    int part=damage.index(root),surface=damage.index(child);
    check(part>=0 && surface>=0 && damage.zones[surface].parent==part,"Bad binding for "+root);
    auto centre=damage.zones[part].centre;
    auto point=v.body.pose.point(centre);
    auto velocity=v.body.velocity+infantry::cross(v.body.spin,point-v.body.pose.point(v.centre));
    auto moment=v.centre*v.mass;
    auto count=v.loose.size();
    float mass=v.mass;
    auto hit=[&] {
        int index=-1;
        v.trace(point+Vec{0,1,0},{0,-1,0},2,0,index);
        return index;
    };
    check(hit()==part,"Missing attached collision for "+root);
    check(v.impact(part,1)>0 && v.missing(part) && v.missing(surface) && v.validPieces(),
          "Failed branch separation for "+root);
    check(v.impact(part,1)==0 && v.loose.size()==count+1,"Duplicate separation for "+root);
    auto& piece=v.loose.back();
    check(piece.root==part && piece.kg==kg && v.mass==mass-kg &&
          infantry::length(moment-v.centre*v.mass-centre*kg)<.005f,"Mass transfer for "+root);
    check(piece.body.pose.o==point && piece.body.spin==v.body.spin &&
          infantry::length(piece.body.velocity-velocity)<.0001f,"Inherited motion for "+root);
    check(hit()==-2-part,"Debris did not own the hit box for "+root);
    piece.body.pose.o.y-=10;
    check(hit()==-1,"Hull still blocks the separated area of "+root);
}

void compare(const World& world,const std::shared_ptr<const VehicleSpec>& spec,bool mirror) {
    Truck intact(VehicleType::direct,{},spec);
    intact.flight.retraction=1;
    intact.body.velocity={0,0,100};
    intact.body.spin={.2f,-.11f,.03f};
    Truck wing=intact;
    detach(wing,mirror?"flaperon_right":"flaperon_left",mirror?"lifting_left":"lifting_right",52);
    Truck both=wing;
    detach(both,mirror?"stabilator_left":"stabilator_right",mirror?"pitch_right":"pitch_left",110);
    check(both.loose.size()==2 && intact.loose.empty(),"Separation leaked across aircraft");

    // At zero angle of attack and sea level the study is in the linear
    // regime. Express roll about the same origin despite the moving CG.
    auto sample=[&](Truck v,DriveInput command) {
        v.body.spin={};
        v.flight.elevator=command.elevator;
        v.flight.aileron=command.aileron;
        auto load=wingLoads(v,command,world);
        load.moment=load.moment+infantry::cross(v.centre,load.force);
        return load;
    };
    constexpr float q=.5f*1.225f*100*100;
    const float side=mirror?-1.f:1.f;
    for(float roll:{0.f,.4f,-.4f}) for(float pitch:{0.f,.25f,-.25f}) {
        DriveInput command{.elevator=pitch,.aileron=roll};
        auto a=sample(intact,command),b=sample(wing,command),c=sample(both,command);
        // The lost flaperon leaves 90% of the neutral panel and no
        // deflection. The opposite stabilator takes its entire load away.
        float flap=q*15*5*(.055f*.1f+side*.055f*roll);
        float tail=q*3.5f*3.8f*(-.01f-.30f*pitch);
        check(std::abs(a.force.y-b.force.y-flap)<.05f &&
              std::abs(a.moment.z-b.moment.z-side*2.30f*flap)<.1f,"Flaperon lift or control");
        check(std::abs(b.force.y-c.force.y-tail)<.05f &&
              std::abs(b.moment.z-c.moment.z+side*1.45f*tail)<.1f,"Opposite tail lift or control");
    }
    auto a=sample(intact,{}),b=sample(wing,{}),c=sample(both,{});
    check(std::abs(a.moment.z)<.1f && std::abs(b.moment.z)>5000 &&
          std::abs(c.moment.x-b.moment.x)>3000,"Missing roll or pitch imbalance");
    std::cout<<(mirror?"right/left":"left/right")<<" neutral lift_N "<<a.force.y<<" "<<b.force.y
             <<" "<<c.force.y<<" roll_Nm "<<a.moment.z<<" "<<b.moment.z<<" "<<c.moment.z
             <<" mass_kg "<<intact.mass<<" "<<wing.mass<<" "<<both.mass<<'\n';
}
}
int main(int argc,char** argv) try {
    check(argc==2,"Expected staged core manifest");
    std::filesystem::path manifest(argv[1]);
    top::content::Catalog catalog;
    catalog.load(manifest);
    for(auto& path:top::content::manifests(manifest.parent_path()/"Packages")) catalog.load(path);
    catalog.compile();
    auto spec=std::make_shared<const VehicleSpec>(data::vehicle(catalog.records.at("flightstudy.f16c"),false));
    check(spec->wing && spec->damage.mode==DamageMode::components,"Expected damageable fixed wing");
    World world(Terrain{flat,256});
    compare(world,spec,false);
    compare(world,spec,true);
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
