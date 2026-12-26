// WheelContacts uses Jolt's cooked triangles to certify smooth static support.
// This experiment never samples render terrain or retains a body pointer.
#pragma once
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

namespace top::range {
// One cache per resident 8 m soil patch. The serial vehicle step reads
// Jolt's quantised bed after all writes. The save owns only the soil data.
struct BedSupport {
#ifdef TOP_SMALL_BED_CELLS
    static constexpr int stride=10;
#else
    static constexpr int stride=20;
#endif
    static constexpr int count=80/stride;
    struct Cell { float y{},dx{},dz{}; int state{}; };
    std::array<Cell,count*count> cells{};

    void invalidate(int x,int z,int width,int height) {
        // Include neighbouring cells sharing a recompressed boundary.
        for(int j=0;j<count;++j) for(int i=0;i<count;++i)
            if(i*stride<x+width && (i+1)*stride>=x && j*stride<z+height && (j+1)*stride>=z)
                cells[j*count+i].state=0;
    }
    static void classify(Cell& c,const JPH::HeightFieldShape& shape,int x,int z) {
        c.state=-1;
        c.y=shape.GetPosition(x,z).GetY();
        c.dx=(shape.GetPosition(x+stride,z).GetY()-c.y)/stride;
        c.dz=(shape.GetPosition(x,z+stride).GetY()-c.y)/stride;
        for(int j=0;j<=stride;++j) for(int i=0;i<=stride;++i) {
            if(shape.IsNoCollision(x+i,z+j)) return;
            float error=shape.GetPosition(x+i,z+j).GetY()-(c.y+i*c.dx+j*c.dz);
            if(std::abs(error)>.0001f) return;
        }
        c.state=1;
    }
    bool plane(const JPH::Body& body,const JPH::AABox& sweep,JPH::Vec3& anchor,JPH::Vec3& normal) {
        using namespace JPH;
        const auto& shape=*static_cast<const HeightFieldShape*>(body.GetShape());
        auto base=body.GetPosition();
        auto lo=(sweep.mMin-base)*10,hi=(sweep.mMax-base)*10;
        if(lo.GetX()<=0 || lo.GetZ()<=0 || hi.GetX()>=80 || hi.GetZ()>=80) return false;
        int x=int(lo.GetX())/stride,z=int(lo.GetZ())/stride;
        auto& first=cells[z*count+x];
        for(int j=z;j<=int(hi.GetZ())/stride;++j) for(int i=x;i<=int(hi.GetX())/stride;++i) {
            auto& c=cells[j*count+i];
            if(!c.state) classify(c,shape,i*stride,j*stride);
            if(c.state<0 || std::abs(c.dx-first.dx)>.000001f || std::abs(c.dz-first.dz)>.000001f ||
               std::abs(c.y-first.y-stride*((i-x)*first.dx+(j-z)*first.dz))>.0001f) return false;
        }
        anchor=base+Vec3(.1f*x*stride,first.y,.1f*z*stride);
        normal=Vec3(-10*first.dx,1,-10*first.dz).Normalized();
        return normal.GetY()>=.8f;
    }
};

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
    bool prepareBed(const JPH::Body& body,const JPH::AABox& sweep) {
        auto* bed=reinterpret_cast<BedSupport*>(body.GetUserData());
        return bed && bed->plane(body,sweep,anchor,up);
    }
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
