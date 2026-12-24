#!/bin/sh
# Physics developers use this isolated experiment to check hinge behaviour.
# It links a small C++ harness against the supplied Jolt checkout.
# Jolt v5.3.0. Reuse its HelloWorld allocator, layer definitions and physics settings.
set -eu
root=$(cd "$1" && pwd)
mkdir -p build/props/obj
cd build/props
if [ ! -f lib.a ]; then
 (cd "$root"; find Jolt -name '*.cpp' | xargs -P4 -I% sh -c 'g++ -std=c++17 -O0 -DNDEBUG -I. -c "$0" -o "$1/$(basename "$0").o"' % "$OLDPWD")
 ar rcs lib.a obj/*.o
fi
sed -n '1,277p' "$root/HelloWorld/HelloWorld.cpp" | sed 's/thread::hardware_concurrency() - 1/1/' > probe.cpp
cat >>probe.cpp <<'CPP'
    physics_system.SetGravity(Vec3::sZero());
    auto &api=physics_system.GetBodyInterface();
    BodyCreationSettings panel(new BoxShape(Vec3(1,.5f,.016f),.002f),RVec3::sZero(),
        Quat::sRotation(Vec3::sAxisY(),RATE>=40 ? -.05875f : -.005f*RATE),EMotionType::Dynamic,Layers::MOVING);
    panel.mMotionQuality=EMotionQuality::LinearCast;
    panel.mAngularDamping=0;
    auto a=api.CreateAndAddBody(panel,EActivation::Activate);
    auto b=api.CreateAndAddBody(BodyCreationSettings(new BoxShape(Vec3(.01f,.3f,.01f),.002f),
        RVec3(.94f,0,0),Quat::sIdentity(),EMotionType::Static,Layers::NON_MOVING),EActivation::DontActivate);
    api.SetAngularVelocity(a,Vec3(0,RATE,0));
    bool hit=false,crossed=false;
    for(int i=0;i<2;++i) {
        if(physics_system.Update(.01f,STEPS,&temp_allocator,&job_system)!=EPhysicsUpdateError::None) return 2;
        hit|=physics_system.WereBodiesInContact(a,b);
        auto point=api.GetCenterOfMassPosition(a)+api.GetRotation(a)*Vec3(.94f,0,0);
        crossed|=point.GetZ()<0;
        cout<<"edge z "<<point.GetZ()<<" contact "<<hit<<endl;
    }
    for(auto id:{a,b}) {api.RemoveBody(id); api.DestroyBody(id);}
    UnregisterTypes();
    delete Factory::sInstance;
    Factory::sInstance=nullptr;
    return hit && !crossed ? 0 : 1;
}
CPP
g++ -DRATE=${3:-16} -DSTEPS=${2:-1} -I"$root" -DNDEBUG -std=c++17 probe.cpp lib.a -pthread -o probe
./probe
