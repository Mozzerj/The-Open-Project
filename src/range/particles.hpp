// effects.hpp uses this file to emit and integrate short-lived visual particles.
// Session assets supply the particle counts for each effect so packages can tune emission cost.
#pragma once
#include "session_assets.hpp"
#include "frame.hpp"
#include "range_cues.hpp"
#include "world.hpp"

namespace top::range {
// Client particles use metres, seconds and a fixed 10 ms integration step.
// Texture variation is sampled once at emission, independently of the camera.
struct Particle {
    ParticleKind kind;
    Vec position,velocity,variation;
    float radius,growth,drag,vertical,aspect,opacity;
    int lifetime,age{};
    bool bounced{};

    bool step(Vec wind,const Terrain* terrain) {
        if(++age>=lifetime) return false;
        constexpr float dt=.01f;
        auto old=velocity;
        velocity=velocity+(wind-velocity)*(drag*dt);
        velocity.y+=vertical*dt;
        position=position+(old+velocity)*(.5f*dt);
        radius+=growth*dt;
        growth*=1.f-drag*dt;
        if(kind==ParticleKind::clod || kind==ParticleKind::spark) {
            float floor=terrain ? terrain->ground(position.x,position.z) : 0.f;
            if(position.y<=floor && velocity.y<0) {
                if(bounced || velocity.y>-.8f) return false;
                position.y=floor+radius;
                velocity=velocity*.48f;
                velocity.y*=-.54f;
                bounced=true;
            }
        }
        return true;
    }
    bool advance(std::int64_t ticks,Vec wind,const Terrain* terrain) {
        if(ticks>=lifetime-age) return false;
        for(std::int64_t i=0;i<ticks;++i)
            if(!step(wind,terrain)) return false;
        return true;
    }
    ParticleSprite sprite(bool blast) const {
        float life=float(age)/float(lifetime);
        float fade=saturate((1-life)*1.6f);
        if(kind==ParticleKind::flash) fade=1-life;
        if(kind==ParticleKind::smoke || kind==ParticleKind::dust || kind==ParticleKind::soil)
            fade*=saturate(float(age+1)/8.f);
        return {position,variation,velocity,{radius*aspect*resources.sizeScale,radius*resources.sizeScale,opacity*fade*resources.opacityScale},
                {float(kind),age*.01f,blast ? 1.f : 0.f}};
    }
};

class ParticleSource {
    std::uint32_t state;
    float sample() {
        state=1664525u*state+1013904223u;
        return float(state>>8)*(1.f/16777216.f);
    }
    static Vec radial(float turns) {
        float a=turns*6.2831853f;
        return {std::cos(a),0,std::sin(a)};
    }
public:
    explicit ParticleSource(std::uint32_t key) : state(key) {}
    void blast(std::vector<Particle>& out,Vec point,Vec outward) {
        out.reserve(284);
        Vec ground{point.x,.18f,point.z};
        for(int i=0;i<resources.particles[0];++i) {
            Vec r{sample(),sample(),sample()};
            float heat=r.z*r.z;
            Vec v=radial(r.x)*(.25f+5.75f*sample());
            v.y=-1.7f+11.f*heat;
            out.push_back({ParticleKind::smoke,point+outward*.36f,v,r,
                .27f,2.2f+2.5f*r.y,1.8f,.3f+1.65f*heat,1.06f,.56f+.32f*heat,
                i==0 ? 600 : 370+int(230*r.y)});
        }
        for(int i=0;i<resources.particles[1];++i) {
            Vec r{sample(),sample(),sample()};
            Vec dir=radial(r.x);
            Vec v=dir*(5.f+27.f*r.z)+outward*2.f;
            v.y=.6f+3.1f*r.y;
            out.push_back({ParticleKind::dust,ground,v,r,.08f,3.2f+2.5f*r.y,
                           4.2f,.45f,2.3f,.66f,175+int(130*r.y)});
        }
        for(int i=0;i<resources.particles[2];++i) {
            Vec r{sample(),sample(),sample()};
            Vec v=radial(r.x)*(1.4f+9*r.z)+outward*1.35f;
            v.y=2.1f+11*r.y;
            out.push_back({ParticleKind::clod,ground,v,r,.016f+.035f*r.z,0,.13f,
                           -9.81f,.56f,1,150+int(130*r.y)});
        }
        // Correlated launch velocities give a spray a common direction.
        // Each grain is then integrated independently.
        for(int jet=0;jet<10;++jet) {
            Vec dir=radial(sample());
            Vec axis=dir*(9.f+23.f*sample())+outward*3;
            axis.y=8+31*sample();
            for(int i=0;i<8;++i) {
                Vec r{sample(),sample(),sample()};
                float f=(float(i)+.7f+.6f*r.x)/8.3f;
                Vec v=axis*f+radial(r.y)*1.7f;
                out.push_back({ParticleKind::spray,ground,v,r,.14f,1.5f+3.f*f,
                               5.7f,-16.f,.73f-.48f*f,.96f,68+int(39*r.z)});
            }
        }
        for(int i=0;i<20;++i) {
            Vec r{sample(),sample(),sample()};
            Vec v=radial(r.x)*(1.2f+12.f*r.z);
            v.y=4+15*r.y;
            out.push_back({ParticleKind::soil,ground+outward*.72f,v,r,.28f,5.f+4.f*r.z,
                           7.f,-18.f,.78f,.93f,55+int(35*r.x)});
        }
        for(int i=0;i<20;++i) {
            Vec r{sample(),sample(),sample()};
            Vec v=radial(r.x)*(2+21*r.z);
            v.y=-11+32*r.y;
            out.push_back({ParticleKind::flash,point+outward*.53f+v*.016f,v,r,
                           .33f,9.f+6*r.z,21.f,1.f,.82f,1,5+int(10*r.z)});
        }
    }
    void impact(std::vector<Particle>& out,Vec point,Vec outward,bool metal) {
        out.reserve(27);
        point=point+outward*.035f;
        out.push_back({ParticleKind::mark,point,{},{},.032f,0,0,0,1,1,90});
        for(int i=1;i<resources.particles[3]+1;++i) {
            Vec r{sample(),sample(),sample()};
            Vec dir=radial(r.x);
            if(i<16 && !metal) {
                Vec v=dir*(1.65f*r.y)+outward*.6f;
                v.y=.3f+2.3f*r.z;
                out.push_back({ParticleKind::dust,point,v,r,.05f,1.25f,4,.33f,.72f,
                               .67f,i==1 ? 120 : 78+int(42*r.y)});
            } else {
                Vec v=dir*(.42f+2.4f*r.z)+outward*1.38f;
                v.y=.6f+2.9f*r.y;
                out.push_back({metal ? ParticleKind::spark : ParticleKind::clod,
                               point,v,r,metal ? .034f : .014f,0,.12f,-9.81f,
                               metal ? .38f : .64f,1,metal ? 27 : 55});
            }
        }
    }
};
} // namespace top::range
