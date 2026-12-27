// VehiclePhysics callers use this file to advance the grounded chassis and return wheel contacts.
// It uses Jolt for suspension and collision and Soil for terrain reaction.
#include "world.hpp"
#include "fleet_probe.hpp"
#include <map>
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
#include <Jolt/Physics/Vehicle/TrackedVehicleController.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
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
    mutable bool multiple{};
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
        TOP_FLEET_TIME(support);
        TOP_FLEET_COUNT(groups);
        Candidates nearby;
        nearby.own=chassis.GetID();
        auto bounds=footprint.Transformed(chassis.GetWorldTransform());
        system.GetBroadPhaseQuery().CollideAABox(bounds,nearby);
        target=BodyID{};
        multiple=nearby.multiple;
#ifdef TOP_HYBRID_CONTACTS
        smooth=false;
#endif
        if(nearby.multiple || nearby.surface.IsInvalid()) return;
        auto* surface=system.GetBodyLockInterfaceNoLock().TryGetBody(nearby.surface);
        if(!surface || !surface->IsInBroadPhase() || !surface->IsStatic() || surface->IsSensor()) return;
        auto type=surface->GetShape()->GetSubType();
        if(type==EShapeSubType::Mesh || type==EShapeSubType::HeightField) target=nearby.surface;
#ifdef TOP_HYBRID_CONTACTS
        smooth=plane.prepare(*surface,bounds);
#endif
    }
    AABox sweep(Vec3Arg origin,Vec3Arg direction,float travel) const {
        AABox bounds(origin,origin);
        bounds.Encapsulate(origin+travel*direction);
        bounds.ExpandBy(Vec3::sReplicate(cylinder.GetRadius()+cylinder.GetHalfHeight()+.005f));
        return bounds;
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
        // Only a footprint wholly inside one cooked field can use its plane.
        WheelPlane local;
        bool bed=surface.GetShape()->GetSubType()==EShapeSubType::HeightField;
        auto& support=bed ? local : plane;
        bool eligible=bed ? local.prepareBed(surface,sweep(origin,direction,w->mSuspensionMaxLength)) : smooth;
        if(eligible && support.support(surface,cylinder,pose.GetAxisY(),origin,direction,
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
        BodyID surface;
        bool valid=false;
    };
    BodyID ground;
    mutable std::vector<Hit> cache;
public:
#ifdef TOP_HYBRID_CONTACTS
    bool stillOnSector(PhysicsSystem& system,const Body& chassis) const {
        if(ground.IsInvalid() || target!=ground) return false;
        gather(system,chassis);
        return target==ground;
    }
    bool fullySupported(size_t count) const { return supported==count; }
#endif
    void invalidate(BodyID field) {
        for(auto& hit:cache) if(hit.valid && hit.surface==field) hit.valid=false;
    }
    std::vector<unsigned char> absent;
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
        // on every substep. Bed writes invalidate sleeping hits before solving.
        const bool shared=vehicle.GetNumStepsBetweenCollisionTestActive()==1 &&
                          vehicle.GetNumStepsBetweenCollisionTestInactive()==1;
#ifdef TOP_HYBRID_CONTACTS
        if(i==0 || !shared) supported=0;
#endif
        if(shared && i==0) gather(system,*vehicle.GetVehicleBody());
        if(!absent.empty() && absent[i]) return false;
        auto& hit=cache[i];
        const bool asleep=!vehicle.GetVehicleBody()->IsActive();
        if(asleep) {
            auto rotation=vehicle.GetWheelWorldTransform(i,Vec3::sAxisY(),Vec3::sAxisX()).GetRotation();
            if(hit.valid && origin==hit.origin && direction==hit.direction && rotation==hit.rotation) {
                Nearby nearby;
                nearby.own=own;
                nearby.ground=hit.surface;
                auto w=vehicle.GetWheel(i)->GetSettings();
                float reach=w->mSuspensionMaxLength+w->mWidth*.5f+w->mRadius+.05f;
                if(!shared || target!=hit.surface) system.GetBroadPhaseQuery().CollideSphere(origin,reach,nearby);
                if(!nearby.blocked) {
                    body=system.GetBodyLockInterfaceNoLock().TryGetBody(hit.surface);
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
        // A chassis often spans several 8 m fields. Resolve a unique field
        // for the individual tyre, retaining Jolt ordering for mixed hits.
        if(shared && multiple) {
            Candidates local;
            local.own=own;
            system.GetBroadPhaseQuery().CollideAABox(sweep(origin,direction,vehicle.GetWheel(i)->GetSettings()->mSuspensionMaxLength),local);
            if(!local.multiple && !local.surface.IsInvalid()) {
                auto* field=system.GetBodyLockInterfaceNoLock().TryGetBody(local.surface);
                if(field && field->IsStatic() && !field->IsSensor() &&
                   field->GetShape()->GetSubType()==EShapeSubType::HeightField) surface=field;
            }
        }
        if(surface) {
            if(!terrainCast(*surface,vehicle,i,origin,direction,body,sub,point,normal,length)) return false;
        } else if(!VehicleCollisionTesterCastCylinder::Collide(system,vehicle,i,origin,direction,own,body,sub,point,normal,length))
            return false;
        if(asleep && (body->GetID()==ground ||
                      (body->IsStatic() && body->GetShape()->GetSubType()==EShapeSubType::HeightField))) {
            hit.surface=body->GetID();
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
    std::vector<float> forces;
public:
    HybridSuspension(Body& b,const VehicleConstraintSettings& s,const WheelContacts& tester)
        : VehicleConstraint(b,s),contacts(tester),forces(s.mWheels.size()) { SetVehicleCollisionTester(&tester); }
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
    float load(const Wheel& wheel,uint index) const {
        return selected ? forces[index] : wheel.GetSuspensionLambda()/(tickSeconds/collisionSteps);
    }
    struct Listener final : PhysicsStepListener {
        HybridSuspension& rig;
        explicit Listener(HybridSuspension& r):rig(r) {}
        bool resting{};
        void OnStep(const PhysicsStepListenerContext& context) override {
            auto& body=*rig.GetVehicleBody();
            if(resting && !body.IsActive() && !rig.IsActive() &&
               rig.contacts.stillOnSector(*context.mPhysicsSystem,body)) {
                TOP_FLEET_COUNT(idleTicks);
                return;
            }
            static_cast<PhysicsStepListener&>(rig).OnStep(context);
        }
    } listener{*this};
    void SetupVelocityConstraint(float dt) override {
        auto& b=*GetVehicleBody();
        auto* ctrl=static_cast<WheeledVehicleController*>(GetController());
        [[maybe_unused]] bool prior=selected;
        selected=contacts.fullySupported(GetWheels().size()) && b.GetLinearVelocity().LengthSq()>9.f &&
                 !ctrl->GetBrakeInput() && !ctrl->GetHandBrakeInput();
        if(selected) for(auto* w:GetWheels()) {
            if(!w->HasContact() || w->GetSuspensionLength()<=w->GetSettings()->mSuspensionMinLength ||
               w->GetContactNormal().GetY()<.9f) {
                selected=false;
                break;
            }
        }
        if(prior!=selected) TOP_FLEET_COUNT(switches);
        if(!selected) {
            std::fill(forces.begin(),forces.end(),0.f);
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
        TOP_FLEET_TIME(forces);
        TOP_FLEET_COUNT(forceSteps);
        auto& b=*GetVehicleBody();
        Vec3 total=Vec3::sZero(),torque=Vec3::sZero();
        const float inverseMass=b.GetMotionProperties()->GetInverseMass();
        const auto inertia=b.GetInverseInertia();
        std::fill(forces.begin(),forces.end(),0.f);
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
            // Point response includes the angular velocity from an off-centre impulse.
            auto lever=(p-b.GetCenterOfMassPosition()).Cross(f);
            float inverseResponse=inverseMass+lever.Dot(inertia*lever);
            float mass=1.f/(inverseMass*GetWheels().size());
            float drive=(s.mRadius*w.GetAngularVelocity()-v.Dot(f))/(inverseResponse+s.mRadius*s.mRadius/s.mInertia);
            float forward=std::clamp(drive,-cap,cap);
            float lateral=std::clamp(-v.Dot(r)*mass,-side,side);
            float scale=1/std::sqrt(std::max(1.f,forward*forward/(cap*cap+1e-9f)+lateral*lateral/(side*side+1e-9f)));
#ifdef TOP_FLEET_PROFILE
            if(i==0) {
                fleetProbe.load=forces[i];
                fleetProbe.slip=w.mLongitudinalSlip;
                fleetProbe.driveImpulse=forward*scale;
            }
#endif
            w.ApplyTorque(-forward*scale*s.mRadius/dt,dt);
            Vec3 impulse=n*norm+(f*forward+r*lateral)*scale;
            total+=impulse;
            torque+=(p-b.GetCenterOfMassPosition()).Cross(impulse);
        }
        b.AddImpulse(total);
        b.AddAngularImpulse(torque);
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
    std::vector<float> scratchHeights;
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
#ifdef TOP_HYBRID_CONTACTS
        BedSupport support{};
#endif
        // Exact samples only for edited, resident regional fields. Jolt's
        // compressed copy cannot provide the border without rounding drift.
        std::vector<float> samples{};
        float base[5][5]{};
        float bed(int i,int j) const {
            int u=std::min(i/20,3),v=std::min(j/20,3);
            float a=(i-20*u)*.05f,b=(j-20*v)*.05f;
            return base[v][u]*(1-std::max(a,b))+base[v+1][u+1]*std::min(a,b)+
                   (a>b ? base[v][u+1]*(a-b) : base[v+1][u]*(b-a));
        }
    };
    void upload(Patch& patch,int x,int z,int width,int height,const float* data) {
        auto com=patch.field->GetCenterOfMass();
        {
            ScopeTime timer{workStats.heightUpload};
            patch.field->SetHeights(x,z,width,height,data,size,temp);
        }
        ScopeTime timer{workStats.shapeNotify};
        system.GetBodyInterface().NotifyShapeChanged(patch.id,com,false,EActivation::DontActivate);
#ifdef TOP_HYBRID_CONTACTS
        int halo=int(patch.field->GetBlockSize());
        patch.support.invalidate(x-halo,z-halo,width+2*halo,height+2*halo);
#endif
        // Wake every suspension that can reach the edited bed, including seams.
        auto base=system.GetBodyInterface().GetPosition(patch.id);
        for(auto& r:rigs) {
            r->tester->invalidate(patch.id);
            if(r->chassis->IsActive()) continue;
            auto pos=r->chassis->GetPosition()-base;
            float margin=r->reach+.1f*patch.field->GetBlockSize();
            if(pos.GetX()>=x*.1f-margin && pos.GetX()<=(x+width)*.1f+margin &&
               pos.GetZ()>=z*.1f-margin && pos.GetZ()<=(z+height)*.1f+margin)
                system.GetBodyInterface().ActivateBody(r->chassis->GetID());
        }
        ++workStats.patches;
    }
    // One union of all contacts per field. A newly resident field, missed
    // edits or a replaced save require an authoritative full sample.
    // Jolt 5.3 returned contacts beyond an 84-sample tile after edits.
    // Use a complete 32 x 32 block hierarchy, padding only with no-collision
    // samples. Both fixed and streamed tiles still span exactly 8 metres.
    static constexpr int fieldBlock=3,size=32*fieldBlock;
    static_assert(size>Soil::side);
    template<class Sample>
    void refresh(Patch& patch,const Soil& ground,int key,Sample sample) {
        auto it=ground.bedEdits.find(key);
        const Soil::BedEdit empty{};
        const auto& edit=it==ground.bedEdits.end() ? empty : it->second;
        // A fresh, untouched field already has its authored samples. Uploading
        // them again on restore changes Jolt quantisation on pristine slopes.
        if(patch.field && !patch.revision && !edit.revision) {
            patch.epoch=ground.restoreEpoch;
            return;
        }
        bool reset=!patch.field || patch.epoch!=ground.restoreEpoch;
        if(!reset && patch.revision==edit.revision) return;
        int x=0,z=0,width=size,height=size;
        // Establish the same quantisation across a pristine field on its
        // first deformation. Jolt creation and SetHeights round differently.
        bool incremental=!reset && patch.revision && edit.revision && patch.revision==edit.previous;
        if(incremental) {
            int block=int(patch.field->GetBlockSize());
            // Jolt recompresses neighbouring samples. Supply an exact border
            // so repeated rut edits don't accumulate error at the contact.
            x=std::max(0,edit.x0/block-1)*block;
            z=std::max(0,edit.z0/block-1)*block;
            width=std::min(size,(edit.x1/block+2)*block)-x;
            height=std::min(size,(edit.z1/block+2)*block)-z;
        }
        bool keep=ground.regional() && edit.revision;
        auto& samples=keep ? patch.samples : scratchHeights;
        {
            ScopeTime timer{workStats.heightSampling};
            samples.resize(size*size,HeightFieldShapeConstants::cNoCollisionValue);
            // SetHeights needs the aligned border, but only the dirty
            // rectangle inside it needs fresh samples from the terrain.
            int left=x,top=z,right=std::min(x+width,Soil::side+1),bottom=std::min(z+height,Soil::side+1);
            if(incremental && keep) {
                left=edit.x0; top=edit.z0; right=edit.x1+1; bottom=edit.z1+1;
            }
            for(int j=top;j<bottom;++j) for(int i=left;i<right;++i)
                samples[j*size+i]=sample(i,j);
            workStats.heightSamples+=(right-left)*(bottom-top);
        }
        if(patch.field) upload(patch,x,z,width,height,samples.data()+z*size+x);
        patch.revision=edit.revision;
        patch.epoch=ground.restoreEpoch;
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
    bool preparedFields{};
    void activity(const Terrain& terrain,VehiclePhysics& fleet,bool warming=false) {
        auto& soil=*terrain.soil;
        auto& needed=nearCells.beginUse();
        for(size_t i=0;i<fleet.size();++i) {
            Vec p=fleet.at(i).body.pose.o;
            float reach=std::max(10.f,fleet.at(i).spec().halfLength+4);
            for(int z=int(std::floor((p.z-reach)/8));z<=int(std::floor((p.z+reach)/8));++z)
                for(int x=int(std::floor((p.x-reach)/8));x<=int(std::floor((p.x+reach)/8));++x)
                    if(soil.area.surveyed(x*8+4,z*8+4)) needed.emplace_back(x,z);
        }
        auto& api=system.GetBodyInterface();
        std::sort(needed.begin(),needed.end());
        needed.erase(std::unique(needed.begin(),needed.end()),needed.end());
        std::erase_if(rolling,[&](const auto& pair){
            if(std::binary_search(needed.begin(),needed.end(),pair.first)) return false;
            if(pair.second.id.IsInvalid()) return true;
            for(auto& r:rigs) r->tester->invalidate(pair.second.id);
            api.RemoveBody(pair.second.id);
            api.DestroyBody(pair.second.id);
            return true;
        });
        // Cook at most one field per cold tick. Defer body insertion until
        // activation so body IDs, broad-phase order and saves stay unchanged.
        bool cooked=false;
        for(auto cell:needed) {
            if(warming && rolling.contains(cell)) continue;
            if(warming && cooked) return;
            auto [it,added]=rolling.try_emplace(cell);
            auto& patch=it->second;
            int x=cell.first*8,z=cell.second*8;
            if(added) {
                ScopeTime timer{workStats.heightSampling};
                for(int j=0;j<5;++j) for(int i=0;i<5;++i)
                    patch.base[j][i]=terrain.node(x+i*2,z+j*2);
            }
            int key=soil.address({float(x),0,float(z)}).first;
            if(!added && patch.id.IsInvalid()) {
                // A cold edit must be cooked from scratch. SetHeights uses
                // different quantisation from a newly created field.
                auto edit=soil.bedEdits.find(key);
                unsigned current=edit==soil.bedEdits.end()?0:edit->second.revision;
                if(patch.revision!=current || patch.epoch!=soil.restoreEpoch) patch.field=nullptr;
            }
            refresh(patch,soil,key,[&](int i,int j){
                auto [tile,offset]=soil.address({x+.1f*i,0,z+.1f*j});
                return patch.bed(i,j)-soil.area.map->initialWear(x+.1f*i,z+.1f*j)-.001f*soil.entry(tile,offset).depth;
            });
            if(!patch.field) {
                float low=patch.base[0][0],high=low;
                for(auto& row:patch.base) for(float h:row) {
                    low=std::min(low,h); high=std::max(high,h);
                }
                auto& heights=patch.revision ? patch.samples : scratchHeights;
                HeightFieldShapeSettings config(heights.data(),Vec3::sZero(),Vec3(.1f,1,.1f),size);
                config.mBlockSize=fieldBlock;
                config.mMinHeightValue=low-1; config.mMaxHeightValue=high+1;
                config.mBitsPerSample=8;
                auto result=config.Create();
                if(result.HasError()) throw std::runtime_error("Invalid activity heightfield");
                patch.field=static_cast<HeightFieldShape*>(result.Get().GetPtr());
                cooked=true;
            }
            if(!warming && patch.id.IsInvalid()) {
                auto* body=add(patch.field,{float(x),0,float(z)},EMotionType::Static);
                patch.id=body->GetID();
#ifdef TOP_HYBRID_CONTACTS
                body->SetUserData(reinterpret_cast<uint64>(&patch.support));
#endif
            }
        }
        if(warming) preparedFields=true;
    }
    void follow(const Terrain& surface,VehiclePhysics& fleet) {
        if(!surface.streamed) return;
        bool procedural=surface.landmarks && surface.landmarks->stream;
        bool fine=surface.soil && surface.soil->regional();
        if(fine) activity(surface,fleet);
        auto& required=nearCells.beginUse();
        for(size_t i=0;i<fleet.size();++i) {
            Vec p=fleet.at(i).body.pose.o;
            if(!procedural && std::max(std::abs(p.x),std::abs(p.z))<480) continue;
            for(int z=int(std::floor((p.z-32)/64));z<=int(std::floor((p.z+32)/64));++z)
                for(int x=int(std::floor((p.x-32)/64));x<=int(std::floor((p.x+32)/64));++x) {
                    if(!procedural && x>=-8 && x<8 && z>=-8 && z<8) continue;
                    if(surface.contains(x*64+32,z*64+32)) required.emplace_back(x,z);
                }
        }
        auto& api=system.GetBodyInterface();
        std::sort(required.begin(),required.end());
        required.erase(std::unique(required.begin(),required.end()),required.end());
        for(auto it=groundCells.begin();it!=groundCells.end();) {
            if(std::binary_search(required.begin(),required.end(),it->first)) { ++it; continue; }
            if(!it->second.IsInvalid()) {
                api.RemoveBody(it->second);
                api.DestroyBody(it->second);
            }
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
            // Empty immutable cells are already resolved until they leave range.
            if(mesh.empty()) { groundCells.emplace(cell,BodyID{}); continue; }
            auto shape=MeshShapeSettings(mesh).Create();
            if(shape.HasError()) throw std::runtime_error("Invalid terrain collision");
            groundCells.emplace(cell,add(shape.Get(),base,EMotionType::Static)->GetID());
        }
    }
    void terrain(const World& w) {
        // Samples 0..80 include the neighbour edge. Padding is non-colliding.
        constexpr int n=size;
        auto& a=w.soilArea;
        patches.reserve(a.rows*a.columns); // Stable addresses for collision metadata.
        std::vector<float> samples(n*n,HeightFieldShapeConstants::cNoCollisionValue);
        for(int z=0;z<a.rows;++z) for(int x=0;x<a.columns;++x) {
            for(int j=0;j<=Soil::side;++j) for(int i=0;i<=Soil::side;++i)
                samples[j*n+i]=a.base(x*80+i,z*80+j);
            HeightFieldShapeSettings config(samples.data(),Vec3::sZero(),Vec3(.1f,1,.1f),n);
            config.mBlockSize=fieldBlock;
            config.mMinHeightValue=a.height ? -1.6f : -1.f;
            config.mMaxHeightValue=.5f;
            config.mBitsPerSample=8;
            Ref<HeightFieldShape> field=static_cast<HeightFieldShape*>(config.Create().Get().GetPtr());
            auto b=add(field,{float(a.x+x*8),0,float(a.z+z*8)},EMotionType::Static);
            patches.push_back({field,b->GetID(),0});
#ifdef TOP_HYBRID_CONTACTS
            b->SetUserData(reinterpret_cast<uint64>(&patches.back().support));
#endif
        }
        float borderHeight=w.terrain.streamed ? 22000.f : 5.f;
        bool sectorMesh=!a.map || a.map->habitats.empty();
        TriangleList triangles;
        if(sectorMesh || !w.terrain.streamed) {
            for(auto& t:w.landscape ? *w.landscape : w.roadMesh) {
                if(sectorMesh) triangles.emplace_back(j(t[0]),j(t[1]),j(t[2]));
                if(!w.terrain.streamed) for(auto p:t) if(std::max(std::abs(p.x),std::abs(p.z))>=w.terrain.limit)
                    borderHeight=std::max(borderHeight,std::abs(p.y)+4);
            }
        }
        if(sectorMesh) {
            MeshShapeSettings surface(triangles);
            auto shape=surface.Create();
            if(shape.HasError()) throw std::runtime_error("Missing or invalid vehicle collision surface");
            sector=add(shape.Get(),{},EMotionType::Static)->GetID();
        }
        auto block=[&](Vec p,Vec h){add(new BoxShape(j(h),0),p,EMotionType::Static);};
        for(auto& b:w.solids) block((b.hi+b.lo)*.5f,(b.hi-b.lo)*.5f);
        float edge=w.terrain.limit+.5f;
        for(float sign:{-1.f,1.f}) {
            block({edge*sign-w.terrain.originX,0,float(-w.terrain.originZ)},{.5f,borderHeight,edge});
            block({float(-w.terrain.originX),0,edge*sign-w.terrain.originZ},{edge,borderHeight,.5f});
        }
    }
    void sync(Soil* surface) {
        soil=surface;
        firm=Road::sample({},nullptr);
        if(!soil) return;
        for(int k=0;k<soil->fineCount();++k) {
            refresh(patches.at(k),*soil,k,[&](int i,int j){
                return soil->elevation(Soil::side*(k%soil->area.columns)+i,
                                       Soil::side*(k/soil->area.columns)+j);
            });
        }
    }
    explicit RigidWorld(const World& w) {
        system.Init((w.terrain.streamed ? 8192 : 1024)+uint(w.solids.size()),0,4096,2048,layers,layers,layers);
        terrain(w);
    }
    // The pedestrian and handling solvers own these bodies. Mirror their
    // current solid bounds, excluding occupants and secured freight.
    void obstacles(const World& w,const VehiclePhysics& fleet,std::span<const Box> people,std::span<const MovingSupport> moving) {
        auto& api=system.GetBodyInterface();
        std::size_t n=0;
        auto proxy=[&](Vec p,Vec h,float yaw,const MovingSupport* motion=nullptr) {
            auto q=Quat::sRotation(Vec3::sAxisY(),yaw);
            if(n==proxies.size()) proxies.push_back(add(new BoxShape(j(h),0),p,EMotionType::Kinematic,q)->GetID());
            auto id=proxies[n++];
            auto shape=api.GetShape(id);
            if(read(static_cast<const BoxShape*>(shape.GetPtr())->GetHalfExtent())!=h)
                api.SetShape(id,new BoxShape(j(h),0),false,EActivation::DontActivate);
            api.SetPositionAndRotationWhenChanged(id,j(p),q,EActivation::DontActivate);
            if(motion) api.MoveKinematic(id,j(motion->next),Quat::sRotation(Vec3::sAxisY(),motion->nextYaw),tickSeconds);
            else if(api.IsActive(id)) api.SetLinearAndAngularVelocity(id,Vec3::sZero(),Vec3::sZero());
        };
        for(int i=0;i<int(w.dynamic.size());++i) if(i!=fleet.truck.cargo && std::none_of(fleet.others.begin(),fleet.others.end(),
            [i](const Truck& other){return i==other.cargo;})) {
            auto& o=w.dynamic[i];
            proxy(o.center,o.half,o.yaw);
        }
        for(auto b:people) proxy((b.hi+b.lo)*.5f,(b.hi-b.lo)*.5f,0);
        for(auto& deck:moving) proxy(deck.centre,deck.half,deck.yaw,&deck);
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
        Ref<WheelContacts> tester;
        std::vector<Body*> pieces;
        std::vector<unsigned char> settled;
        Ref<TwoBodyConstraint> cable;
        Body *endA{},*endB{};
        bool bar{},deck{};
        Vec anchor{};
        int origin{},socket{};
        void disconnect() {
            if(cable) {system.RemoveConstraint(cable);cable=nullptr;}
        }
        void split(const Truck& v) {
            if(pieces.size()>v.loose.size()) {
                for(auto& rig:world.rigs) rig->disconnect();
                auto& api=system.GetBodyInterface();
                for(auto b:pieces) {
                    auto id=b->GetID();
                    api.RemoveBody(id);
                    api.DestroyBody(id);
                }
                pieces.clear();
                settled.clear();
                tester->absent.assign(spec->count,false);
                rebuild(v);
                kg=0;
            }
            if(pieces.size()==v.loose.size()) return;
            tester->absent.resize(spec->count);
            for(int i=0;i<spec->count;++i) tester->absent[i]=v.missing(3+i);
            while(pieces.size()<v.loose.size()) {
                const auto& part=v.loose[pieces.size()];
                const auto& z=spec->damage.zones[part.root];
                auto f=part.body.pose;
                Mat44 transform=Mat44::sIdentity();
                transform.SetAxisX(j(f.x)); transform.SetAxisY(j(f.y)); transform.SetAxisZ(j(f.z));
                RefConst<Shape> shape;
                if(z.kind=="wheel") {
                    shape=new CylinderShape(.5f*spec->width,spec->radius,.01f);
                    transform=transform*Mat44::sRotationZ(.5f*JPH_PI);
                } else {
                    StaticCompoundShapeSettings block;
                    for(int i=0;i<int(v.sections.size());++i) if(v.sections[i].detached==int(pieces.size())) {
                        auto& child=spec->damage.zones[i];
                        if(child.half.x>0) block.AddShape(j(child.centre-z.centre),Quat::sIdentity(),new BoxShape(j(child.half),0));
                    }
                    auto made=block.Create();
                    if(made.HasError()) throw std::runtime_error("Invalid detached shape");
                    shape=made.Get();
                }
                auto b=world.add(shape,f.o,EMotionType::Dynamic,transform.GetQuaternion());
                auto props=shape->GetMassProperties();
                props.ScaleToMass(part.kg);
                b->GetMotionProperties()->SetMassProperties(EAllowedDOFs::All,props);
                b->SetLinearVelocityClamped(j(part.body.velocity));
                b->SetAngularVelocityClamped(j(part.body.spin));
                pieces.push_back(b);
                settled.push_back(0);
            }
            rebuild(v);
            kg=0;
        }
        Body* chassis{};
#ifdef TOP_HYBRID_VEHICLES
        HybridSuspension* hybrid{};
#endif
        Ref<VehicleConstraint> suspension;
        WheeledVehicleController* wheels{};
        TrackedVehicleController* tracks{};
        float belt[2]{1,1};
        enum class Activity { driving,settling,powered,asleep };
        Activity activity=Activity::settling;
        float reach{};
        float kg{},fuelAtWeigh{};
        Vec centre{};

        std::vector<float> grip;
        bool soft{};
        int stalled{};
        // Match road forces and deformation to the same physical contact.
        bool onSoil(const Wheel& wheel) const {
            if(!soil || !wheel.HasContact() || wheel.GetContactNormal().GetY()<=.55f) return false;
            auto p=read(wheel.GetContactPosition());
            if(soil->area.surveyed(p.x,p.z)) {
                auto id=wheel.GetContactBodyID();
                if(soil->regional()) {
                    // A ray landing exactly on a seam can touch either neighbour.
                    auto field=world.rolling.find({int(std::floor(p.x/8)),int(std::floor(p.z/8))});
                    if(field!=world.rolling.end() && id==field->second.id) return true;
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
        Road road(const Wheel& wheel,uint i) const {
            return onSoil(wheel) ? contact(wheel,load(wheel,i)) : world.firm;
        }
        float load(const Wheel& wheel,[[maybe_unused]] uint i) const {
#ifdef TOP_HYBRID_VEHICLES
            float normal=hybrid ? hybrid->load(wheel,i) : wheel.GetSuspensionLambda()/(tickSeconds/collisionSteps);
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
            float dry=v.spec().dryKg;
            if(!v.loose.empty()) for(int i=0;i<int(v.sections.size());++i)
                if(v.missing(i)) dry-=spec->damage.zones[i].mass;
            props.ScaleToMass(dry);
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
        void rebuild(const Truck& v) {
            StaticCompoundShapeSettings compound;
            for(int i=0;i<v.spec().modules;++i) {
                auto m=v.spec().shell[i];
                if(!v.missing(m.part)) compound.AddShape(j(m.center),Quat::sIdentity(),new BoxShape(j(m.half),.02f));
            }
            for(int i=v.panelSlot(spec->walkable?8:0);i<int(v.sections.size());++i) {
                const auto& z=spec->damage.zones[i];
                if(z.half.x>0 && !v.missing(i)) compound.AddShape(j(z.centre),Quat::sIdentity(),new BoxShape(j(z.half),0));
            }
            auto shape=compound.Create();
            if(shape.HasError()) throw std::runtime_error("Invalid vehicle hull");
            shell=shape.Get();
        }
        void mount(const Truck& v) {
            spec=&v.spec();
            grip.resize(spec->count);
            for(int i=0;i<spec->count;++i)
                reach=std::max(reach,infantry::length(spec->mounts[i])+spec->suspensionMax+spec->width+spec->radius);
            for(int i=0;i<spec->modules;++i)
                reach=std::max(reach,infantry::length(spec->shell[i].center)+infantry::length(spec->shell[i].half));
            rebuild(v);
            chassis=world.add(shell,v.body.pose.o,EMotionType::Dynamic,Quat::sRotation(Vec3::sAxisY(),std::atan2(v.body.pose.z.x,v.body.pose.z.z)));
            weigh(v);
            VehicleConstraintSettings settings;
            settings.mMaxPitchRollAngle=JPH_PI;
            auto power=[&](auto& controller) {
                controller.mEngine.mMinRPM=spec->idleRpm;
                controller.mEngine.mMaxRPM=spec->maxRpm;
                controller.mTransmission.mGearRatios.assign(spec->gears.begin(),spec->gears.end());
                controller.mTransmission.mReverseGearRatios[0]=-spec->reverse;
                controller.mTransmission.mShiftDownRPM=spec->idleRpm+spec->downshift*(spec->maxRpm-spec->idleRpm);
                controller.mTransmission.mShiftUpRPM=spec->idleRpm+spec->upshift*(spec->maxRpm-spec->idleRpm);
            };
            WheeledVehicleControllerSettings* drive=nullptr;
            TrackedVehicleControllerSettings* belts=nullptr;
            if(spec->trackPitch>0) {
                belts=new TrackedVehicleControllerSettings;
                settings.mController=belts;
                power(*belts);
                for(uint side=0;side<2;++side) {
                    auto& belt=belts->mTracks[side];
                    belt.mDrivenWheel=side;
                    belt.mDifferentialRatio=spec->finalDrive;
                    belt.mInertia=.25f*spec->count*spec->wheelKg*spec->radius*spec->radius;
                    belt.mMaxBrakeTorque=spec->brake*spec->count*.5f;
                }
            } else {
                drive=new WheeledVehicleControllerSettings;
                settings.mController=drive;
                power(*drive);
                drive->mDifferentials.resize((spec->count+1)/2);
            }
            settings.mAntiRollBars.resize(v.spec().count/2);
            for(int i=0;i<v.spec().count;++i) {
                WheelSettings* wheel;
                if(belts) {
                    auto* track=new WheelSettingsTV;
                    track->mLongitudinalFriction=1.f;
                    track->mLateralFriction=.65f;
                    wheel=track;
                    belts->mTracks[i%2].mWheels.push_back(i);
                } else {
                    auto* tyre=new WheelSettingsWV;
                    tyre->mInertia=.5f*spec->wheelKg*spec->radius*spec->radius;
                    tyre->mMaxSteerAngle=spec->authored ? spec->steering[i] : i<2 ? spec->maxSteer : i<4 ? spec->secondSteer : 0;
                    tyre->mMaxHandBrakeTorque=spec->authored ? spec->parkingTorque[i] : i<spec->count/2 ? 0 : spec->parking;
                    tyre->mMaxBrakeTorque=spec->brake;
                    wheel=tyre;
                }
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
                settings.mWheels.push_back(wheel);
                if(i%2==0) {
                    if(belts) {
                        auto& bar=settings.mAntiRollBars[i/2];
                        bar.mLeftWheel=i;
                        bar.mRightWheel=i+1;
                        continue;
                    }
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
            tester=new WheelContacts(world.sector,*spec);
#ifdef TOP_HYBRID_VEHICLES
            if(!belts) {
                hybrid=new HybridSuspension(*chassis,settings,*tester);
                suspension=hybrid;
                listener=&hybrid->listener;
            } else
#endif
            {
                suspension=new VehicleConstraint(*chassis,settings);
                suspension->SetVehicleCollisionTester(tester);
                listener=suspension;
            }
            if(belts) tracks=static_cast<TrackedVehicleController*>(suspension->GetController());
            else wheels=static_cast<WheeledVehicleController*>(suspension->GetController());
            suspension->SetCombineFriction([this](uint i,float& x,float& y,const Body&,const SubShapeID&) {
                auto wheel=suspension->GetWheel(i);
                float scale=grip[i]*road(*wheel,i).grip;
                // A broken belt still supports weight but cannot transmit drive.
                x*=scale*belt[i%2];
                y*=scale;
            });
            system.AddConstraint(suspension);
            system.AddStepListener(listener);

        }
        PhysicsStepListener* listener{};
        Ref<TwoBodyConstraint> link;
        Rig* towing{};
        Vec parentCentre{},childCentre{};
        void connect(Rig* parent) {
            if(towing==parent && (!parent || (parentCentre==parent->centre && childCentre==centre))) return;
            auto& bodies=system.GetBodyInterface();
            if(link) {
                system.RemoveConstraint(link);
                bodies.ActivateBody(towing->chassis->GetID());
                link=nullptr;
            }
            bodies.ActivateBody(chassis->GetID());
            towing=parent;
            if(!parent) return;
            // Keep anchors on the shell when freight moves the centre of mass.
            parentCentre=parent->centre;
            childCentre=centre;
            SwingTwistConstraintSettings joint;
            joint.mSpace=EConstraintSpace::LocalToBodyCOM;
            joint.mPosition1=j(*parent->spec->hitch-parentCentre);
            joint.mPosition2=j(*spec->drawbar-childCentre);
            joint.mTwistAxis1=joint.mTwistAxis2=Vec3::sAxisZ();
            joint.mNormalHalfConeAngle=joint.mPlaneHalfConeAngle=spec->swing;
            joint.mTwistMinAngle=-.45f;
            joint.mTwistMaxAngle=.45f;
            link=joint.Create(*parent->chassis,*chassis);
            system.AddConstraint(link);
            bodies.ActivateBody(parent->chassis->GetID());
        }
        ~Rig() {
            disconnect();
            if(!suspension) return;
            if(link) system.RemoveConstraint(link);
            system.RemoveStepListener(listener);
            system.RemoveConstraint(suspension);
        }
        void input(Truck& v,DriveInput in) {
            in.camera=false; // controls() handles the view. It cannot wake the chassis.
            split(v);
            weigh(v);
            activity=!v.park ? Activity::driving : v.running ? Activity::powered : Activity::settling;
            // In neutral an idling engine cannot apply torque. Fuel, battery
            // and temperature still advance through consume() every tick.
            bool idle=activity==Activity::powered && !v.direction && v.rpm==spec->idleRpm;
#ifdef TOP_HYBRID_VEHICLES
            if(hybrid) hybrid->listener.resting=false;
            if(hybrid && !soil && !chassis->IsActive() && (activity==Activity::settling || idle) && !v.steer && in==DriveInput{} &&
               !suspension->IsActive() && v.gear==0 && v.soft==soft) {
                bool same=true;
                for(int i=0;i<spec->count;++i) same&=grip[i]==.18f+.82f*v.condition[i+3];
                if(same) {
                    hybrid->listener.resting=true;
                    activity=idle ? Activity::powered : Activity::asleep;
                    return;
                }
            }
#endif
            auto& engine=tracks ? tracks->GetEngine() : wheels->GetEngine();
            auto& gearbox=tracks ? tracks->GetTransmission() : wheels->GetTransmission();
            // Bias towards the slower wheels progressively, avoiding a near
            // binary torque switch on small speed differences in corners.
            float bias=v.locked ? 1.30f : 2.5f;
            if(tracks) {
                belt[0]=belt[1]=1;
                for(int i=0;i<spec->count;++i) belt[i%2]=std::min(belt[i%2],v.condition[3+i]);
                for(auto& track:tracks->GetTracks()) {
                    track.mDifferentialRatio=spec->finalDrive*(v.low ? spec->reduction : 1);
                    track.mMaxBrakeTorque=(v.park || in.handbrake ? spec->parking : spec->brake)*spec->count*.5f;
                }
            } else wheels->SetDifferentialLimitedSlipRatio(bias);
            if(wheels) for(auto& diff:wheels->GetDifferentials()) {
                diff.mDifferentialRatio=v.spec().finalDrive*(v.low ? v.spec().reduction : 1);
                diff.mLimitedSlipRatio=bias;
            }
            engine.mMaxTorque=v.running ? v.spec().torque*v.driveOutput() : 0;
            // Reverse uses a manual clutch. Leave it open when coasting or
            // braking for forward, otherwise idle RPM drives the wheels.
            bool drive=v.direction>0 || (v.direction<0 && in.reverse && in.throttle>0);
            // The automatic shift timer can hold first gear after a short
            // tap. Open the clutch below idle road speed, just as at a stop.
            if(v.direction>0 && !in.throttle && gearbox.GetCurrentGear()==1) {
                float ratio=spec->gears.front()*spec->finalDrive*(v.low ? spec->reduction : 1);
                drive=infantry::dot(v.body.velocity,v.body.pose.z)*ratio > spec->idleRpm*(infantry::pi/30)*spec->radius;
            }
            bool engaged=v.running && drive && (belt[0]>0 || belt[1]>0);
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
            v.steerStep(in.steer*v.function(spec->damage.steering));
            in.brake*=v.function(spec->damage.brakes);
            soft=v.soft;
            float resistance=0;
            for(int i=0;i<v.spec().count;++i) {
                grip[i]=.18f+.82f*v.condition[3+i];
                auto& wheel=*suspension->GetWheel(i);
                if(wheel.HasContact()) {
                    float force=load(wheel,i);
                    auto surface=onSoil(wheel) ? contact(wheel,force) : world.firm;
                    resistance+=surface.resistance*force/(kg*9.81f);
                }
            }
            float brake=v.park || in.handbrake ? 1.f : saturate(in.brake);
            if(tracks) {
                // Jolt requires non-zero ratios. Ground coupling owns drive loss.
                tracks->SetDriverInput(pedal,1-.9f*std::max(-v.steer,0.f),1-.9f*std::max(v.steer,0.f),brake);
            } else wheels->SetDriverInput(pedal,v.steer,saturate(in.brake),(v.park || in.handbrake) ? 1.f : 0.f);
            // Let Jolt settle a parked neutral chassis. An engaged drivetrain,
            // a control change or a physical disturbance must still wake it.
            if((v.running && !idle) || in!=DriveInput{} || v.speed()>.05f)
                system.GetBodyInterface().ActivateBody(chassis->GetID());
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
            for(size_t i=0;i<pieces.size();++i) {
                auto& b=*pieces[i];
                // Publish the final sleeping pose once. Any external wake
                // resumes readback without removing the body from collisions.
                bool asleep=!b.IsActive();
                if(asleep && settled[i]) continue;
                settled[i]=asleep;
                auto transform=b.GetWorldTransform();
                if(spec->damage.zones[v.loose[i].root].kind=="wheel")
                    transform=transform*Mat44::sRotationZ(-.5f*JPH_PI);
                v.loose[i].body={frame(transform),read(b.GetLinearVelocity()),read(b.GetAngularVelocity())};
            }
#ifdef TOP_HYBRID_VEHICLES
            if(hybrid && hybrid->listener.resting && !chassis->IsActive()) {
                v.shock=0;
                workStats.wheelCount=0; // No new primary samples this tick.
                return;
            }
#endif
            auto& engine=tracks ? tracks->GetEngine() : wheels->GetEngine();
            auto& gearbox=tracks ? tracks->GetTransmission() : wheels->GetTransmission();
            auto previous=v.body.velocity;
            v.body={frame(chassis->GetWorldTransform()),read(chassis->GetLinearVelocity()),read(chassis->GetAngularVelocity())};
            Vec impulse=previous-v.body.velocity;
            v.shock=infantry::length(impulse);
            if(v.shock>4) {
                // Approximate the leading impact face from the change in velocity.
                float load=saturate((v.shock-4)*.09f)*spec->damage.crash;
                v.impact(0,load);
                Vec outward=infantry::unit(impulse);
                float reach=2*(spec->halfLength+spec->halfWidth);
                int part=-1;
                auto start=v.body.pose.o+outward*reach;
                auto distance=v.trace(start,outward*(-1),reach,0,part);
                if(part>0 && spec->damage.mode==DamageMode::components) v.impact(part,load);
                if(part>=0 && distance>=0 && !v.sections.empty())
                    v.sections[part].mark=v.local(start-outward*distance);
            }
            v.rpm=v.running ? engine.GetCurrentRPM() : 0;
            v.gear=gearbox.GetCurrentGear();
            if(workStats.wheels.size()<v.wheels.size()) workStats.wheels.resize(v.wheels.size());
            workStats.wheelCount=spec->count;
            for(int i=0;i<v.spec().count;++i) {
                auto* wheel=suspension->GetWheel(i);
                float lateral=0;
                auto& sample=workStats.wheels[i];
                sample={};
                if(wheel->HasContact()) {
                    Vec at=read(wheel->GetContactPosition());
                    bool ground=onSoil(*wheel);
                    auto n=ground ? soil->sample(at) : SoilNode{};
                    float force=load(*wheel,i);
                    float patch=spec->patchLength(force,soft);
                    Vec forward=read(wheel->GetContactLongitudinal());
                    auto surface=ground ? Road::footprint({at,forward,patch,spec->width,force,0,tickSeconds},soil) : world.firm;
                    auto relative=chassis->GetPointVelocity(wheel->GetContactPosition())-wheel->GetContactPointVelocity();
                    float slip=std::abs(wheel->GetAngularVelocity()*spec->radius-relative.Dot(wheel->GetContactLongitudinal()));
                    if(tracks) lateral=relative.Dot(wheel->GetContactLateral());
                    sample={force,surface.grip*grip[i],surface.resistance,.001f*force/(patch*spec->width),
                            patch,slip,at.x,at.z,n.depth,n.packing,n.churn,ground ? int(soil->area.material(at.x,at.z)) : 0};
                    if(ground) soil->submit({at,forward,patch,spec->width,force,slip,tickSeconds});
                }
                v.wheels[i]={frame(suspension->GetWheelWorldTransform(i,Vec3::sAxisX(),Vec3::sAxisY())),
                    wheel->GetSuspensionLength(),tracks ? sample.sliding : static_cast<WheelWV*>(wheel)->mLongitudinalSlip,
                    tracks ? lateral : static_cast<WheelWV*>(wheel)->mLateralSlip,wheel->HasContact()};
            }
        }
    };
    std::vector<std::unique_ptr<Rig>> rigs;
    // Physical endpoints are resolved afresh when a branch separates. Remove
    // obsolete constraints before freeing a reconstructed piece.
    void recover(VehiclePhysics& fleet) {
        for(size_t i=0;i<rigs.size();++i) {
            auto& rig=*rigs[i];
            auto& v=fleet.at(i);
            auto& c=v.service.line;
            if(c.point<0 || c.porter) {rig.disconnect();continue;}
            auto& p=v.spec().service.points.at(c.point);
            auto source=v.attachment(c.point);
            auto endpoint=[](Rig& r,Truck& car,int index) {
                return car.missing(index)?r.pieces.at(car.sections[index].detached):r.chassis;
            };
            auto* first=endpoint(rig,v,p.part);
            Body* second=&Body::sFixedToWorld;
            Vec dest=c.fixed;
            float limit=p.limit;
            if(c.target) {
                auto* other=fleet.find(c.target);
                if(!other || other==&v) {rig.disconnect();c={};continue;}
                auto& target=*rigs.at(other->host-Truck::id);
                if(c.socket>=0) {
                    auto& socket=other->spec().service.points.at(c.socket);
                    second=endpoint(target,*other,socket.part);
                    limit=std::min(limit,socket.limit);
                    dest=other->attachment(c.socket);
                } else {
                    int root=-2-c.socket;
                    if(!other->missing(root)) {rig.disconnect();c={};continue;}
                    second=endpoint(target,*other,root);
                    dest=other->sectionFrame(root).o;
                }
                c.fixed=dest;
            }
            if(rig.cable && (rig.endA!=first || rig.endB!=second || rig.bar!=c.bar || rig.deck!=c.secured ||
                rig.origin!=c.point || rig.socket!=c.socket || (second==&Body::sFixedToWorld && rig.anchor!=dest))) rig.disconnect();
            if(!rig.cable) {
                rig.endA=first;rig.endB=second;rig.bar=c.bar;rig.deck=c.secured;
                rig.origin=c.point;rig.socket=c.socket;rig.anchor=dest;
                if(c.secured) {
                    FixedConstraintSettings fixed;
                    fixed.mAutoDetectPoint=true;
                    rig.cable=fixed.Create(*first,*second);
                } else {
                    DistanceConstraintSettings d;
                    d.mPoint1=j(source);d.mPoint2=j(dest);
                    d.mMinDistance=c.bar?c.length:0;d.mMaxDistance=c.length;
                    d.mLimitsSpringSettings.mFrequency=c.bar?8.f:3.f;
                    d.mLimitsSpringSettings.mDamping=1;
                    rig.cable=d.Create(*first,*second);
                }
                system.AddConstraint(rig.cable);
                system.GetBodyInterface().ActivateBody(first->GetID());
                if(c.target) system.GetBodyInterface().ActivateBody(second->GetID());
            }
            if(c.secured) continue;
            auto* distance=static_cast<DistanceConstraint*>(rig.cable.GetPtr());
            c.tension=std::abs(distance->GetTotalLambdaPosition())*collisionSteps/tickSeconds;
            if(c.tension>limit) {rig.disconnect();c={};continue;}
            if(c.reeling && c.tension<p.pull && c.length>.25f) {
                c.length=std::max(.25f,c.length-p.speed*tickSeconds);
                system.GetBodyInterface().ActivateBody(first->GetID());
                if(c.target) system.GetBodyInterface().ActivateBody(second->GetID());
            }
            distance->SetDistance(c.bar?c.length:0,c.length);
        }
    }
    void links(VehiclePhysics& fleet) {
        for(size_t i=0;i<rigs.size();++i) {
            int parent=fleet.at(i).tow;
            if(parent<0 && !rigs[i]->towing) continue;
            if(parent>=0 && (size_t(parent)>=i || !rigs[parent]->spec->hitch || !rigs[i]->spec->drawbar))
                throw std::invalid_argument("Invalid vehicle coupling");
            rigs[i]->connect(parent<0 ? nullptr : rigs.at(parent).get());
        }
    }
};
const char* vehicleModel() {
#if defined(TOP_HYBRID_VEHICLES)
    return "hybrid-force-2";
#elif defined(TOP_HYBRID_CONTACTS)
    return "hybrid-contact-2";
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
        for(float value:rig->grip) stream.Write(value);
        for(size_t i=rig->grip.size();i<8;++i) stream.Write(0.f);
    }
    for(auto& rig:runtime->rigs) if(rig->link) rig->link->SaveState(stream);
    if(*vehicleModel()) return vehicleModel()+stream.GetData();
    return stream.GetData();
}
void VehiclePhysics::restoreSuspension(const std::string& saved) {
    for(size_t i=0;i<size();++i) {
        int parent=at(i).tow;
        if(parent==-1) continue;
        if(parent<0 || size_t(parent)>=i || !at(i).spec().drawbar || !at(parent).spec().hitch)
            throw std::runtime_error("Invalid saved coupling");
        for(size_t k=0;k<i;++k) if(at(k).tow==parent) throw std::runtime_error("Duplicate saved hitch");
    }
    if(saved.empty()) return;
    if(!runtime || !runtime->rigs.empty()) throw std::runtime_error("Expected fresh vehicle physics");
    for(size_t i=0;i<size();++i) {
        auto rig=std::make_unique<RigidWorld::Rig>(*runtime);
        rig->mount(at(i));
        runtime->rigs.push_back(std::move(rig));
    }
    runtime->links(*this);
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
        for(float& value:rig->grip) stream.Read(value);
        for(size_t i=rig->grip.size();i<8;++i) { float pad; stream.Read(pad); }
        BodyID id=rig->chassis->GetID();
        runtime->system.GetBodyInterface().NotifyShapeChanged(id,rig->chassis->GetShape()->GetCenterOfMass(),false,EActivation::Activate);
    }
    runtime->links(*this);
    for(auto& rig:runtime->rigs) if(rig->link) rig->link->RestoreState(stream);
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
            // Keep the hold to distinguish braking from a request to back
            // up. Returning from reverse to forward needs no second hold.
            else if((requested>0 && v.direction<0) || ++v.reversing>=32) {
                v.direction=requested;
                v.reversing=0;
            }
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
    if(!v.engineAvailable()) v.running=false;
}
static void consume(Truck& v,const DriveInput& in) {
    const auto& engine=v.spec();
    if(v.running && v.function(engine.damage.battery)>0) v.chargeAh=std::min(engine.capacityAh,v.chargeAh+engine.chargeA*tickSeconds/3600);
    float target=v.running ? engine.operatingC : engine.ambientC;
    if(v.running && engine.damage.cooling>=0)
        target+=(engine.operatingC-engine.ambientC)*(1-v.function(engine.damage.cooling))*saturate(in.throttle);
    v.temperatureC+=(target-v.temperatureC)*(1-std::exp(-tickSeconds/engine.thermalSeconds));
    float burn=v.running ? (engine.idleLph+(engine.loadedLph-engine.idleLph)*
        saturate(in.throttle)*saturate(v.rpm/engine.maxRpm))/3600.f : 0;
    v.fuel=std::max(0.,v.fuel-tickSeconds*(burn+engine.leak*(1-v.condition[2])));
}
void VehiclePhysics::couple(size_t child,int parent) {
    auto& v=at(child);
    if(parent<-1 || parent>=int(child) || !v.spec().drawbar) throw std::invalid_argument("Invalid drawbar or tow order");
    if(v.tow==parent) return;
    if(parent>=0) {
        auto& tractor=at(parent);
        if(!tractor.spec().hitch || tractor.speed()>.25f || v.speed()>.25f ||
           infantry::length(tractor.body.pose.point(*tractor.spec().hitch)-v.body.pose.point(*v.spec().drawbar))>.15f)
            throw std::invalid_argument("Stationary aligned hitch required");
        for(size_t i=0;i<size();++i) if(at(i).tow==parent) throw std::invalid_argument("Hitch occupied");
    }
    v.tow=parent;
    if(parent<0) v.park=true;
    if(runtime && !runtime->rigs.empty()) runtime->links(*this);
}
void VehiclePhysics::advance(const World& w,std::span<DriveInput> inputs,std::span<const Box> people,std::span<const MovingSupport> moving) {
    if(!enabled || inputs.size()!=size()) throw std::logic_error("Vehicle input count");
    auto started=profileStart();
    bool awake=runtime && !runtime->rigs.empty();
    for(size_t i=0;i<size();++i) {
        auto& v=at(i);
        if(v.tow>=0) {
            // Parents precede children, so brake changes traverse a chain in one pass.
            auto& parent=at(v.tow);
            inputs[i]={};
            inputs[i].brake=inputs[v.tow].brake;
            inputs[i].handbrake=inputs[v.tow].handbrake;
            inputs[i].parking=v.park!=parent.park;
            v.running=false;
        }
        v.damageStep(tickSeconds);
        controls(w,v,inputs[i]);
        awake|=v.service.line.point>=0 || !v.loose.empty() || v.tow>=0 || !v.park || v.running || v.condition[2]!=1;
    }
    if(!awake) {
        if(w.terrain.streamed && w.terrain.soil && w.terrain.soil->regional()) {
            prepare(w);
            if(!runtime->preparedFields) {
                ScopeTime timer{workStats.collision};
                runtime->activity(w.terrain,*this,true);
                vehicleStepMs+=millisecondsSince(started);
            }
        }
        return;
    }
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
        runtime->obstacles(w,*this,people,moving);
    }
    {
        ScopeTime t{workStats.solve};
        {
            TOP_FLEET_TIME(input);
            for(size_t i=size();i--;) runtime->rigs[i]->input(at(i),inputs[i]);
            runtime->links(*this);
            runtime->recover(*this);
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
