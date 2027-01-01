// The client and lighting tests prepare visible meshes, lighting and overlays here.
// The chosen OpenGL or Vulkan backend draws the same frame description.
#pragma once
#include "model_colour.hpp"
#ifdef TOP_VULKAN
#include "vulkan_renderer.hpp"
#else
#include "renderer.hpp"
#endif
#include "queries.hpp"
#include "optical_path.hpp"
#include "first_person.hpp"
#include "effects.hpp"
#include "projectiles.hpp"
#include "loose_view.hpp"
#include "object_view.hpp"
#include "vehicle_view.hpp"
#include "instruments.hpp"
#include "fire_view.hpp"
#include "soil_view.hpp"

namespace top::range {
// A single owner prepares all view-independent work before either projection.
class Presentation {
    CockpitView instruments;
    const World& world;
    const Sight& geometry;
    infantry::Model patrol{true},guard{false};
    infantry::FirstPerson body{patrol};
    std::uint64_t lastWorld{},lastRevision{};
    std::vector<infantry::BodyVertex> actors,local;
    std::uint64_t revision{};
    std::size_t bodyVertices{},bodyCount{};
    std::vector<Dressed> characters;
    Inventory lastKit;
    WardrobeCache wardrobeCache;
    Objects lastObjects;
    SoilView soilView;
    std::vector<RigidDraw> rigid;
    std::vector<ActorSurface> actorSurfaces;
    unsigned modelVersion{};
    uint64_t rigidRevision{};
    std::optional<VehicleVisual> lastVehicle;
    std::optional<UtilityModel> vehicleModel;
    std::vector<UtilityModel> extraModels;
    std::vector<VehicleVisual> previousExtras;
    std::vector<Mesh> models;
    DynamicMesh portrait;
    std::uint64_t portraitVersion{};
    int portraitOwner{};
    // The inventory uses a CPU triangle canvas. Reskin only on an actual outfit
    // change, using the same joint rows and material visibility as the world.
    void portraitBody(const infantry::Body& wearer,const Inventory& kit) {
        auto& subject=assets().wearer;
        if(!subject.sections.empty()) {
            auto look=wardrobeCache.resolve(wearer.kit,kit,Store::player);
            auto layers=outfit(wearer.kit,kit);
            std::array<model::Rows,256> rows;
            SurfaceData::retarget(wearer.joints,rows.data());
            auto& asset=*subject.asset;
            std::map<model::Key,ModelPixels> pixels;
            for(auto& p:asset.levels[0]) {
                if(!(subject.layers[p.material]&layers) || !subject.sections[p.material].visible(look)) continue;
                auto& m=asset.materials[p.material];
                auto id=m.images[0];
                auto image=id==model::none ? nullptr : &pixels.try_emplace(id,asset.images[id]).first->second;
                auto start=portrait.size();
                for(size_t i=0;i<p.vertices.size();++i) {
                    auto& v=p.vertices[i];
                    auto point=v.position;
                    Vec pos{},colour{m.colour[0],m.colour[1],m.colour[2]};
                    if(image) {
                        auto texel=[](float u,unsigned size,model::Wrap mode){
                            if(mode==model::Wrap::clamp) u=std::clamp(u,0.f,1.f);
                            else if(mode==model::Wrap::mirror) u=1-std::abs(std::abs(std::fmod(u,2.f))-1);
                            else u-=std::floor(u);
                            return std::min(unsigned(u*size),size-1);
                        };
                        auto offset=4*(texel(v.uv[1],image->height,m.sampler.t)*image->width+
                                       texel(v.uv[0],image->width,m.sampler.s));
                        auto* c=image->rgba.data()+offset;
                        colour={colour.x*modelLinear(c[0]/255.f),colour.y*modelLinear(c[1]/255.f),
                                colour.z*modelLinear(c[2]/255.f)};
                    }
                    if(p.influences.empty()) pos=model::point(asset.nodes[p.node].world,point);
                    else for(unsigned j=0;j<4;++j) {
                        auto& influence=p.influences[i];
                        if(!influence.weight[j]) continue;
                        auto& mat=rows[influence.joint[j]];
                        auto dot=[&](const model::Q& r){return r[0]*point.x+r[1]*point.y+r[2]*point.z+r[3];};
                        pos=pos+Vec{dot(mat[0]),dot(mat[1]),dot(mat[2])}*(influence.weight[j]/65535.f);
                    }
                    portrait.push_back({pos,{modelSrgb(colour.x),modelSrgb(colour.y),modelSrgb(colour.z)},0,point});
                }
                for(auto index:p.indices) portrait.push_back(portrait[start+index]);
                portrait.erase(portrait.begin()+start,portrait.begin()+start+p.vertices.size());
            }
        }
        soldierModel(portrait,patrol,wearer,kit,body.undershirt,!subject.sections.empty());
    }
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
        if(level.terrain.streamed) {
            landscape=std::make_unique<island::Landscape>();
            // Populate this thread's existing stand cache during loading.
            if(assets().regional) island::warmStands(level.start);
        }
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
    // Offline captures can settle the identical visible pages before the first
    // draw. Play calls this only once per frame and never waits for workers.
    const island::Pages* prepareScenery(const Player& p,int width,int height,bool pip,const Soil* soil) {
        if(!landscape || width<=0 || height<=0) return nullptr;
        float zoom=p.observing ? Player::zoom : p.viewScale();
        return &landscape->update(p.camera(),p.gaze(),p.earAxis(),float(width)/height,
                                  height/1.24f,assets().landscapeRange,assets().landscapePixels,zoom,soil,
                                  p.observing && pip ? p.viewScale() : 0.f);
    }
    bool waitingForScenery() const {return landscape && landscape->waiting();}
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
        const Vec eye=p.camera();
        bool present=!view.bodies.empty();
        bool changed=present ? view.world!=lastWorld || view.revision!=lastRevision || bodyCount!=view.bodies.size() :
                               bodyCount!=0;
        // A stationary pickup should not invalidate a frozen actor buffer.
        static const Inventory emptyKit(true);
        const auto& current=kit ? *kit : emptyKit;
        bool gearChanged=!current.sameGround(lastKit);
        bool skinned=bool(assets().wearer.asset);
        characters.clear();
        if(skinned) for(const auto& actor:view.bodies) {
            auto delta=actor.joints.pelvis.o-eye;
            int rate=infantry::person().gait.skinRate(infantry::dot(delta,delta));
            const auto& h=actor.handle;
            characters.push_back({actor.joints,outfit(actor.kit,current),0,wardrobeCache.resolve(actor.kit,current,actor.host),
                {h.world,h.slot,h.generation,std::uint64_t(contacts.tick)*rate/100,rate}});
        }
        if(changed) {
            actors.clear();
            for(const auto& actor:view.bodies) {
                const auto& model=actor.role==infantry::Role::patrol ? patrol : guard;
                soldierModel(actors,model,actor,current,body.undershirt,skinned);
            }
            lastWorld=view.world;
            lastRevision=view.revision;
            bodyVertices=actors.size();
            bodyCount=view.bodies.size();
        }
        bool moved=!std::equal(objects.begin(),objects.end(),lastObjects.begin(),lastObjects.end());
        bool nextDistant=vehicle && (vehicle->spec().walkable || vehicle->cabinLayout()) && !p.observing && p.aim<.1f &&
            infantry::length(eye-vehicle->body.pose.o)>(distant ? 48.f : 56.f);
        bool rebuild=false;
        auto update=[&](VehicleVisual& cache,const Truck& car,const UtilityModel& model,bool useDistantModel) {
            bool cable=cache.body.anchor>=0;
            if(!cache.update(car,useDistantModel,model.model.has_value())) return;
#ifdef TOP_VULKAN
            // Deformed sections and cables still share the CPU actor stream.
            // A rigid-only pose change never republishes soldiers or pickups.
            rebuild=true;
            moved|=cable || cache.body.anchor>=0 || !cache.deformed.empty();
            cache.parts.clear();
            cache.deformed.clear();
            cache.surfaces.clear();
            model.append(cache.deformed,car,useDistantModel,&cache.parts,&cache.surfaces);
            moved|=!cache.deformed.empty();
#else
            (void)cable;
            moved=true;
#endif
        };
        if(vehicle) {
            if(!vehicleModel || modelType!=vehicle->type) {
                modelType=vehicle->type;
                vehicleModel.emplace(modelType,assets(),&vehicle->spec());
                ++modelVersion;
            }
            if(!lastVehicle) lastVehicle.emplace();
            update(*lastVehicle,*vehicle,*vehicleModel,nextDistant);
        } else if(lastVehicle) {lastVehicle.reset();moved=rebuild=true;}
        if(previousExtras.size()!=extras.size()) {previousExtras.resize(extras.size());moved=rebuild=true;}
        for(size_t i=0;i<extras.size();++i)
            update(previousExtras[i],extras[i],extraModels.at(i),extras[i].cabinLayout() && infantry::length(eye-extras[i].body.pose.o)>56);
        distant=nextDistant;
        if(rebuild) {
            rigid.clear();
            auto collect=[&](const VehicleVisual& v){rigid.insert(rigid.end(),v.parts.begin(),v.parts.end());};
            if(lastVehicle) collect(*lastVehicle);
            for(auto& v:previousExtras) collect(v);
            ++rigidRevision;
        }
        {
            ScopeTime timer{workStats.soil};
#ifdef TOP_VULKAN
            soilView.update(soil,eye);
#else
            moved|=soilView.update(soil,eye);
#endif
        }
        if(changed || moved || gearChanged) {
            actors.resize(bodyVertices);
            if(kit) groundModels(actors,*kit);
            if(models.size()!=objects.size()) {
                models.clear();
                for(auto& o:objects) models.push_back(objectModel(o));
            }
            for(std::size_t i=0;i<objects.size();++i) infantry::appendSection(actors,models[i],objects[i].frame());
            actorSurfaces.clear();
#ifdef TOP_VULKAN
            auto append=[&](const VehicleVisual& v){
                for(auto span:v.surfaces) {
                    span.first+=unsigned(actors.size());
                    actorSurfaces.push_back(span);
                }
                actors.insert(actors.end(),v.deformed.begin(),v.deformed.end());
            };
            if(lastVehicle) append(*lastVehicle);
            for(auto& v:previousExtras) append(v);
#else
            if(vehicle) vehicleModel->append(actors,*vehicle,distant,nullptr,&actorSurfaces);
            for(size_t i=0;i<extras.size();++i)
                extraModels.at(i).append(actors,extras[i],previousExtras[i].body.distant,nullptr,&actorSurfaces);
#endif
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
                Vec up=infantry::cross(side,infantry::unit(d));
                Vec start=a;
                for(int n=1;n<=8;++n) {
                    float t=n/8.f;
                    Vec end=a+d*t-Vec{0,4*sag*t*(1-t),0};
                    seg(start,end,side);
                    seg(start,end,up);
                    start=end;
                }
            };
            if(vehicle) cable(*vehicle);
            for(auto& other:extras) cable(other);
            if(moved) lastObjects.assign(objects.begin(),objects.end());
#ifndef TOP_VULKAN
            for(auto& s:soilView.sections) actors.insert(actors.end(),s.mesh.begin(),s.mesh.end());
#endif
            if(gearChanged) lastKit=current;
        }
        if(changed || moved || gearChanged) ++revision;
        float distance=-1;
        if(p.observing)
            distance=Queries{world,geometry,view,objects,vehicle,soil,extras}.trace(eye,p.look(),500,.08f).distance;
        if(distance>0) {
            auto& optics=assets().emitters.air;
            OpticalScene medium{contacts.air,soil?&soil->weather:nullptr,
                                contacts.tick+(soil?soil->environmentTicks:0)};
            if(medium.from(eye).transmission(eye+p.look()*distance,optics.laser)<optics.cutoff)
                distance=-1;
        }
        local.clear();
        if(skinned && showBody && !p.observing) {
            auto worn=infantry::Kit::read(current,Store::player);
            auto layers=kit ? outfit(worn,*kit) : model::dressed;
            unsigned hidden=model::head|model::helmet|model::glasses;
            if(assets().wearer.sections.empty() && p.armed && !p.occupied() && !p.crossing.active() && !p.pulling() && p.physical.hands()==2) hidden|=model::hands;
            characters.push_back({infantry::worldPose(p,world,gun.reload,gun.fittings),layers,hidden,wardrobeCache.resolve(worn,current,Store::player),{}});
        }
        if(p.seated && vehicle){
            auto add=[&](const Truck& v){instruments.append(local,world,p,v,contacts.tick);};
            if(p.vehicleHost==vehicle->host)add(*vehicle);
            else for(auto& other:extras)if(other.host==p.vehicleHost)add(other);
        }
        int lower=showBody && !p.observing ? body.build(patrol,world,p,gun.reload,local,gun.showMagazine,gun.fittings,kit,skinned) : int(local.size());
        using Vertices=std::span<const infantry::BodyVertex>;
        EffectFrame empty;
        Headlamps lamps;
        if(kit && p.armed && kit->hasRifle() && kit->selection(kit->primary()).enabled && !p.lowered){
            float power=kit->info(kit->primary()).mechanism.lamp;
            if(power>0){
                auto d=p.look(),o=p.camera()+d*.45f;
                lamps.vectors[0]={o.x,o.y,o.z,power};
                lamps.vectors[1]={o.x,o.y,o.z,.87f};
                lamps.vectors[2]={d.x,d.y,d.z,.97f};
                ++lamps.count;
            }
        }
        // Only rank crowded frames. Compute each distance once, including
        // for mod vehicles, and never let a disabled lamp consume a slot.
        struct Source {const Truck* car; float range;};
        std::array<Source,64> sources;
        size_t count=0;
        auto collectLamp=[&](const Truck& v) {
            if(v.running && v.spec().lampPower>0 && count<sources.size()) sources[count++]={&v,0};
        };
        if(vehicle) collectLamp(*vehicle);
        for(auto& v:extras) collectLamp(v);
        if(count>Headlamps::capacity) {
            for(size_t i=0;i<count;++i) sources[i].range=infantry::length(sources[i].car->body.pose.o-eye);
            std::partial_sort(sources.begin(),sources.begin()+Headlamps::capacity,sources.begin()+count,
                [](auto& a,auto& b){return a.range<b.range;});
            count=Headlamps::capacity;
        }
        for(size_t i=0;i<count;++i) lamps.add(*sources[i].car);
        auto cabinLight=[&](const Truck& v){
            if(!v.avionics.powered || !v.avionics.light || lamps.count==Headlamps::capacity)return;
            auto c=v.cabinLayout();
            if(!c || infantry::length(v.body.pose.o-eye)>56)return;
            auto& f=v.body.pose;
            auto a=f.point(c->lamp),b=f.point({-c->lamp.x,c->lamp.y,c->lamp.z});
            int row=3*lamps.count++;
            lamps.vectors[row]={a.x,a.y,a.z,c->intensity};
            lamps.vectors[row+1]={b.x,b.y,b.z,.23f};
            lamps.vectors[row+2]={-f.y.x,-f.y.y,-f.y.z,.8f};
        };
        if(vehicle)cabinLight(*vehicle);
        for(auto& other:extras)cabinLight(other);
        lighting.azimuth=world.daylight.azimuth;
        Vec flow=lighting.environment(soil?&soil->weather:nullptr,eye,assets().wind,
                                      contacts.tick+(soil?soil->environmentTicks:0),assets().overcast);
        lighting.waves={float(std::fmod(contacts.tick*.01*assets().ripple,2*std::numbers::pi)),assets().waterAbsorption,assets().foam};
        const auto* scenery=prepareScenery(p,width,height,pip,soil);
        auto& particles=contacts.stream ? effects.update(contacts,&world.terrain,flow,objects,vehicle,extras) : empty;
        auto streak=[&](const Streak& t) {
            particles.luminous(t.tip,t.segment,assets().emitters.round(t.profile),t.fade);
        };
        if(flight) flight->streaks(streak);
        for(auto& t:others) streak(t);
        drawAir(particles,contacts,eye,flow,vehicle,extras);
        if(soil && soil->weather.layout) particles.snowfall(soil->weather,eye,contacts.tick,assets().snowflakes);
        else if(contacts.stream && assets().snowflakes) particles.ambientSnow(p,contacts.tick*.01f,20,assets().snowflakes);
        lighting.finish(particles,eye,assets().exposure,assets().flareShadows);
        workStats.prepare=millisecondsSince(beginPrepare);
        ScopeTime timer{workStats.record};
        active->draw({p,gun,score,pip,review,float(bearing(p.yaw)),distance,
                       Vertices(actors),local,revision,lower,
                       particles,lighting,lamps,rigid,soilView.sections,modelVersion,scenery,landscape ? landscape->waiting() : 0,
                       landscape ? &landscape->understory() : nullptr,soil,
                       landscape ? landscape->coverRevision() : 0,rigidRevision,contacts.tick,characters,actorSurfaces},width,height);
    }
    void prompt(const Player& player,infantry::BodyView actors,const Inventory& kit,
                const InteractionFocus& focus,const Selector& selector,const Care& care) {
        auto anchor=interactionAnchor(focus,player,kit,{world,geometry,actors},selector.action());
        float progress=care.active() ? 1.f-float(care.remaining)/care.duration : focus.progress;
        active->prompt(promptFor(selector,care,anchor.source),anchor.point,selector.slide,progress);
    }
    void inspection(const Rifle& gun,const Inventory& kit){
        InteractionPrompt p{};
        p.self=true;
        auto id=kit.primary();
        if(gun.report==1)p.detail=kit.estimate(kit.seated(),assets().exactAmmo);
        else if(gun.report==2)p.detail=kit.chamber()?"Chamber loaded":"Chamber empty";
        else {
            auto& s=kit.selection(id);
            int mode=kit.info(id).mechanism.modes[s.mode];
            p.detail=s.safe?"Safe":mode==0?"Auto":mode==1?"Semi":"Burst";
            if(s.zero && !s.backup)p.detail+="   "+std::to_string(s.zero)+" m";
            if(s.backup)p.detail+="   Backup";
            if(s.enabled)p.detail+="   Light";
        }
        active->prompt(p,{-160,310,0},0,0);
    }
    void standings(const PanelState& panel){active->inventory(panel);}
    void blackout() { active->blackout(); }
    void inventory(const PanelState& state,const SelfView& view,const infantry::Patient& patient,const Care& care) {
        BindingScope scope(world.definitions());
        active->inventory(state);
        auto& pose=inspectionPose();
        bool changed=portrait.empty() || portraitOwner!=state.kit.localHost || portraitVersion!=state.kit.revision || supports!=patient.applied;
        if(changed) {
            infantry::Body wearer{};
            wearer.kit=infantry::Kit::read(state.kit,Store::player);
            wearer.joints=pose;
            wearer.applied=patient.applied;
            portrait.clear();
            portraitBody(wearer,state.kit);
            portraitOwner=state.kit.localHost;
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
        if(landscape) {
            result.capacityDeferred=landscape->deferredForCapacity();
            if(memory) landscape->sample(result);
        }
        return result;
    }
    void meter(const Meter& m) { active->meter(m); }
    auto omittedLightFrames() const { return primary.omittedLightFrames()+(secondary ? secondary->omittedLightFrames() : 0); }
    auto capture(int width,int height) { return active->capture(width,height); }
};
} // namespace top::range
