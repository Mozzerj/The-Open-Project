// The client and lighting tests prepare visible meshes, lighting and overlays here.
// The chosen OpenGL or Vulkan backend draws the same frame description.
#pragma once
#ifdef TOP_VULKAN
#include "vulkan_renderer.hpp"
#else
#include "renderer.hpp"
#endif
#include "queries.hpp"
#include "first_person.hpp"
#include "effects.hpp"
#include "projectiles.hpp"
#include "loose_view.hpp"
#include "object_view.hpp"
#include "vehicle_view.hpp"
#include "soil_view.hpp"

namespace top::range {
// A single owner prepares all view-independent work before either projection.
class Presentation {
    const World& world;
    const Sight& geometry;
    infantry::Model patrol{true},guard{false};
    infantry::FirstPerson body{patrol};
    std::uint64_t lastWorld{},lastRevision{};
    std::vector<infantry::BodyVertex> actors,local;
    std::uint64_t revision{};
    std::size_t bodyVertices{};
    Inventory lastKit;
    Objects lastObjects;
    SoilView soilView;
    std::vector<RigidDraw> rigid;
    unsigned modelVersion{};
    std::optional<Truck> lastVehicle;
    std::optional<UtilityModel> vehicleModel;
    std::vector<UtilityModel> extraModels;
    std::vector<Truck> previousExtras;
    std::vector<Mesh> models;
    DynamicMesh portrait;
    std::uint64_t portraitVersion{};
    std::array<unsigned,7> supports{};
    bool distant{};
    VehicleType modelType{};
    Effects effects;
    std::unique_ptr<island::Landscape> landscape;
    Renderer primary;
    std::unique_ptr<Renderer> secondary;
    Renderer* active=&primary;
    bool rotate{};
public:
    template<class Resolver>
    Presentation(Resolver resolve,const World& level,const Sight& sight,const Mesh& mesh)
        : Presentation(resolve,level,sight,mesh,BindingScope(level.definitions())) {}
private:
    template<class Resolver>
    Presentation(Resolver resolve,const World& level,const Sight& sight,const Mesh& mesh,BindingScope&&)
        : world(level),geometry(sight),primary(resolve,mesh,level.forest) {
        if(level.terrain.streamed) landscape=std::make_unique<island::Landscape>();
        if(level.vehicles) {
            modelType=level.initialVehicle.type;
            vehicleModel.emplace(modelType,assets(),&level.initialVehicle.spec());
            if(level.spawns) for(auto& v:*level.spawns)
                extraModels.emplace_back(v.type,assets().fleet.at(extraModels.size()),&v.spec());
        }
#ifdef TOP_VULKAN
        if(resolve->surface) secondary=std::make_unique<Renderer>(resolve,mesh,level.forest,&primary);
#endif
    }

public:
    void draw(const Player& p,int width,int height,bool pip=true,WeaponView gun={},
              const Score& score={},bool review=false,infantry::BodyView view={},
              bool showBody=true,ContactView contacts={},
              const Inventory* kit=nullptr,const Projectiles* flight=nullptr,ObjectView objects={},const Truck* vehicle=nullptr,const Soil* soil=nullptr,
              Lighting lighting={},std::span<const Truck> extras={},std::span<const Streak> others={}) {
        if(width<=0 || height<=0) return;
        BindingScope scope(world.definitions());
        if(rotate) {
            active=active==&primary ? secondary.get() : &primary;
            rotate=false;
        }
        auto beginPrepare=profileStart();
        bool present=!view.bodies.empty();
        bool changed=present ? view.world!=lastWorld || view.revision!=lastRevision || !bodyVertices :
                               bodyVertices!=0;
        // A stationary pickup should not invalidate a frozen actor buffer.
        static const Inventory emptyKit(true);
        const auto& current=kit ? *kit : emptyKit;
        bool gearChanged=!current.sameGround(lastKit);
        if(changed) {
            actors.clear();
            for(const auto& actor:view.bodies) {
                const auto& model=actor.role==infantry::Role::patrol ? patrol : guard;
                soldierModel(actors,model,actor,current,body.undershirt);
            }
            lastWorld=view.world;
            lastRevision=view.revision;
            bodyVertices=actors.size();
        }
        bool moved=!std::equal(objects.begin(),objects.end(),lastObjects.begin(),lastObjects.end());
        bool vehicleChanged=vehicle ? !lastVehicle || *vehicle!=*lastVehicle : lastVehicle.has_value();
        bool nextDistant=vehicle && vehicle->spec().walkable && !p.observing && p.aim<.1f &&
            infantry::length(p.camera()-vehicle->body.pose.o)>(distant ? 48.f : 56.f);
        moved|=!std::equal(extras.begin(),extras.end(),previousExtras.begin(),previousExtras.end());
        moved|=vehicleChanged || nextDistant!=distant;
        distant=nextDistant;
        std::vector<RigidDraw>* draws=nullptr;
#ifdef TOP_VULKAN
        draws=&rigid;
#endif
        {
            ScopeTime timer{workStats.soil};
            if(soilView.update(soil,p.camera()) && !draws) moved=true;
        }
        if(changed || moved || gearChanged) {
            rigid.clear();
            actors.resize(bodyVertices);
            if(kit) groundModels(actors,*kit);
            if(models.size()!=objects.size()) {
                models.clear();
                for(auto& o:objects) models.push_back(objectModel(o));
            }
            for(std::size_t i=0;i<objects.size();++i) infantry::appendSection(actors,models[i],objects[i].frame());
            if(vehicle) {
                if(!vehicleModel || modelType!=vehicle->type) {
                    modelType=vehicle->type;
                    vehicleModel.emplace(modelType);
                    ++modelVersion;
                }
                vehicleModel->append(actors,*vehicle,distant,draws);
                lastVehicle=*vehicle;
            } else lastVehicle.reset();
            for(size_t i=0;i<extras.size();++i) extraModels.at(i).append(actors,extras[i],false,draws);
            // Draw a light ribbon for slack. The solver only needs the two ends.
            auto cable=[&](const Truck& car) {
                auto& c=car.service.line;
                if(c.point<0 || c.secured) return;
                Vec a=car.attachment(c.point),d=c.fixed-a;
                float length=infantry::length(d);
                if(length<.01f) return;
                float sag=c.bar?0:std::clamp(c.length-length,0.f,.65f);
                Vec side=infantry::cross(d,Vec{0,1,0});
                if(infantry::length(side)<.001f) side={1,0,0};
                side=infantry::unit(side)*(c.bar?.046f:.014f);
                auto add=[&](Vec p){actors.push_back({p,{.11f,.105f,.09f},0,p});};
                auto seg=[&](Vec from,Vec to,Vec width) {
                    for(auto p:{from-width,from+width,to+width,to+width,to-width,from-width}) add(p);
                };
                Vec start=a;
                for(int n=1;n<=8;++n) {
                    float t=n/8.f;
                    Vec end=a+d*t-Vec{0,4*sag*t*(1-t),0};
                    seg(start,end,side);
                    seg(start,end,infantry::cross(side,infantry::unit(d)));
                    start=end;
                }
            };
            if(vehicle) cable(*vehicle);
            for(auto& other:extras) cable(other);
            previousExtras.assign(extras.begin(),extras.end());
            if(moved) lastObjects.assign(objects.begin(),objects.end());
            if(!draws) for(auto& s:soilView.sections) actors.insert(actors.end(),s.mesh.begin(),s.mesh.end());
            lastKit=current;
        }
        if(changed || moved || gearChanged) ++revision;
        float distance=-1;
        if(p.observing)
            distance=Queries{world,geometry,view,objects,vehicle,soil,extras}.trace(p.camera(),p.look(),500,.08f).distance;
        local.clear();
        int lower=showBody && !p.observing ? body.build(patrol,world,p,gun.reload,local,gun.showMagazine,gun.fittings,kit) : 0;
        using Vertices=std::span<const infantry::BodyVertex>;
        EffectFrame empty;
        Headlamps lamps;
        std::array<const Truck*,64> sources{};
        size_t count=0;
        if(vehicle && vehicle->running) sources[count++]=vehicle;
        for(auto& v:extras) if(v.running && count<sources.size()) sources[count++]=&v;
        if(count>Headlamps::capacity) {
            auto distanceToEye=[&](auto v){return infantry::length(v->body.pose.o-p.camera());};
            std::partial_sort(sources.begin(),sources.begin()+Headlamps::capacity,sources.begin()+count,
                [&](auto a,auto b){return distanceToEye(a)<distanceToEye(b);});
        }
        for(size_t i=0;i<count;++i) lamps.add(*sources[i]);
        Vec flow=assets().wind;
        if(soil && soil->weather.layout) {
            lighting.conditions(soil->weather);
            auto air=soil->weather.air(p.camera().x,p.camera().z);
            flow={air.windX,0,air.windZ};
            lighting.exposure*=1-.2f*air.cloud;
        }
        lighting.waves={float(std::fmod(contacts.tick*.01*assets().ripple,2*std::numbers::pi)),assets().waterAbsorption,assets().foam};
        lighting.azimuth=world.daylight.azimuth;
        lighting.exposure*=assets().exposure;
        const island::Pages* scenery=nullptr;
        if(landscape) {
            float zoom=p.observing ? Player::zoom : 1+p.sightAlignment()*.55f;
            scenery=&landscape->update(p.camera(),p.gaze(),p.earAxis(),float(width)/height,
                                      height/1.24f,assets().landscapeRange,assets().landscapePixels,zoom,soil,
                                      p.observing && pip ? 1+p.sightAlignment()*.55f : 0.f);
        }
        auto& particles=contacts.stream ? effects.update(contacts,&world.terrain,flow,objects,vehicle,extras) : empty;
        auto streak=[&](const Streak& t) {
            particles.luminous(t.tip,t.segment,assets().emitters.round(t.profile),t.fade);
        };
        if(flight) flight->streaks(streak);
        for(auto& t:others) streak(t);
        auto fire=[&](const Truck& truck) {
            for(int i=0;i<int(truck.sections.size());++i) if(float amount=truck.sections[i].fire) {
                Vec point=truck.sectionFrame(i).o;
                for(int j=0;j<6;++j) {
                    float age=std::fmod(float(contacts.tick%180)*.01f+j*.3f,1.8f);
                    float size=.18f+age*.35f;
                    particles.particles.push_back({point+Vec{0,.4f+age,0}+flow*(age*.15f),
                        {.4f,.2f,.5f},{0,1,0},{size,size,amount*(1-age/1.8f)},
                        {float(ParticleKind::smoke),age,0}});
                }
            }
        };
        if(vehicle) fire(*vehicle);
        for(auto& other:extras) fire(other);
        if(soil) particles.snowfall(soil->weather,p.camera(),contacts.tick,assets().snowflakes);
        workStats.prepare=millisecondsSince(beginPrepare);
        ScopeTime timer{workStats.record};
        active->draw({p,gun,score,pip,review,float(bearing(p.yaw)),distance,
                       Vertices(actors),local,revision,lower,
                       particles,lighting,lamps,rigid,soilView.sections,modelVersion,scenery,landscape ? landscape->waiting() : 0,
                       landscape ? &landscape->understory() : nullptr,soil,
                       landscape ? landscape->coverRevision() : 0},width,height);
    }
    void prompt(const Player& player,infantry::BodyView actors,const Inventory& kit,
                const InteractionFocus& focus,const Selector& selector,const Care& care) {
        auto anchor=interactionAnchor(focus,player,kit,{world,geometry,actors},selector.action());
        float progress=care.active() ? 1.f-float(care.remaining)/care.duration : focus.progress;
        active->prompt(promptFor(selector,care,anchor.source),anchor.point,selector.slide,progress);
    }
    void blackout() { active->blackout(); }
    void inventory(const PanelState& state,const SelfView& view,const infantry::Patient& patient,const Care& care) {
        BindingScope scope(world.definitions());
        active->inventory(state);
        auto& pose=inspectionPose();
        bool changed=portrait.empty() || portraitVersion!=state.kit.revision || supports!=patient.applied;
        if(changed) {
            infantry::Body wearer{};
            wearer.kit=infantry::Kit::read(state.kit,Store::player);
            wearer.joints=pose;
            wearer.applied=patient.applied;
            portrait.clear();
            soldierModel(portrait,patrol,wearer,state.kit,body.undershirt);
            portraitVersion=state.kit.revision;
            supports=patient.applied;
        }
        std::array<float,24> marks{};
        auto frame=view.camera();
        if(!patient.wounds.empty()) infantry::anatomy(pose,[&](const infantry::Section& part){
            for(auto& wound:patient.wounds) {
                if(wound.part!=part.part || wound.side!=part.side || wound.constricted ||
                   wound.compressed || wound.dressed || wound.sealed || wound.loss<=0) continue;
                auto centre=part.joint.get().point((wound.entry+wound.end)*.5f)-frame.o;
                int index=(int(infantry::siteOf(wound))-1)*4;
                marks[index]=infantry::dot(centre,frame.x);
                marks[index+1]=centre.y;
                marks[index+2]=infantry::dot(centre,frame.z);
                marks[index+3]=part.region==infantry::Region::torso ? .25f : .15f;
            }
        });
        active->portrait(portrait,view,marks,changed || secondary);
        if(!view.choice.options.size || state.selected>=0) return;
        float progress=view.busy ? 1.f-float(care.remaining)/care.duration : -1.f;
        active->prompt(promptFor(view.choice,care,InteractionAnchor::soldier),
                        view.busy ? view.lockedPoint : view.point,view.choice.slide,progress);
    }
#ifdef TOP_VULKAN
    void present(int w,int h,int x,int y) { active->present(w,h,x,y); rotate=bool(secondary); }
#endif
    RenderStats stats(bool memory=false) const {
        auto result=active->stats(memory);
        if(memory && landscape) landscape->sample(result);
        return result;
    }
    void meter(const Meter& m) { active->meter(m); }
    auto omittedLightFrames() const { return primary.omittedLightFrames()+(secondary ? secondary->omittedLightFrames() : 0); }
    auto capture(int width,int height) { return active->capture(width,height); }
};
} // namespace top::range
