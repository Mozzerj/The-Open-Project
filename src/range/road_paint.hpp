// Terrain pages pass the selected survey span to ridge.vert. Interpolate
// both coordinates through the rut mesh so gravel and snow stop together.
#pragma once
#include "road_network.hpp"

namespace top::range {
struct RoadPaint {
    float nx,nz,half,side,overrun,sign,tag,shoulder;
    bool capped,both,join;
    float x,z;
    int span;
    const RoadNetwork& routes;

    RoadPaint(const RoadNetwork& network,int id,float cx,float cz,float step,int centre,int edge)
        :x(cx),z(cz),span(id),routes(network) {
        const auto& p=routes.spans[span];
        const auto& s=routes.sections[p.section];
        float scale=std::sqrt(p.inv);
        nx=p.dz*scale;
        nz=-p.dx*scale;
        half=s.width*.5f;
        side=(x-p.x)*nx+(z-p.z)*nz;
        float along=(z-p.z)*nx-(x-p.x)*nz;
        float length=(p.dx*p.dx+p.dz*p.dz)*scale;
        sign=along<length*.5f ? -1.f : 1.f;
        overrun=sign<0 ? -along : along-length;
        // Most quads lie wholly between stations and keep their old layout.
        float reach=.5f*step*(std::abs(nx)+std::abs(nz));
        capped=overrun>-reach;
        both=overrun+length<reach;
        join=step<=half && std::abs(side)>reach && overrun<reach && overrun+half+s.shoulder+reach>0;
        tag=float(1+centre+16*edge);
        shoulder=std::min(9.9f,s.shoulder/half);
        // A coarse quad may straddle both ends of a short span. Carry
        // the centre station and its half-length in that case.
        if(both) {
            overrun=along-length*.5f;
            sign=1.f;
            tag+=256*(1+std::round(16*length/half));
        }
    }

    void corner(float dx,float dz,float& green,float& blue) const {
        float lateral=(side+dx*nx+dz*nz)/half;
        float beyond=(overrun+sign*(dz*nx-dx*nz))/half;
        // On the inside of a bend the nearest span can change within a
        // quad. Share the corner's actual edge across both sides of the
        // join. Keep the selected material at mixed-surface junctions.
        if(join && !both) {
            auto hit=routes.at(x+dx,z+dz);
            if(hit.span>=0 && hit.span!=span &&
               routes.spans[hit.span].section==routes.spans[span].section) {
                float other=hit.distance/half,cap=std::max(0.f,beyond);
                if(other*other+.0001f<lateral*lateral+cap*cap) {
                    lateral=std::copysign(other,lateral);
                    beyond=std::min(0.f,beyond);
                }
            }
        }
        if(!capped) {
            green=-tag-shoulder*.1f;
            blue=lateral;
            return;
        }
        // Keep both values affine, including when subdividing. Integral
        // parts carry the material pair and shoulder ratio, fractions
        // carry signed offsets in half-widths. No extra vertex attribute.
        float range=both ? 32.f : 256.f;
        green=-(256+tag+.5f+std::clamp(beyond/range,-.45f,.45f));
        blue=std::round(shoulder*256)+.5f+std::clamp(lateral,-127.f,127.f)/256;
    }
};
}
