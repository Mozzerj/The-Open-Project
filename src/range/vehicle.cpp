#include "world.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <stdexcept>

namespace top::range {
namespace {
using namespace JPH;
struct Registry {
    Registry() { RegisterDefaultAllocator(); Factory::sInstance=new Factory; RegisterTypes(); }
    ~Registry() { UnregisterTypes(); delete Factory::sInstance; Factory::sInstance=nullptr; }
};
struct Layers final : BroadPhaseLayerInterface,ObjectVsBroadPhaseLayerFilter,ObjectLayerPairFilter {
    uint GetNumBroadPhaseLayers() const override { return 2; }
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer i) const override { return BroadPhaseLayer(uint8(i)); }
    bool ShouldCollide(ObjectLayer a,BroadPhaseLayer b) const override { return a || b==BroadPhaseLayer(1); }
    bool ShouldCollide(ObjectLayer a,ObjectLayer b) const override { return a || b; }
};
Vec3 j(Vec v) { return {v.x,v.y,v.z}; }
Vec read(Vec3 v) { return {v.GetX(),v.GetY(),v.GetZ()}; }
infantry::Frame frame(Mat44 t) { return {read(t.GetTranslation()),read(t.GetAxisX()),read(t.GetAxisY()),read(t.GetAxisZ())}; }
}
using namespace JPH;
struct RigidWorld {
    Layers layers;
    JobSystemSingleThreaded jobs{cMaxPhysicsJobs};
    TempAllocatorMalloc temp;
    PhysicsSystem system;
    RefConst<Shape> shell;
    Body* chassis{};
    Ref<VehicleConstraint> suspension;
    float kg{};
    Vec centre{};
    std::vector<BodyID> proxies;
    std::array<float,4> grip{};
    bool soft{};
    Body* add(const Shape* shape,Vec p,EMotionType type,Quat q=Quat::sIdentity()) {
        BodyCreationSettings s(shape,j(p),q,type,type==EMotionType::Dynamic ? 1 : 0);
        if(type==EMotionType::Dynamic) s.mMotionQuality=EMotionQuality::LinearCast;
        auto& api=system.GetBodyInterface();
        auto b=api.CreateBody(s);
        if(!b) throw std::runtime_error("Rigid world capacity");
        api.AddBody(b->GetID(),type==EMotionType::Dynamic ? EActivation::Activate : EActivation::DontActivate);
        return b;
    }
    void terrain(const World& w) {
        TriangleList triangles;
        for(auto& t:w.roadMesh) triangles.emplace_back(j(t[0]),j(t[1]),j(t[2]));
        MeshShapeSettings surface(triangles);
        add(surface.Create().Get(),{},EMotionType::Static);
        auto block=[&](Vec p,Vec h){add(new BoxShape(j(h),0),p,EMotionType::Static);};
        for(auto& b:w.solids) block((b.hi+b.lo)*.5f,(b.hi-b.lo)*.5f);
        float edge=w.terrain.limit+.5f;
        for(float sign:{-1.f,1.f}) {
            block({edge*sign,0,0},{.5f,5,edge});
            block({0,0,edge*sign},{edge,5,.5f});
        }
    }
    void weigh(const Truck& v) {
        if(std::abs(v.mass-kg)<.1f && infantry::length(v.centre-centre)<.0001f) return;
        centre=v.centre;
        kg=v.mass;
        RefConst<Shape> shifted=new OffsetCenterOfMassShape(shell,j(centre)-shell->GetCenterOfMass());
        system.GetBodyInterface().SetShape(chassis->GetID(),shifted,true,EActivation::Activate);
        // Dry shell plus payload point masses about the loaded centre.
        auto props=shell->GetMassProperties();
        props.ScaleToMass(utility.dryKg);
        props.Translate(-j(centre));
        auto load=[&](float mass,Vec p) {
            MassProperties point;
            point.mMass=mass;
            point.Translate(j(p-centre));
            props.mInertia+=point.mInertia;
        };
        load(float(v.fuel)*.83f,{0,0,-1});
        load(v.freightKg,{0,.55f,-1.55f});
        for(int i=0;i<4;++i) load(v.loads[i],utility.seats[i]-Vec{0,.46f,0});
        props.mInertia(3,3)=1;
        props.mMass=kg;
        chassis->GetMotionProperties()->SetMassProperties(EAllowedDOFs::All,props);
    }
    RigidWorld(const World& w,const Truck& v) {
        system.Init(1024,0,4096,2048,layers,layers,layers);
        terrain(w);
        StaticCompoundShapeSettings compound;
        for(auto m:utility.shell) compound.AddShape(j(m.center),Quat::sIdentity(),new BoxShape(j(m.half),.02f));
        shell=compound.Create().Get();
        chassis=add(shell,v.body.pose.o,EMotionType::Dynamic);
        weigh(v);
        VehicleConstraintSettings settings;
        settings.mMaxPitchRollAngle=JPH_PI;
        auto* drive=new WheeledVehicleControllerSettings;
        settings.mController=drive;
        drive->mDifferentials.resize(2);
        settings.mAntiRollBars.resize(2);
        for(int i=0;i<4;++i) {
            auto* wheel=new WheelSettingsWV;
            wheel->mPosition=j(utility.mounts[i]);
            wheel->mRadius=utility.radius;
            wheel->mWidth=utility.width;
            wheel->mSuspensionMinLength=.16f;
            wheel->mSuspensionMaxLength=.51f;
            wheel->mMaxSteerAngle=i<2 ? .56f : 0;
            wheel->mMaxHandBrakeTorque=i<2 ? 0 : 4300;
            wheel->mMaxBrakeTorque=3200;
            settings.mWheels.push_back(wheel);
            if(i%2==0) {
                auto& axle=drive->mDifferentials[i/2];
                auto& bar=settings.mAntiRollBars[i/2];
                axle.mLeftWheel=bar.mLeftWheel=i;
                axle.mRightWheel=bar.mRightWheel=i+1;
                axle.mEngineTorqueRatio=.5f;
            }
        }
        suspension=new VehicleConstraint(*chassis,settings);
        suspension->SetVehicleCollisionTester(new VehicleCollisionTesterCastCylinder(1));
        suspension->SetCombineFriction([this](uint i,float& x,float& y,const Body&,const SubShapeID&) {
            auto wheel=suspension->GetWheel(i);
            float scale=grip[i]*Road::sample(read(wheel->GetContactPosition()),soft).grip;
            x*=scale;
            y*=scale;
        });
        system.AddConstraint(suspension);
        system.AddStepListener(suspension);
        system.OptimizeBroadPhase();
    }
    ~RigidWorld() {
        system.RemoveStepListener(suspension);
        system.RemoveConstraint(suspension);
    }
    // The pedestrian and handling solvers own these bodies. Mirror their
    // current solid bounds, excluding occupants and secured freight.
    void obstacles(const World& w,const Truck& v,std::span<const Box> people) {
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
        for(int i=0;i<int(w.dynamic.size());++i) if(i!=v.cargo) {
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
    void advance(Truck& v,DriveInput in) {
        weigh(v);
        auto& controller=*static_cast<WheeledVehicleController*>(suspension->GetController());
        auto& engine=controller.GetEngine();
        auto& gearbox=controller.GetTransmission();
        float bias=v.locked ? 1.001f : 2.5f;
        controller.SetDifferentialLimitedSlipRatio(bias);
        for(auto& diff:controller.GetDifferentials()) {
            diff.mDifferentialRatio=utility.finalDrive*(v.low ? utility.reduction : 1);
            diff.mLimitedSlipRatio=bias;
        }
        engine.mMaxTorque=v.running ? utility.torque*v.condition[1] : 0;
        bool engaged=v.running && v.direction;
        gearbox.mMode=engaged && v.direction>0 ? ETransmissionMode::Auto : ETransmissionMode::Manual;
        if(!engaged || v.direction<0) gearbox.Set(engaged ? -1 : 0,engaged ? 1.f : 0.f);
        else if(gearbox.GetCurrentGear()<0) gearbox.Set(1,1);
        float pedal=engaged ? saturate(in.throttle)*v.direction : 0;
        float assist=utility.speedAssist ? 1/(1+.055f*v.speed()) : 1;
        v.steer+=std::clamp(std::clamp(in.steer,-1.f,1.f)*assist-v.steer,-.032f,.032f);
        soft=v.soft;
        float resistance=0;
        for(int i=0;i<4;++i) {
            grip[i]=.18f+.82f*v.condition[3+i];
            if(v.wheels[i].contact) resistance+=Road::sample(v.wheels[i].pose.o,soft).resistance*.25f;
        }
        controller.SetDriverInput(pedal,v.steer,saturate(in.brake),v.park ? 1.f : 0.f);
        if(v.running || in.brake || v.speed()>.05f) system.GetBodyInterface().ActivateBody(chassis->GetID());
        Vec previous=v.body.velocity;
        Vec planar={previous.x,0,previous.z};
        if(infantry::length(planar)>.08f)
            chassis->AddForce(j(infantry::unit(planar)*(-kg*9.81f*resistance)));
        if(system.Update(.01f,4,&temp,&jobs)!=EPhysicsUpdateError::None)
            throw std::runtime_error("Rigid world contact capacity");
        v.body={frame(chassis->GetWorldTransform()),read(chassis->GetLinearVelocity()),read(chassis->GetAngularVelocity())};
        v.shock=infantry::length(previous-v.body.velocity);
        v.rpm=v.running ? engine.GetCurrentRPM() : 0;
        v.gear=gearbox.GetCurrentGear();
        for(int i=0;i<4;++i) {
            auto wheel=static_cast<const WheelWV*>(suspension->GetWheel(i));
            v.wheels[i]={frame(suspension->GetWheelWorldTransform(i,Vec3::sAxisX(),Vec3::sAxisY())),
                wheel->GetSuspensionLength(),wheel->mLongitudinalSlip,wheel->mLateralSlip,wheel->HasContact()};
        }
    }
};
VehiclePhysics::VehiclePhysics()=default;
VehiclePhysics::~VehiclePhysics()=default;
VehiclePhysics::VehiclePhysics(VehiclePhysics&&) noexcept=default;
VehiclePhysics& VehiclePhysics::operator=(VehiclePhysics&&) noexcept=default;

void VehiclePhysics::step(const World& w,DriveInput in,std::span<const Box> people) {
    auto& v=truck;
    if(!enabled) return;
    if(in.ignition) v.running=!v.running;
    if(v.speed()<.6f) {
        if(in.shift) v.direction=v.direction==-1 ? 1 : v.direction-1;
        if(in.range) v.low=!v.low;
        if(in.lock && utility.locking) v.locked=!v.locked;
        if(in.pressure && utility.inflation) v.soft=!v.soft;
    }
    if(in.parking) v.park=!v.park;
    if(in.camera && w.externalCamera) v.external=!v.external;
    if(v.fuel<=0 || v.condition[1]<=0 || v.condition[0]<=0) v.running=false;
    if(!runtime && v.park && !v.running && v.condition[2]==1) return;
    static Registry registry;
    if(!runtime) runtime=std::make_unique<RigidWorld>(w,v);
    runtime->obstacles(w,v,people);
    runtime->advance(v,in);
    float burn=v.running ? .00032f+.0038f*saturate(in.throttle)*v.rpm/5000 : 0;
    v.fuel=std::max(0.,v.fuel-.01f*(burn+.04f*(1-v.condition[2])));
}
}
