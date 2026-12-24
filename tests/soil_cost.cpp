// Terrain profiling uses this to measure soil update costs.
// It drives repeatable contacts through the soil solver to isolate deformation work.
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <iostream>
#include <chrono>
using namespace JPH;
int main() {
    RegisterDefaultAllocator();
    Factory::sInstance=new Factory;
    RegisterTypes();
    TempAllocatorMalloc scratch;
    for(int cells:{40,80,160}) {
        int n=cells+4;
        float pitch=8.f/cells;
        std::vector<float> h(n*n,HeightFieldShapeConstants::cNoCollisionValue);
        for(int z=0;z<=cells;++z) for(int x=0;x<=cells;++x) h[z*n+x]=0;
        HeightFieldShapeSettings config(h.data(),Vec3::sZero(),Vec3(pitch,1,pitch),n);
        config.mMinHeightValue=-1;
        config.mMaxHeightValue=.5f;
        config.mBitsPerSample=8;
        auto result=config.Create();
        if(result.HasError()) return 1;
        auto field=static_cast<HeightFieldShape*>(result.Get().GetPtr());
        auto time=[](int loops,auto fn) {
            auto start=std::chrono::steady_clock::now();
            for(int i=0;i<loops;++i) fn(i);
            return std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/loops;
        };
        auto update=time(100,[&](int i){
            h[n*16+16]=-.003f*i;
            field->SetHeights(12,12,12,12,&h[12*n+12],n,scratch);
        });
        auto rebuild=time(4,[&](int){
            TriangleList triangles;
            auto p=[&](int x,int z){return Vec3(pitch*x,h[z*n+x],pitch*z);};
            for(int z=0;z<cells;++z) for(int x=0;x<cells;++x) {
                triangles.emplace_back(p(x,z),p(x+1,z+1),p(x+1,z));
                triangles.emplace_back(p(x,z),p(x,z+1),p(x+1,z+1));
            }
            if(MeshShapeSettings(triangles).Create().HasError()) std::abort();
        });
        float y=field->GetPosition(16,16).GetY();
        std::cout<<pitch<<"m mesh_us "<<rebuild<<" patch_us "<<update<<" y "<<y<<std::endl;
        if(std::abs(y+.297f)>.003f) return 2;
    }
    UnregisterTypes();
    delete Factory::sInstance;
    Factory::sInstance=nullptr;
}
