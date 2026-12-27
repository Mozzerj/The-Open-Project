// Included inside Jolt's heightfield translation unit by jolt_wheels.py.
// Bound a swept cylinder in an orthogonal frame aligned with travel and axle.
// Retain Jolt's original traversal, contact order, edges and exact solver.
namespace {
struct WheelBounds {
    bool enabled=false;
    Vec3 start,axle,down,across,travel;
    float halfWidth,radiusSquared;

    void Init(const ShapeCast& cast,const ShapeCastSettings& settings,Vec3Arg scale) {
        if(cast.mShape->GetSubType()!=EShapeSubType::Cylinder ||
           cast.mScale!=Vec3::sOne() || scale!=Vec3::sOne()) return;
        const auto& tyre=*static_cast<const CylinderShape*>(cast.mShape);
        start=cast.mCenterOfMassStart.GetTranslation();
        axle=cast.mCenterOfMassStart.GetAxisY();
        across=axle.Cross(cast.mDirection);
        if(across.LengthSq()<1.e-8f) return;
        across=across.Normalized();
        down=across.Cross(axle);
        travel=Project(cast.mDirection);
        const float margin=.002f+settings.mCollisionTolerance;
        halfWidth=tyre.GetHalfHeight()+margin;
        radiusSquared=Square(tyre.GetRadius()+margin);
        enabled=true;
    }
    Vec3 Project(Vec3Arg v) const {
        return Vec3(v.Dot(across),v.Dot(axle),v.Dot(down));
    }
    bool Misses(Vec3Arg a,Vec3Arg b,Vec3Arg c,float fraction) const {
        if(!enabled) return false;
        Vec3 x=Project(a-start), y=Project(b-start), z=Project(c-start);
        // Enclose all triangle points relative to all remaining wheel centres.
        Vec3 end=travel*fraction;
        Vec3 lo=Vec3::sMin(x,Vec3::sMin(y,z))-Vec3::sMax(end,Vec3::sZero());
        Vec3 hi=Vec3::sMax(x,Vec3::sMax(y,z))-Vec3::sMin(end,Vec3::sZero());
        Vec3 gap=Vec3::sMax(Vec3::sZero(),Vec3::sMax(lo,-hi));
        return gap.GetY()>halfWidth || Square(gap.GetX())+Square(gap.GetZ())>radiusSquared;
    }
};
}
