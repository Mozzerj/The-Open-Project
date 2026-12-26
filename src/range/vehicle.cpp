// VehiclePhysics callers use this file to advance the grounded chassis and return wheel contacts.
// It uses Jolt for suspension and collision and Soil for terrain reaction.
#include "world.hpp"
#include "fleet_probe.hpp"
#include <map>
#include <set>
#include <chrono>
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/StateRecorderImpl.h>
#include "../engine/world/coordinates.hpp"
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <stdexcept>
#if defined(TOP_HYBRID_VEHICLES) && !defined(TOP_HYBRID_CONTACTS)
#define TOP_HYBRID_CONTACTS
#endif
#ifdef TOP_HYBRID_CONTACTS
#include "wheel_plane.hpp"
#endif

namespace top::range {
namespace {
using namespace JPH;
// Jolt reports impulse per collision step. Soil consumes one full tick.
constexpr float tickSeconds=.01f;
constexpr int collisionSteps=4;
struct Registry {
    Registry() { RegisterDefaultAllocator(); Factory::sInstance=new Factory; RegisterTypes(); }
    ~Registry() { UnregisterTypes(); delete Factory::sInstance; Factory::sInstance=nullptr; }
};
Vec3 j(Vec v) { return {v.x,v.y,v.z}; }
Vec read(Vec3 v) { return {v.GetX(),v.GetY(),v.GetZ()}; }
infantry::Frame frame(Mat44 t) { return {read(t.GetTranslation()),read(t.GetAxisX()),read(t.GetAxisY()),read(t.GetAxisZ())}; }
}
using namespace JPH;
// One tester per chassis. Share broad-phase work only when every wheel
// can reach at most one static surface. Jolt still solves each cylinder.
class WheelContacts final : public VehicleCollisionTesterCastCylinder {
    CylinderShape cylinder;
    AABox footprint;
    mutable BodyID target;
#ifdef TOP_HYBRID_CONTACTS
    mutable WheelPlane plane;
    mutable bool smooth{};
    mutable uint supported{};
#endif
    struct Candidates final : CollideShapeBodyCollector {
        BodyID own,surface;
        bool multiple{};
        void AddHit(const BodyID& id) override {
            if(id==own) return;
            if(surface.IsInvalid()) surface=id;
            else if(id!=surface) { multiple=true; ForceEarlyOut(); }
        }
    };
    void gather(PhysicsSystem& system,const Body& chassis) const {
        TOP_FLEET_COUNT(groups);
        Candidates nearby;
        nearby.own=chassis.GetID();
        auto bounds=footprint.Transformed(chassis.GetWorldTransform());
        system.GetBroadPhaseQuery().CollideAABox(bounds,nearby);
        target=BodyID{};
        if(nearby.multiple || nearby.surface.IsInvalid()) return;
        auto* surface=system.GetBodyLockInterfaceNoLock().TryGetBody(nearby.surface);
        if(!surface || !surface->IsInBroadPhase() || !surface->IsStatic() || surface->IsSensor()) return;
        auto type=surface->GetShape()->GetSubType();
        if(type==EShapeSubType::Mesh || type==EShapeSubType::HeightField) target=nearby.surface;
#ifdef TOP_HYBRID_CONTACTS
        smooth=plane.prepare(*surface,bounds);
#endif
    }
    // Same convex radius, deepest-hit policy and contact frame as Jolt 5.3
    // VehicleCollisionTesterCastCylinder. Only skip the repeated tree walk.
    bool terrainCast(Body& surface,const VehicleConstraint& vehicle,uint i,RVec3Arg origin,
                     Vec3Arg direction,Body*& body,SubShapeID& sub,RVec3& point,
                     Vec3& normal,float& length) const {
        TOP_FLEET_COUNT(direct);
        auto* w=vehicle.GetWheel(i)->GetSettings();
        auto pose=vehicle.GetWheelWorldTransform(i,Vec3::sAxisY(),Vec3::sAxisX());
#ifdef TOP_HYBRID_CONTACTS
        if(smooth && plane.support(surface,cylinder,pose.GetAxisY(),origin,direction,
                                   w->mSuspensionMaxLength,sub,point,normal,length)) {
            TOP_FLEET_COUNT(planar);
            ++supported;
            body=&surface;
            return true;
        }
#endif
        pose.SetTranslation(origin);
        RShapeCast cast(&cylinder,Vec3::sOne(),pose,direction*w->mSuspensionMaxLength);
        ShapeCastSettings settings;
        settings.mUseShrunkenShapeAndConvexRadius=true;
        settings.mReturnDeepestPoint=true;
        ClosestHitCollisionCollector<CastShapeCollector> hits;
        surface.GetTransformedShape().CastShape(cast,settings,origin,hits);
        if(!hits.HadHit()) return false;
        body=&surface;
        sub=hits.mHit.mSubShapeID2;
        point=origin+hits.mHit.mContactPointOn2;
        normal=-hits.mHit.mPenetrationAxis.Normalized();
        length=w->mSuspensionMaxLength*hits.mHit.mFraction;
        return true;
    }
    struct Nearby final : CollideShapeBodyCollector {
        BodyID own,ground;
        bool blocked{};
        void AddHit(const BodyID& id) override {
            if(id!=own && id!=ground) {blocked=true;ForceEarlyOut();}
        }
    };
    struct Hit {
        RVec3 origin,point;
        Vec3 direction,normal;
        Mat44 rotation;
        SubShapeID sub;
        float length;
        bool valid=false;
    };
    BodyID ground;
    mutable std::vector<Hit> cache;
public:
#ifdef TOP_HYBRID_CONTACTS
    bool fullySupported(size_t count) const { return supported==count; }
#endif
    WheelContacts(BodyID surface,const VehicleSpec& spec)
        : VehicleCollisionTesterCastCylinder(1),
          cylinder(.5f*spec.width,spec.radius,.1f*std::min(.5f*spec.width,spec.radius)),
          ground(surface),cache(spec.count) {
        cylinder.SetEmbedded();
        for(int i=0;i<spec.count;++i) footprint.Encapsulate(j(spec.mounts[i]));
        // Include full travel, all steering angles and a margin for rounding.
        footprint.ExpandBy(Vec3::sReplicate(spec.suspensionMax+spec.radius+.5f*spec.width+.05f));
    }
    bool Collide(PhysicsSystem& system,const VehicleConstraint& vehicle,uint i,RVec3Arg origin,
                 Vec3Arg direction,const BodyID& own,Body*& body,SubShapeID& sub,RVec3& point,
                 Vec3& normal,float& length) const override {
        // Jolt 5.3 visits wheels in order. Disable sharing if casts are staggered.
        // Only IDs survive the query. Recheck streaming, edits and proxies
        // on every substep. Only the pinned sector may reuse a sleeping hit.
        const bool shared=vehicle.GetNumStepsBetweenCollisionTestActive()==1 &&
                          vehicle.GetNumStepsBetweenCollisionTestInactive()==1;
#ifdef TOP_HYBRID_CONTACTS
        if(i==0 || !shared) supported=0;
#endif
        if(shared && i==0) gather(system,*vehicle.GetVehicleBody());
        auto& hit=cache[i];
        if(!ground.IsInvalid() && !vehicle.GetVehicleBody()->IsActive()) {
            auto rotation=vehicle.GetWheelWorldTransform(i,Vec3::sAxisY(),Vec3::sAxisX()).GetRotation();
            if(hit.valid && origin==hit.origin && direction==hit.direction && rotation==hit.rotation) {
                Nearby nearby;
                nearby.own=own;
                nearby.ground=ground;
                auto w=vehicle.GetWheel(i)->GetSettings();
                float reach=w->mSuspensionMaxLength+w->mWidth*.5f+w->mRadius+.05f;
                if(!shared || target!=ground) system.GetBroadPhaseQuery().CollideSphere(origin,reach,nearby);
                if(!nearby.blocked) {
                    body=system.GetBodyLockInterfaceNoLock().TryGetBody(ground);
                    if(body) {
                        TOP_FLEET_COUNT(reuse);
                        sub=hit.sub; point=hit.point; normal=hit.normal; length=hit.length;
                        return true;
                    }
                }
            }
            hit.origin=origin; hit.direction=direction; hit.rotation=rotation;
        }
        hit.valid=false;
        TOP_FLEET_COUNT(casts);
        TOP_FLEET_TIME(wheels);
        Body* surface=shared && !target.IsInvalid() ? system.GetBodyLockInterfaceNoLock().TryGetBody(target) : nullptr;
        if(surface) {
            if(!terrainCast(*surface,vehicle,i,origin,direction,body,sub,point,normal,length)) return false;
        } else if(!VehicleCollisionTesterCastCylinder::Collide(system,vehicle,i,origin,direction,own,body,sub,point,normal,length))
            return false;
        if(!vehicle.GetVehicleBody()->IsActive() && body->GetID()==ground) {
            hit.point=point; hit.normal=normal; hit.sub=sub; hit.length=length;
            hit.valid=true;
        }
        return true;
    }
};

#ifdef TOP_HYBRID_VEHICLES
// A single force evaluation replaces the iterative constraint pass only on
// static planar support. Jolt handles braking to rest and all other contacts.
class HybridSuspension final : public VehicleConstraint {
    const WheelContacts& contacts;
    bool selected=false,pending=false;
    std::array<float,8> forces{};
public:
    HybridSuspension(Body& b,const VehicleConstraintSettings& s,const WheelContacts& tester)
        : VehicleConstraint(b,s),contacts(tester) { SetVehicleCollisionTester(&tester); }
    void SaveState(StateRecorder& stream) const override {
        VehicleConstraint::SaveState(stream);
        stream.Write(selected);
        for(float value:forces) stream.Write(value);
    }
    void RestoreState(StateRecorder& stream) override {
        VehicleConstraint::RestoreState(stream);
        stream.Read(selected);
        for(float& value:forces) stream.Read(value);
        pending=false;
    }
    float load(const Wheel& wheel) const {
        if(!selected) return wheel.GetSuspensionLambda()/(tickSeconds/collisionSteps);
        for(uint i=0;i<GetWheels().size();++i) if(GetWheel(i)==&wheel) return forces[i];
        return 0;
    }
    void SetupVelocityConstraint(float dt) override {
        auto& b=*GetVehicleBody();
        auto* ctrl=static_cast<WheeledVehicleController*>(GetController());
        selected=contacts.fullySupported(GetWheels().size()) && b.GetLinearVelocity().LengthSq()>1.f &&
                 !ctrl->GetBrakeInput() && !ctrl->GetHandBrakeInput();
        if(selected) for(auto* w:GetWheels()) {
            if(!w->HasContact() || w->GetSuspensionLength()<=w->GetSettings()->mSuspensionMinLength ||
               w->GetContactNormal().GetY()<.9f) {
                selected=false;
                break;
            }
        }
        if(!selected) {
            forces.fill(0);
            VehicleConstraint::SetupVelocityConstraint(dt);
            return;
        }
        ResetWarmStart();
        pending=true;
    }
    void WarmStartVelocityConstraint(float ratio) override {
        if(!selected) VehicleConstraint::WarmStartVelocityConstraint(ratio);
    }
    bool SolvePositionConstraint(float dt,float beta) override {
        return !selected && VehicleConstraint::SolvePositionConstraint(dt,beta);
    }
    bool SolveVelocityConstraint(float dt) override {
        if(!selected) return VehicleConstraint::SolveVelocityConstraint(dt);
        if(!pending) return false;
        pending=false;
        auto& b=*GetVehicleBody();
        // Approximate tangential effective mass per wheel. Spring loads
        // remain independent and the chassis integrates off-centre impulses.
        float mass=1.f/(b.GetMotionProperties()->GetInverseMass()*GetWheels().size());
        forces.fill(0);
        for(auto& bar:GetAntiRollBars()){
            auto l=bar.mLeftWheel,r=bar.mRightWheel;
            float reaction=bar.mStiffness*(GetWheel(r)->GetSuspensionLength()-GetWheel(l)->GetSuspensionLength());
            forces[l]+=reaction;
            forces[r]-=reaction;
        }
        for(uint i=0;i<GetWheels().size();++i){
            auto& w=*static_cast<WheelWV*>(GetWheel(i));
            auto& s=*w.GetSettings();
            auto p=w.GetContactPosition(),n=w.GetContactNormal(),f=w.GetContactLongitudinal(),r=w.GetContactLateral();
            auto v=b.GetPointVelocity(p);
            float x=s.mSuspensionMaxLength+s.mSuspensionPreloadLength-w.GetSuspensionLength();
            forces[i]=std::max(0.f,forces[i]+s.mSuspensionSpring.mStiffness*x-s.mSuspensionSpring.mDamping*v.Dot(n));
            float norm=forces[i]*dt;
            float cap=norm*w.mCombinedLongitudinalFriction;
            float side=norm*w.mCombinedLateralFriction;
            // Match contact speed without exceeding the combined tyre grip.
            float drive=(s.mRadius*w.GetAngularVelocity()-v.Dot(f))/(1.f/mass+s.mRadius*s.mRadius/s.mInertia);
            float forward=std::clamp(drive,-cap,cap);
            float lateral=std::clamp(-v.Dot(r)*mass,-side,side);
            float scale=1/std::sqrt(std::max(1.f,forward*forward/(cap*cap+1e-9f)+lateral*lateral/(side*side+1e-9f)));
            w.ApplyTorque(-forward*scale*s.mRadius/dt,dt);
            b.AddImpulse(n*norm+(f*forward+r*lateral)*scale,p);
        }
        return true;
    }
};
#endif

struct RigidWorld {
    struct Layers final : BroadPhaseLayerInterface,ObjectVsBroadPhaseLayerFilter,ObjectLayerPairFilter {
        uint GetNumBroadPhaseLayers() const override { return 2; }
        BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer i) const override { return BroadPhaseLayer(uint8(i)); }
        bool ShouldCollide(ObjectLayer a,BroadPhaseLayer b) const override { return a || b==BroadPhaseLayer(1); }
        bool ShouldCollide(ObjectLayer a,ObjectLayer b) const override { return a || b; }
    };
    Layers layers;
    JobSystemSingleThreaded jobs{cMaxPhysicsJobs};
    TempAllocatorImplWithMallocFallback temp{4*1024*1024};
    std::vector<float> heights;
    PhysicsSystem system;
    std::vector<BodyID> proxies;
    Body* add(const Shape* shape,Vec p,EMotionType type,Quat q=Quat::sIdentity()) {
        BodyCreationSettings s(shape,j(p),q,type,type==EMotionType::Dynamic ? 1 : 0);
        if(type==EMotionType::Dynamic) s.mMotionQuality=EMotionQuality::LinearCast;
        auto& api=system.GetBodyInterface();
        auto b=api.CreateBody(s);
        if(!b) throw std::runtime_error("Rigid world capacity");
        api.AddBody(b->GetID(),type==EMotionType::Dynamic ? EActivation::Activate : EActivation::DontActivate);
        return b;
    }
    struct Patch {
        Ref<HeightFieldShape> field;
        BodyID id;
        unsigned revision{},epoch{};
        float base[5][5]{};
        float bed(int i,int j) const {
            int u=std::min(i/20,3),v=std::min(j/20,3);
            float a=(i-20*u)*.05f,b=(j-20*v)*.05f;
            return base[v][u]*(1-std::max(a,b))+base[v+1][u+1]*std::min(a,b)+
                   (a>b ? base[v][u+1]*(a-b) : base[v+1][u]*(b-a));
        }
    };
    void upload(Patch& patch,int x,int z,int width,int height) {
        auto com=patch.field->GetCenterOfMass();
        {
            ScopeTime timer{workStats.heightUpload};
            patch.field->SetHeights(x,z,width,height,heights.data(),width,temp);
        }
        ScopeTime timer{workStats.shapeNotify};
        system.GetBodyInterface().NotifyShapeChanged(patch.id,com,false,EActivation::DontActivate);
        ++workStats.patches;
    }
    // One union of all contacts per field. A newly resident field, missed
    // edits or a replaced save require an authoritative full sample.
    static constexpr int size=Soil::side+4;
    template<class Sample>
    bool refresh(Patch& patch,const Soil& ground,int key,Sample sample) {
        auto it=ground.bedEdits.find(key);
        const Soil::BedEdit empty{};
        const auto& edit=it==ground.bedEdits.end() ? empty : it->second;
        // A fresh, untouched field already has its authored samples. Uploading
        // them again on restore changes Jolt quantisation on pristine slopes.
        if(patch.field && !patch.revision && !edit.revision) {
            patch.epoch=ground.restoreEpoch;
            return false;
        }
        bool reset=!patch.field || patch.epoch!=ground.restoreEpoch;
        if(!reset && patch.revision==edit.revision) return false;
        int x=0,z=0,width=size,height=size;
        // Establish the same quantisation across a pristine field on its
        // first deformation. Jolt creation and SetHeights round differently.
        if(!reset && patch.revision && edit.revision && patch.revision==edit.previous) {
            int block=int(patch.field->GetBlockSize());
            // Jolt recompresses neighbouring samples. Supply an exact border
            // so repeated rut edits don't accumulate error at the contact.
            x=std::max(0,edit.x0/block-1)*block;
            z=std::max(0,edit.z0/block-1)*block;
            width=std::min(size,(edit.x1/block+2)*block)-x;
            height=std::min(size,(edit.z1/block+2)*block)-z;
        }
        {
            ScopeTime timer{workStats.heightSampling};
            heights.assign(width*height,HeightFieldShapeConstants::cNoCollisionValue);
            int nx=std::min(width,Soil::side+1-x),nz=std::min(height,Soil::side+1-z);
            for(int j=0;j<nz;++j) for(int i=0;i<nx;++i)
                heights[j*width+i]=sample(x+i,z+j);
            workStats.heightSamples+=nx*nz;
        }
        if(patch.field) upload(patch,x,z,width,height);
        patch.revision=edit.revision;
        patch.epoch=ground.restoreEpoch;
        return true;
    }
    std::vector<Patch> patches;
    BodyID sector;
    const Terrain* terrainSource{};
    Soil* soil{};
    Road firm{};
    // The detailed sector stays pinned with its mutable soil. Outside it,
    // retain 64 m collision patches under every vehicle, including parked ones.
    using Cell=std::pair<int,int>;
    std::map<Cell,BodyID> groundCells;
    std::map<Cell,Patch> rolling;
    Scratch<Cell> nearCells;
    // Stream the same 8 m, 10 cm heightfields used along the authored track.
    // Keep them under every chassis, including parked vehicles, independent
    // of the view. Only edited cells need another height upload.
    void activity(const Terrain& terrain,VehiclePhysics& fleet) {
        auto& soil=*terrain.soil;
        auto& needed=nearCells.beginUse();
        for(size_t i=0;i<fleet.size();++i) {
            Vec p=fleet.at(i).body.pose.o;
            float reach=std::max(10.f,fleet.at(i).spec().halfLength+4);
            for(int z=int(std::floor((p.z-reach)/8));z<=int(std::floor((p.z+reach)/8));++z)
                for(int x=int(std::floor((p.x-reach)/8));x<=int(std::floor((p.x+reach)/8));++x)
                    if(soil.area.column(x*8+4,z*8+4)) needed.emplace_back(x,z);
        }
        auto& api=system.GetBodyInterface();
        std::sort(needed.begin(),needed.end());
        needed.erase(std::unique(needed.begin(),needed.end()),needed.end());
        std::erase_if(rolling,[&](const auto& pair){
            if(std::binary_search(needed.begin(),needed.end(),pair.first)) return false;
            api.RemoveBody(pair.second.id);
            api.DestroyBody(pair.second.id);
            return true;
        });
        for(auto cell:needed) {
            auto [it,added]=rolling.try_emplace(cell);
            auto& patch=it->second;
            int x=cell.first*8,z=cell.second*8;
            if(added) {
                ScopeTime timer{workStats.heightSampling};
                for(int j=0;j<5;++j) for(int i=0;i<5;++i)
                    patch.base[j][i]=terrain.node(x+i*2,z+j*2);
            }
            int key=soil.address({float(x),0,float(z)}).first;
            refresh(patch,soil,key,[&](int i,int j){
                auto [tile,offset]=soil.address({x+.1f*i,0,z+.1f*j});
                return patch.bed(i,j)-.001f*soil.entry(tile,offset).depth;
            });
            if(added) {
                float low=patch.base[0][0],high=low;
                for(auto& row:patch.base) for(float h:row) {
                    low=std::min(low,h); high=std::max(high,h);
                }
                HeightFieldShapeSettings config(heights.data(),Vec3::sZero(),Vec3(.1f,1,.1f),size);
                config.mMinHeightValue=low-1; config.mMaxHeightValue=high+1;
                config.mBitsPerSample=8;
                auto result=config.Create();
                if(result.HasError()) throw std::runtime_error("Invalid activity heightfield");
                patch.field=static_cast<HeightFieldShape*>(result.Get().GetPtr());
                patch.id=add(patch.field,{float(x),0,float(z)},EMotionType::Static)->GetID();
            }
        }
    }
    void follow(const Terrain& surface,VehiclePhysics& fleet) {
        if(!surface.streamed) return;
        std::set<Cell> required;
        bool procedural=surface.landmarks && surface.landmarks->stream;
        bool fine=surface.soil && surface.soil->regional();
        if(fine) activity(surface,fleet);
        for(size_t i=0;i<fleet.size();++i) {
            Vec p=fleet.at(i).body.pose.o;
            if(!procedural && std::max(std::abs(p.x),std::abs(p.z))<480) continue;
            for(int z=int(std::floor((p.z-32)/64));z<=int(std::floor((p.z+32)/64));++z)
                for(int x=int(std::floor((p.x-32)/64));x<=int(std::floor((p.x+32)/64));++x) {
                    if(!procedural && x>=-8 && x<8 && z>=-8 && z<8) continue;
                    if(surface.contains(x*64+32,z*64+32)) required.emplace(x,z);
                }
        }
        auto& api=system.GetBodyInterface();
        for(auto it=groundCells.begin();it!=groundCells.end();) {
            if(required.contains(it->first)) { ++it; continue; }
            api.RemoveBody(it->second);
            api.DestroyBody(it->second);
            it=groundCells.erase(it);
        }
        for(auto cell:required) {
            if(groundCells.contains(cell)) continue;
            Vec base{float(cell.first*64),0,float(cell.second*64)};
            bool pinned=cell.first>=-8 && cell.first<8 && cell.second>=-8 && cell.second<8;
            Vec3 nodes[33][33];
            if(!fine && !pinned) for(int z=0;z<=32;++z) for(int x=0;x<=32;++x)
                nodes[z][x]=Vec3(float(x*2),surface.node(int(base.x)+x*2,int(base.z)+z*2),float(z*2));
            TriangleList mesh;
            if(!fine && !pinned) for(int z=0;z<32;++z) for(int x=0;x<32;++x) {
                mesh.emplace_back(nodes[z][x],nodes[z+1][x+1],nodes[z][x+1]);
                mesh.emplace_back(nodes[z][x],nodes[z+1][x],nodes[z+1][x+1]);
            }
            // Use the same owner cell as the render catalogue. The 32 m
            // neighbourhood exceeds the maximum lot overhang.
            if(surface.landmarks) surface.landmarks->visit(base.x,base.z,base.x+64,base.z+64,
              [&](const Landmark& item){
                if(!item.solid()) return;
                Vec lo=item.bounds.lo-base,hi=item.bounds.hi-base;
                Vec3 corners[8];
                for(int i=0;i<8;++i)
                    corners[i]=Vec3(i&1 ? hi.x : lo.x,i&2 ? hi.y : lo.y,i&4 ? hi.z : lo.z);
                auto face=[&](int a,int b,int c,int d){
                    mesh.emplace_back(corners[a],corners[b],corners[c]);
                    mesh.emplace_back(corners[a],corners[c],corners[d]);
                };
                face(0,2,3,1); face(4,5,7,6); face(0,4,6,2);
                face(1,3,7,5); face(0,1,5,4); face(2,6,7,3);
              });
            if(mesh.empty()) continue;
            auto shape=MeshShapeSettings(mesh).Create();
            if(shape.HasError()) throw std::runtime_error("Invalid terrain collision");
            groundCells.emplace(cell,add(shape.Get(),base,EMotionType::Static)->GetID());
        }
    }
    void terrain(const World& w) {
        // Samples 0..80 include the neighbour edge. Padding is non-colliding.
        constexpr int n=Soil::side+4;
        auto& a=w.soilArea;
        std::vector<float> samples(n*n,HeightFieldShapeConstants::cNoCollisionValue);
        for(int z=0;z<a.rows;++z) for(int x=0;x<a.columns;++x) {
            for(int j=0;j<=Soil::side;++j) for(int i=0;i<=Soil::side;++i)
                samples[j*n+i]=a.base(x*80+i,z*80+j);
            HeightFieldShapeSettings config(samples.data(),Vec3::sZero(),Vec3(.1f,1,.1f),n);
            config.mMinHeightValue=a.height ? -1.6f : -1.f;
            config.mMaxHeightValue=.5f;
            config.mBitsPerSample=8;
            Ref<HeightFieldShape> field=static_cast<HeightFieldShape*>(config.Create().Get().GetPtr());
            auto b=add(field,{float(a.x+x*8),0,float(a.z+z*8)},EMotionType::Static);
            patches.push_back({field,b->GetID(),0});
        }
        TriangleList triangles;
        float borderHeight=5;
        for(auto& t:w.landscape ? *w.landscape : w.roadMesh) {
            triangles.emplace_back(j(t[0]),j(t[1]),j(t[2]));
            for(auto p:t) if(std::max(std::abs(p.x),std::abs(p.z))>=w.terrain.limit)
                borderHeight=std::max(borderHeight,std::abs(p.y)+4);
        }
        if(!a.map || a.map->habitats.empty()) {
            MeshShapeSettings surface(triangles);
            auto shape=surface.Create();
            if(shape.HasError()) throw std::runtime_error("Missing or invalid vehicle collision surface");
            sector=add(shape.Get(),{},EMotionType::Static)->GetID();
        }
        auto block=[&](Vec p,Vec h){add(new BoxShape(j(h),0),p,EMotionType::Static);};
        for(auto& b:w.solids) block((b.hi+b.lo)*.5f,(b.hi-b.lo)*.5f);
        float edge=w.terrain.limit+.5f;
        for(float sign:{-1.f,1.f}) {
            if(w.terrain.streamed) borderHeight=22000;
            block({edge*sign-w.terrain.originX,0,float(-w.terrain.originZ)},{.5f,borderHeight,edge});
            block({float(-w.terrain.originX),0,edge*sign-w.terrain.originZ},{edge,borderHeight,.5f});
        }
    }
    void sync(Soil* surface) {
        soil=surface;
        firm=Road::sample({},nullptr);
        if(!soil) return;
        bool edited=false;
        for(int k=0;k<soil->fineCount();++k) {
            if(refresh(patches.at(k),*soil,k,[&](int i,int j){
                return soil->elevation(Soil::side*(k%soil->area.columns)+i,
                                       Soil::side*(k/soil->area.columns)+j);
            })) edited=true;
        }
        if(edited) for(auto& rig:rigs) system.GetBodyInterface().ActivateBody(rig->chassis->GetID());
    }
    explicit RigidWorld(const World& w) {
        system.Init((w.terrain.streamed ? 8192 : 1024)+uint(w.solids.size()),0,4096,2048,layers,layers,layers);
        terrain(w);
    }
    // The pedestrian and handling solvers own these bodies. Mirror their
    // current solid bounds, excluding occupants and secured freight.
    void obstacles(const World& w,const VehiclePhysics& fleet,std::span<const Box> people) {
        auto& api=system.GetBodyInterface();
        std::size_t n=0;
        auto proxy=[&](Vec p,Vec h,float yaw) {
            auto q=Quat::sRotation(Vec3::sAxisY(),yaw);
            if(n==proxies.size()) proxies.push_back(add(new BoxShape(j(h),0),p,EMotionType::Kinematic,q)->GetID());
            auto id=proxies[n++];
            auto shape=api.GetShape(id);
            if(read(static_cast<const BoxShape*>(shape.GetPtr())->GetHalfExtent())!=h)
                api.SetShape(id,new BoxShape(j(h),0),false,EActivation::DontActivate);
            api.SetPositionAndRotationWhenChanged(id,j(p),q,EActivation::DontActivate);
        };
        for(int i=0;i<int(w.dynamic.size());++i) if(i!=fleet.truck.cargo && std::none_of(fleet.others.begin(),fleet.others.end(),
            [i](const Truck& other){return i==other.cargo;})) {
            auto& o=w.dynamic[i];
            proxy(o.center,o.half,o.yaw);
        }
        for(auto b:people) proxy((b.hi+b.lo)*.5f,(b.hi-b.lo)*.5f,0);
        while(proxies.size()>n) {
            api.RemoveBody(proxies.back());
            api.DestroyBody(proxies.back());
            proxies.pop_back();
        }
    }
    // A stable constraint owner per chassis, all sharing the same terrain and solver.
    struct Rig {
        RigidWorld& world;
        PhysicsSystem& system;
        Soil*& soil;
        explicit Rig(RigidWorld& w) : world(w),system(w.system),soil(w.soil) {}
        RefConst<Shape> shell;
        Body* chassis{};
#ifdef TOP_HYBRID_VEHICLES
        Ref<HybridSuspension> suspension;
#else
        Ref<VehicleConstraint> suspension;
#endif
        float kg{},fuelAtWeigh{};
        Vec centre{};

        std::array<float,8> grip{};
        bool soft{};
        int stalled{};
        // Match road forces and deformation to the same physical contact.
        bool onSoil(const Wheel& wheel) const {
            if(!soil || !wheel.HasContact() || wheel.GetContactNormal().GetY()<=.55f) return false;
            auto p=read(wheel.GetContactPosition());
            if(soil->area.column(p.x,p.z)) {
                auto id=wheel.GetContactBodyID();
                if(soil->regional()) {
                    // A ray landing exactly on a seam can touch either neighbour.
                    for(auto& [cell,patch]:world.rolling) if(id==patch.id) return true;
                    return false;
                }
                if(id==world.sector) return true;
                // Streamed cells also contain buildings. Reject their roofs.
                auto cell=world.groundCells.find(regionAt(p.x,p.z));
                return cell!=world.groundCells.end() && cell->second==id &&
                       std::abs(world.terrainSource->ground(p.x,p.z)-p.y)<.08f;
            }
            if(!soil->area.contains(p.x,p.z)) return false;
            auto& a=soil->area;
            int tile=int((p.z-a.z)/8)*a.columns+int((p.x-a.x)/8);
            return world.patches[tile].id==wheel.GetContactBodyID();
        }
        VehicleSpec const* spec{};
        Road contact(const Wheel& wheel,float force) const {
            return Road::footprint({read(wheel.GetContactPosition()),read(wheel.GetContactLongitudinal()),
                                    spec->patchLength(force,soft),spec->width,force,0,tickSeconds},soil);
        }
        Road road(const Wheel& wheel) const {
            return onSoil(wheel) ? contact(wheel,load(wheel)) : world.firm;
        }
        float load(const Wheel& wheel) const {
#ifdef TOP_HYBRID_VEHICLES
            float normal=suspension->load(wheel);
#else
            float normal=wheel.GetSuspensionLambda()/(tickSeconds/collisionSteps);
#endif
            return std::clamp(normal,0.f,kg*9.81f);
        }
        void weigh(const Truck& v) {
            if(std::abs(v.mass-kg)<.1f && infantry::length(v.centre-centre)<.0001f) return;
            centre=v.centre;
            kg=v.mass;
            fuelAtWeigh=float(v.fuel);
            RefConst<Shape> shifted=new OffsetCenterOfMassShape(shell,j(centre)-shell->GetCenterOfMass());
            system.GetBodyInterface().SetShape(chassis->GetID(),shifted,true,EActivation::Activate);
            // Dry shell plus payload point masses about the loaded centre.
            auto props=shell->GetMassProperties();
            props.ScaleToMass(v.spec().dryKg);
            props.Translate(-j(centre));
            auto load=[&](float mass,Vec p) {
                MassProperties point;
                point.mMass=mass;
                point.Translate(j(p-centre));
                props.mInertia+=point.mInertia;
            };
            load(fuelAtWeigh*.83f,{0,0,-1});
            if(v.walkingKg) load(v.walkingKg,v.walkingCentre);
            load(v.freightKg,{0,.55f,-1.55f});
            for(int i=0;i<v.spec().capacity;++i) load(v.loads[i],v.spec().seats[i]-Vec{0,.46f,0});
            props.mInertia(3,3)=1;
            props.mMass=kg;
            chassis->GetMotionProperties()->SetMassProperties(EAllowedDOFs::All,props);
        }
        // The first active tick owns the loaded mass and centre of gravity.
        void mount(const Truck& v) {
            spec=&v.spec();
            StaticCompoundShapeSettings compound;
            for(int i=0;i<v.spec().modules;++i) {
                auto m=v.spec().shell[i];
                compound.AddShape(j(m.center),Quat::sIdentity(),new BoxShape(j(m.half),.02f));
            }
            auto shape=compound.Create();
            if(shape.HasError()) throw std::runtime_error("Invalid vehicle hull");
            shell=shape.Get();
            chassis=world.add(shell,v.body.pose.o,EMotionType::Dynamic,Quat::sRotation(Vec3::sAxisY(),std::atan2(v.body.pose.z.x,v.body.pose.z.z)));
            weigh(v);
            VehicleConstraintSettings settings;
            settings.mMaxPitchRollAngle=JPH_PI;
            auto* drive=new WheeledVehicleControllerSettings;
            settings.mController=drive;
            drive->mEngine.mMinRPM=spec->idleRpm;
            drive->mEngine.mMaxRPM=spec->maxRpm;
            drive->mTransmission.mGearRatios.assign(spec->gears.begin(),spec->gears.end());
            drive->mTransmission.mReverseGearRatios[0]=-spec->reverse;
            drive->mTransmission.mShiftDownRPM=spec->idleRpm+spec->downshift*(spec->maxRpm-spec->idleRpm);
            drive->mTransmission.mShiftUpRPM=spec->idleRpm+spec->upshift*(spec->maxRpm-spec->idleRpm);
            drive->mDifferentials.resize((v.spec().count+1)/2);
            settings.mAntiRollBars.resize(v.spec().count/2);
            for(int i=0;i<v.spec().count;++i) {
                auto* wheel=new WheelSettingsWV;
                wheel->mPosition=j(v.spec().mounts[i]);
                wheel->mRadius=v.spec().radius;
                wheel->mWidth=v.spec().width;
                wheel->mSuspensionMinLength=spec->suspensionMin;
                wheel->mSuspensionMaxLength=spec->suspensionMax;
                // Size each spring for 115 mm static sag at dry weight.
                // Payload and COM changes then compress individual corners.
                float mass=v.spec().dryKg/v.spec().count;
                float stiffness=mass*9.81f/spec->sag;
                wheel->mSuspensionSpring={ESpringMode::StiffnessAndDamping,stiffness,spec->damping*std::sqrt(stiffness*mass)};
                wheel->mInertia=.5f*v.spec().wheelKg*wheel->mRadius*wheel->mRadius;
                wheel->mMaxSteerAngle=spec->authored ? spec->steering[i] : i<2 ? spec->maxSteer : i<4 ? v.spec().secondSteer : 0;
                wheel->mMaxHandBrakeTorque=spec->authored ? spec->parkingTorque[i] : i<v.spec().count/2 ? 0 : v.spec().parking;
                wheel->mMaxBrakeTorque=v.spec().brake;
                settings.mWheels.push_back(wheel);
                if(i%2==0) {
                    auto& axle=drive->mDifferentials[i/2];
                    // Jolt accepts a single driven wheel with no opposite
                    // output. Anti-roll bars always require a physical pair.
                    axle.mLeftWheel=i;
                    axle.mRightWheel=-1;
                    if(i+1<v.spec().count) {
                        auto& bar=settings.mAntiRollBars[i/2];
                        bar.mLeftWheel=i;
                        axle.mRightWheel=bar.mRightWheel=i+1;
                    }
                    axle.mEngineTorqueRatio=spec->authored ? spec->driveWeights[i/2] : 2.f/v.spec().count;
                }
            }
#ifdef TOP_HYBRID_VEHICLES
            Ref<WheelContacts> tester=new WheelContacts(world.sector,*spec);
            suspension=new HybridSuspension(*chassis,settings,*tester);
#else
            suspension=new VehicleConstraint(*chassis,settings);
            suspension->SetVehicleCollisionTester(new WheelContacts(world.sector,*spec));
#endif
            suspension->SetCombineFriction([this](uint i,float& x,float& y,const Body&,const SubShapeID&) {
                auto wheel=suspension->GetWheel(i);
                float scale=grip[i]*road(*wheel).grip;
                x*=scale;
                y*=scale;
            });
            system.AddConstraint(suspension);
            system.AddStepListener(suspension);

        }
        ~Rig() {
            if(!suspension) return;
            system.RemoveStepListener(suspension);
            system.RemoveConstraint(suspension);
        }
        void input(Truck& v,DriveInput in) {
            weigh(v);
            auto& controller=*static_cast<WheeledVehicleController*>(suspension->GetController());
            auto& engine=controller.GetEngine();
            auto& gearbox=controller.GetTransmission();
            // Bias towards the slower wheels progressively, avoiding a near
            // binary torque switch on small speed differences in corners.
            float bias=v.locked ? 1.30f : 2.5f;
            controller.SetDifferentialLimitedSlipRatio(bias);
            for(auto& diff:controller.GetDifferentials()) {
                diff.mDifferentialRatio=v.spec().finalDrive*(v.low ? v.spec().reduction : 1);
                diff.mLimitedSlipRatio=bias;
            }
            engine.mMaxTorque=v.running ? v.spec().torque*v.condition[1] : 0;
            bool engaged=v.running && v.direction;
            gearbox.mMode=engaged && v.direction>0 ? ETransmissionMode::Auto : ETransmissionMode::Manual;
            if(!engaged || v.direction<0) gearbox.Set(engaged ? -1 : 0,engaged ? 1.f : 0.f);
            else if(gearbox.GetCurrentGear()<0) gearbox.Set(1,1);
            float pedal=engaged ? saturate(in.throttle)*v.direction : 0;
            // Under sustained wheelspin, RPM can stay above the normal
            // downshift threshold even when the chassis has stopped.
            int spinning=0;
            for(int i=0;i<v.spec().count;++i)
                spinning+=v.wheels[i].contact && v.wheels[i].slip>.5f;
            bool recover=pedal>.5f && !v.park && !in.handbrake && !in.brake && v.speed()<.7f &&
                         spinning>=2 && gearbox.GetCurrentGear()>1 && gearbox.GetClutchFriction()>.95f;
            stalled=recover ? stalled+1 : 0;
            if(stalled>=45) {
                gearbox.Set(gearbox.GetCurrentGear()-1,1.f);
                stalled=0;
            }
            v.steerStep(in.steer);
            soft=v.soft;
            float resistance=0;
            for(int i=0;i<v.spec().count;++i) {
                grip[i]=.18f+.82f*v.condition[3+i];
                auto& wheel=*suspension->GetWheel(i);
                if(wheel.HasContact()) {
                    float force=load(wheel);
                    auto surface=onSoil(wheel) ? contact(wheel,force) : world.firm;
                    resistance+=surface.resistance*force/(kg*9.81f);
                }
            }
            controller.SetDriverInput(pedal,v.steer,saturate(in.brake),(v.park || in.handbrake) ? 1.f : 0.f);
            if(v.running || in.brake || v.speed()>.05f) system.GetBodyInterface().ActivateBody(chassis->GetID());
            workStats.rolling=resistance;
            workStats.throttle=pedal;
            workStats.wheelCount=v.spec().count;
            Vec previous=v.body.velocity;
            Vec planar={previous.x,0,previous.z};
            // Ploughing load on the belly increases as clearance disappears.
            if(soil) for(float z:{-spec->bellyLength,0.f,spec->bellyLength}) {
                Vec belly=v.body.pose.point({0,spec->bellyHeight,z});
                if(soil->area.contains(belly.x,belly.z))
                    resistance+=.16f*saturate((soil->ground(belly.x,belly.z)+.025f-belly.y)/.025f);
            }
            workStats.belly=resistance-workStats.rolling;
            if(infantry::length(planar)>.08f)
                chassis->AddForce(j(infantry::unit(planar)*(-kg*9.81f*resistance)));
        }
        void readback(Truck& v) {
            auto& controller=*static_cast<WheeledVehicleController*>(suspension->GetController());
            auto& engine=controller.GetEngine();
            auto& gearbox=controller.GetTransmission();
            auto previous=v.body.velocity;
            v.body={frame(chassis->GetWorldTransform()),read(chassis->GetLinearVelocity()),read(chassis->GetAngularVelocity())};
            v.shock=infantry::length(previous-v.body.velocity);
            v.rpm=v.running ? engine.GetCurrentRPM() : 0;
            v.gear=gearbox.GetCurrentGear();
            for(int i=0;i<v.spec().count;++i) {
                auto wheel=static_cast<const WheelWV*>(suspension->GetWheel(i));
                auto& sample=workStats.wheels[i];
                sample={};
                if(wheel->HasContact()) {
                    Vec at=read(wheel->GetContactPosition());
                    bool ground=onSoil(*wheel);
                    auto n=ground ? soil->sample(at) : SoilNode{};
                    float force=load(*wheel);
                    float patch=spec->patchLength(force,soft);
                    Vec forward=read(wheel->GetContactLongitudinal());
                    auto surface=ground ? Road::footprint({at,forward,patch,spec->width,force,0,tickSeconds},soil) : world.firm;
                    auto relative=chassis->GetPointVelocity(wheel->GetContactPosition())-wheel->GetContactPointVelocity();
                    float slip=std::abs(wheel->GetAngularVelocity()*spec->radius-relative.Dot(wheel->GetContactLongitudinal()));
                    sample={force,surface.grip*grip[i],surface.resistance,.001f*force/(patch*spec->width),
                            patch,slip,at.x,at.z,n.depth,n.packing,n.churn,ground ? int(soil->area.material(at.x,at.z)) : 0};
                    if(ground) soil->submit({at,forward,patch,spec->width,force,slip,tickSeconds});
                }
                v.wheels[i]={frame(suspension->GetWheelWorldTransform(i,Vec3::sAxisX(),Vec3::sAxisY())),
                    wheel->GetSuspensionLength(),wheel->mLongitudinalSlip,wheel->mLateralSlip,wheel->HasContact()};
            }
        }
    };
    std::vector<std::unique_ptr<Rig>> rigs;
};
const char* vehicleModel() {
#if defined(TOP_HYBRID_VEHICLES)
    return "hybrid-force-1";
#elif defined(TOP_HYBRID_CONTACTS)
    return "hybrid-contact-1";
#else
    return "";
#endif
}
VehiclePhysics::VehiclePhysics()=default;
VehiclePhysics::~VehiclePhysics()=default;
VehiclePhysics::VehiclePhysics(VehiclePhysics&&) noexcept=default;
VehiclePhysics& VehiclePhysics::operator=(VehiclePhysics&&) noexcept=default;

void VehiclePhysics::prepare(const World& w) {
    if(!enabled || runtime) return;
    static Registry registry;
    runtime=std::make_unique<RigidWorld>(w);
}

// Record only the stable ordered rigs. Streaming creates transient Jolt IDs,
// so rebuild the surrounding terrain and proxies from the restored world.
std::string VehiclePhysics::suspensionState() const {
    if(!runtime || runtime->rigs.empty()) return {};
    StateRecorderImpl stream;
    // Preserve the previous substep duration used for constraint warm starting.
    runtime->system.SaveState(stream,EStateRecorderState::Global);
    for(auto& rig:runtime->rigs) {
        // A small fuel change can be below the mass rebuild threshold.
        // Recreate the actual mounted inertia before restoring impulses.
        stream.Write(rig->kg);
        stream.Write(rig->centre);
        stream.Write(rig->fuelAtWeigh);
        rig->chassis->SaveState(stream);
        rig->suspension->SaveState(stream);
        stream.Write(rig->stalled);
        stream.Write(rig->grip);
    }
    if(*vehicleModel()) return vehicleModel()+stream.GetData();
    return stream.GetData();
}
void VehiclePhysics::restoreSuspension(const std::string& saved) {
    if(saved.empty()) return;
    if(!runtime || !runtime->rigs.empty()) throw std::runtime_error("Expected fresh vehicle physics");
    for(size_t i=0;i<size();++i) {
        auto rig=std::make_unique<RigidWorld::Rig>(*runtime);
        rig->mount(at(i));
        runtime->rigs.push_back(std::move(rig));
    }
    if(saved.size()!=suspensionState().size()) throw std::runtime_error("Vehicle state layout mismatch");
    StateRecorderImpl stream;
    const std::string_view model=vehicleModel();
    if(!saved.starts_with(model)) throw std::runtime_error("Vehicle model mismatch");
    stream.WriteBytes(saved.data()+model.size(),saved.size()-model.size());
    stream.Rewind();
    if(!runtime->system.RestoreState(stream)) throw std::runtime_error("Invalid physics clock");
    size_t index=0;
    for(auto& rig:runtime->rigs) {
        auto mounted=at(index++);
        float fuel{};
        stream.Read(mounted.mass);
        stream.Read(mounted.centre);
        stream.Read(fuel);
        mounted.fuel=fuel;
        rig->kg=0;
        rig->weigh(mounted);
        rig->chassis->RestoreState(stream);
        rig->suspension->RestoreState(stream);
        stream.Read(rig->stalled);
        stream.Read(rig->grip);
        BodyID id=rig->chassis->GetID();
        runtime->system.GetBodyInterface().NotifyShapeChanged(id,rig->chassis->GetShape()->GetCenterOfMass(),false,EActivation::Activate);
    }
    if(stream.IsFailed()) throw std::runtime_error("Invalid suspension state");
    runtime->system.OptimizeBroadPhase();
}

void VehiclePhysics::step(const World& w,DriveInput in,std::span<const Box> people) {
    if(!enabled) return;
    if(others.empty()) return advance(w,{&in,1},people);
    auto& controls=inputScratch.beginUse();
    controls.resize(size());
    controls.front()=in;
    advance(w,controls,people);
}
static void controls(const World& w,Truck& v,DriveInput& in) {
    // A sustained opposite pedal first stops the vehicle, then changes direction.
    if(in.reverse || in.throttle>0) {
        int requested=in.reverse ? -1 : 1;
        if(in.reverse && in.throttle>0) { in.brake=1; in.throttle=0; v.reversing=0; }
        else if(requested!=v.direction) {
            if(v.speed()>.25f) v.reversing=0;
            else if(++v.reversing>=32) { v.direction=requested; v.reversing=0; }
            in.throttle=0;
            in.brake=1;
        } else {
            v.reversing=0;
            if(in.reverse) in.throttle=1;
        }
    } else v.reversing=0;
    if(in.ignition) { if(v.running) v.running=false; else v.startEngine(); }
    if(v.speed()<.6f) {
        if(in.shift) v.direction=v.direction==-1 ? 1 : v.direction-1;
        if(in.range) v.low=!v.low;
        if(in.lock && v.spec().locking) v.locked=!v.locked;
        if(in.pressure && v.spec().inflation) v.soft=!v.soft;
    }
    if(in.parking) v.park=!v.park;
    if(in.camera && w.externalCamera) v.external=!v.external;
    if(v.fuel<=0 || v.condition[1]<=0 || v.condition[0]<=0) v.running=false;
}
static void consume(Truck& v,const DriveInput& in) {
    const auto& engine=v.spec();
    if(v.running) v.chargeAh=std::min(engine.capacityAh,v.chargeAh+engine.chargeA*tickSeconds/3600);
    float target=v.running ? engine.operatingC : engine.ambientC;
    v.temperatureC+=(target-v.temperatureC)*(1-std::exp(-tickSeconds/engine.thermalSeconds));
    float burn=v.running ? (engine.idleLph+(engine.loadedLph-engine.idleLph)*
        saturate(in.throttle)*saturate(v.rpm/engine.maxRpm))/3600.f : 0;
    v.fuel=std::max(0.,v.fuel-tickSeconds*(burn+engine.leak*(1-v.condition[2])));
}
void VehiclePhysics::advance(const World& w,std::span<DriveInput> inputs,std::span<const Box> people) {
    if(!enabled || inputs.size()!=size()) throw std::logic_error("Vehicle input count");
    auto started=profileStart();
    bool awake=runtime && !runtime->rigs.empty();
    for(size_t i=0;i<size();++i) {
        auto& v=at(i);
        controls(w,v,inputs[i]);
        awake|=!v.park || v.running || v.condition[2]!=1;
    }
    if(!awake) return;
    prepare(w);
    if(runtime->rigs.empty()) {
        for(size_t i=0;i<size();++i) {
            auto rig=std::make_unique<RigidWorld::Rig>(*runtime);
            rig->mount(at(i));
            runtime->rigs.push_back(std::move(rig));
        }
        runtime->system.OptimizeBroadPhase();
    }
    {
        TOP_FLEET_TIME(collision);
        {
            ScopeTime t{workStats.collision};
            runtime->terrainSource=&w.terrain;
            runtime->follow(w.terrain,*this);
            runtime->sync(w.terrain.soil);
        }
        runtime->obstacles(w,*this,people);
    }
    {
        ScopeTime t{workStats.solve};
        {
            TOP_FLEET_TIME(input);
            for(size_t i=size();i--;) runtime->rigs[i]->input(at(i),inputs[i]);
        }
        {
            TOP_FLEET_TIME(update);
            if(runtime->system.Update(tickSeconds,collisionSteps,&runtime->temp,&runtime->jobs)!=EPhysicsUpdateError::None)
                throw std::runtime_error("Rigid world contact capacity");
        }
        TOP_FLEET_TIME(readback);
        for(size_t i=size();i--;) {
            runtime->rigs[i]->readback(at(i));
            consume(at(i),inputs[i]);
        }
    }
    vehicleStepMs+=millisecondsSince(started);
}
}
