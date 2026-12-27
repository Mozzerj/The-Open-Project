// Differential check of Jolt casts on a lumpy bed, using the same random seed
// with the unmodified archive and with triangle rejection enabled.
// Standalone diagnostic. Include the adapter once for its private Jolt registry.
#include "../src/range/vehicle.cpp"
#include <random>
#include <iostream>
using namespace top::range;
int main(){
    Registry registry;
    std::mt19937 rng(731);
    auto val=[&](float a,float b){return a+(b-a)*(float(rng())/4294967296.f);};
    float bed[96*96];
    for(int i=0;i<96*96;i++) bed[i]=val(-.09f,.09f)+std::sin(float(i%96)*.2f)*.15f;
    HeightFieldShapeSettings cfg(bed,Vec3::sZero(),Vec3(.1f,1,.1f),96);
    cfg.mBlockSize=3;
    auto field=cfg.Create();
    TransformedShape shape(Vec3::sZero(),Quat::sIdentity(),field.Get(),BodyID());
    ShapeCastSettings settings;
    settings.mUseShrunkenShapeAndConvexRadius=settings.mReturnDeepestPoint=true;
    for(int i=0;i<12000;++i) {
        CylinderShape tyre(val(.05f,.35f),val(.12f,.8f),.012f);
        tyre.SetEmbedded();
        auto pose=Mat44::sRotationTranslation(Quat::sEulerAngles(Vec3(val(-3,3),val(-3,3),val(-3,3))),
            Vec3(val(-.3f,9.8f),val(-.1f,1.2f),val(-.3f,9.8f)));
        RShapeCast cast(&tyre,Vec3::sOne(),pose,Vec3(val(-.3f,.3f),val(-1.f,-.05f),val(-.3f,.3f)));
        ClosestHitCollisionCollector<CastShapeCollector> hits;
        shape.CastShape(cast,settings,Vec3::sZero(),hits);
        if(!hits.HadHit()){std::cout<<"miss\n";continue;}
        auto& h=hits.mHit;
        std::cout<<std::hexfloat<<h.mFraction<<" "<<h.mSubShapeID2.GetValue()<<" ";
        for(auto v:{h.mContactPointOn2,h.mPenetrationAxis}) std::cout<<v.GetX()<<" "<<v.GetY()<<" "<<v.GetZ()<<" ";
        std::cout<<"\n";
    }
}
