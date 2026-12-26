// WheelContacts uses Jolt's cooked triangles to certify smooth static support.
// This experiment never samples render terrain or retains a body pointer.
#pragma once
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

namespace top::range {
class WheelPlane {
    JPH::BodyID id;
    JPH::AABox region;
    JPH::Vec3 anchor,up;
    bool valid{};

    bool inspect(const JPH::TransformedShape& shape) {
        using namespace JPH;
        // Bound classification work. Dense, non-planar and open surfaces
        // take the ordinary cylinder path. A ray below confirms actual support.
        constexpr int limit=Shape::cGetTrianglesMinTrianglesRequested;
        Float3 raw[3*limit];
        TransformedShape::GetTrianglesContext context;
        shape.GetTrianglesStart(context,region,RVec3::sZero());
        int count=shape.GetTrianglesNext(context,limit,raw);
        if(!count || count==limit) return false;
        Vec3 vertices[3*limit];
        for(int i=0;i<count*3;++i) vertices[i]=Vec3(raw[i]);
        if(shape.GetTrianglesNext(context,limit,raw)) return false;
        anchor=vertices[0];
        up=(vertices[1]-anchor).Cross(vertices[2]-anchor).NormalizedOr(Vec3::sZero());
        if(up.GetY()<.8f) return false;
        auto next=[](int i){return i%3==2 ? i-2 : i+1;};
        for(int i=0;i<3*count;++i) {
            Vec3 a=vertices[i],b=vertices[next(i)];
            if(std::abs((a-anchor).Dot(up))>.0001f) return false;
            if(i%3==0 && (b-a).Cross(vertices[i+2]-a).Dot(up)<=0) return false;
            AABox edge(a,a);
            edge.Encapsulate(b);
            if(!edge.Overlaps(region)) continue;
            // Any exposed edge could be a hole or drop within tyre reach.
            int pairs=0;
            for(int k=0;k<3*count;++k)
                if(vertices[k]==b && vertices[next(k)]==a) ++pairs;
            if(pairs!=1) return false;
        }
        return true;
    }
public:
    bool prepare(const JPH::Body& surface,const JPH::AABox& bounds) {
        using namespace JPH;
        if(surface.GetShape()->GetSubType()!=EShapeSubType::Mesh) return false;
        // Round outwards in fixed cells. Replaying the same pose must select
        // the same region even after restore with an empty cache.
        auto snap=[](float v){return 2.f*std::floor(v*.5f);};
        auto cell=[&](Vec3 v){return Vec3(snap(v.GetX()),snap(v.GetY()),snap(v.GetZ()));};
        AABox box(cell(bounds.mMin),cell(bounds.mMax)+Vec3::sReplicate(2));
        if(id!=surface.GetID() || box.mMin!=region.mMin || box.mMax!=region.mMax) {
            id=surface.GetID();
            region=box;
            valid=inspect(surface.GetTransformedShape());
        }
        return valid;
    }

    bool support(const JPH::Body& surface,const JPH::CylinderShape& tyre,JPH::Vec3Arg axle,
                 JPH::Vec3Arg origin,JPH::Vec3Arg direction,float travel,JPH::SubShapeID& sub,
                 JPH::RVec3& point,JPH::Vec3& normal,float& length) const {
        using namespace JPH;
        float down=-up.Dot(direction);
        if(down<.8f) return false;
        float tilt=up.Dot(axle);
        float radial=std::sqrt(std::max(0.f,1.f-tilt*tilt));
        if(radial<.8f) return false;
        // Project the rounded tyre onto the normal, including width on banks.
        float rim=tyre.GetConvexRadius();
        float extent=(tyre.GetRadius()-rim)*radial+(tyre.GetHalfHeight()-rim)*std::abs(tilt)+rim;
        float gap=((origin-anchor).Dot(up)-extent)/down;
        if(gap<0 || gap>travel) return false;
        Vec3 centre=origin+gap*direction;
        Vec3 contact=centre-extent*up;
        RayCastResult hit;
        if(!surface.GetTransformedShape().CastRay(RRayCast(contact+.01f*up,-.02f*up),hit)) return false;
        sub=hit.mSubShapeID2;
        point=contact;
        normal=up;
        length=gap;
        return true;
    }
};
}
