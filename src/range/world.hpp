#pragma once
#include "../fixed_step.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace top::range {
struct Vec {
    float x{}, y{}, z{};
    Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec operator-(Vec b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec operator*(float k) const { return {x*k,y*k,z*k}; }
    bool operator==(const Vec&) const = default;
};
inline float length2(float x, float z) { return x*x + z*z; }
inline float saturate(float x) { return std::clamp(x,0.f,1.f); }
inline float height_node(int ix, int iz) {
    float x = float(ix), z = float(iz);
    float d = std::sqrt(length2(x,z));
    float fade = saturate((d-44)/35);
    // Level service road through the floor of the valley.
    float verge = saturate((std::abs(x)-4)/16);
    return fade*verge*(5 + 3*std::sin(.075f*x+.08f*z) + 2*std::sin(.11f*z-.06f*x)
                 + .7f*std::sin(.25f*x)*std::cos(.23f*z)+.14f*std::sin(x*.91f+z*.38f));
}

// Match the two triangles emitted per two-metre cell, including negative cells.
inline float ground(float x, float z) {
    int i = int(std::floor(x/2))*2, j = int(std::floor(z/2))*2;
    float a = (x-i)/2, b = (z-j)/2;
    auto l = height_node(i,j), r = height_node(i+2,j+2);
    return a >= b ? l*(1-a)+height_node(i+2,j)*(a-b)+r*b
                  : l*(1-b)+height_node(i,j+2)*(b-a)+r*a;
}
struct Box { Vec lo, hi; };
enum Keys : unsigned { forward=1, back=2, left=4, right=8, sprint=16, crouch=32, jump=64, reset=128 };
struct Input {
    unsigned keys{};
    int mx{}, my{};
    bool observing{};
    bool operator==(const Input&) const = default;
};
struct Player {
    Vec feet{0,0,18}, velocity{};
    float yaw{}, pitch{-.035f}, eye=1.68f;
    bool grounded=true, observing=false;
    static constexpr float zoom=4;
    Vec look() const {
        float v=std::cos(pitch);
        return {std::sin(yaw)*v,std::sin(pitch),-std::cos(yaw)*v};
    }
    float stepOffset{};
    Vec camera() const { return feet + Vec{0,eye+stepOffset,0}; }
    bool operator==(const Player&) const = default;
};
struct World {
    std::vector<Box> solids;
    static bool overlaps(Vec p,const Box& b) {
        float dx=p.x-std::clamp(p.x,b.lo.x,b.hi.x);
        float dz=p.z-std::clamp(p.z,b.lo.z,b.hi.z);
        return length2(dx,dz)<.32f*.32f;
    }
    bool clear(Vec p, float height) const {
        if (std::abs(p.x)>114 || std::abs(p.z)>114) return false;
        for (const auto& b : solids)
            if (p.y<b.hi.y && p.y+height>b.lo.y && overlaps(p,b)) return false;
        return true;
    }
    float support(Vec p,float ceiling) const {
        float floor=ground(p.x,p.z);
        for (const auto& b:solids)
            if (b.hi.y>floor && b.hi.y<=ceiling && overlaps(p,b)) floor=b.hi.y;
        return floor;
    }
    bool tick(Player& p, Input in) const {
        if (in.keys>255) return false;
        if (in.keys&reset) { p=Player{}; return true; }
        p.observing=in.observing;
        const float sensitivity=.0022f/(p.observing ? Player::zoom : 1);
        p.yaw=std::remainder(p.yaw+in.mx*sensitivity,6.2831853f);
        p.pitch=std::clamp(p.pitch-in.my*sensitivity,-1.49f,1.49f);
        auto k=in.keys;
        float eye=(k&crouch) ? 1.05f : 1.68f;
        float next_eye=p.eye+std::clamp(eye-p.eye,-.04f,.04f);
        if (clear(p.feet,next_eye+.14f)) p.eye=next_eye;
        float f=float(bool(k&forward))-float(bool(k&back));
        float s=float(bool(k&right))-float(bool(k&left));
        float speed=(k&crouch) ? 1.8f : (k&sprint) ? 6.4f : 3.6f;
        if (f && s) speed*=.70710678f;
        float c=std::cos(p.yaw), t=std::sin(p.yaw);
        float accel=p.grounded ? .29f : .035f;
        auto& v=p.velocity;
        // Limit the horizontal change as one vector. Independent axis limits
        // would rotate the velocity towards the world diagonal during starts.
        const float target_x=(t*f+c*s)*speed, target_z=(t*s-c*f)*speed;
        const float dx=target_x-v.x, dz=target_z-v.z;
        const float delta=std::sqrt(length2(dx,dz));
        if (delta<=accel) {
            v.x=target_x;
            v.z=target_z;
        } else {
            const float fraction=accel/delta;
            v.x+=dx*fraction;
            v.z+=dz*fraction;
        }
        if ((k&jump) && !(k&crouch) && p.grounded) { v.y=3.25f; p.grounded=false; }
        // A grounded cylinder can step onto a low tread, but must fit
        // both above the old footprint and at the new position.
        constexpr float step=.22f;
        float start=p.feet.y;
        bool onSolid=start>ground(p.feet.x,p.feet.z);
        float body=p.eye+.14f;
        for (int axis=0;axis<2;++axis) {
            Vec q=p.feet;
            float& velocity=axis ? v.z : v.x;
            (axis ? q.z : q.x)+=velocity*.01f;
            float floor=support(q,p.grounded ? start+step : q.y);
            if (p.grounded && floor>=start-step && floor<=start+step) q.y=floor;
            Vec raised{p.feet.x,q.y,p.feet.z};
            if (clear(q,body) && (q.y<=p.feet.y || clear(raised,body))) p.feet=q;
            else velocity=0;
        }
        if (p.grounded && (onSolid || p.feet.y>ground(p.feet.x,p.feet.z)))
            p.stepOffset+=start-p.feet.y;
        v.y-=.0981f;
        float floor=support(p.feet,p.feet.y);
        Vec q=p.feet;
        q.y=std::max(floor,q.y+v.y*.01f);
        if (clear(q,body)) p.feet=q;
        else v.y=0;
        p.grounded=p.feet.y<=floor;
        if (p.grounded) v.y=0;
        // Ease the view across discrete risers without changing collision.
        p.stepOffset=std::clamp(p.stepOffset*.75f,-.18f,.18f);
        if (std::abs(p.stepOffset)<.0001f ||
            (p.stepOffset>0 && !clear(p.feet,body+p.stepOffset))) p.stepOffset=0;
        return true;
    }
};

struct Run { Input input; int ticks; Player end; };
class Simulation {
    const World& world_;
    FixedStep clock_{std::chrono::milliseconds(10),8};
    std::vector<Run> tape_;
    Player player_;
public:
    explicit Simulation(const World& world) : world_(world) { clock_.start(); }
    const Player& player() const { return player_; }
    auto ticks() const { return clock_.completed(); }
    bool pump(std::chrono::nanoseconds elapsed, Input& input) {
        return clock_.pump(elapsed,[&](auto) {
            if (!world_.tick(player_,input)) return false;
            if (tape_.empty() || tape_.back().input!=input || tape_.back().ticks>=60000)
                tape_.push_back({input,0,{}});
            ++tape_.back().ticks;
            tape_.back().end=player_;
            input.mx=input.my=0;
            input.keys &= ~(jump|reset);
            return true;
        });
    }
    bool verify() {
        if (!clock_.stop()) return false;
        Player replay;
        std::int64_t n=0;
        for (const auto& r:tape_) {
            for (int i=0;i<r.ticks;++i) {
                if (!world_.tick(replay,r.input)) return false;
                ++n;
            }
            if (replay!=r.end) return false;
        }
        return n==ticks() && replay==player_;
    }
};
} // namespace top::range
