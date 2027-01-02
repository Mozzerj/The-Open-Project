// range_gl.cpp checks static upload inputs before either renderer uses them.
// Exercise the public box and home builders, including a split survey cell.
#pragma once
#include "../../src/range/surface_data.hpp"
#include "../../src/range/landmark_mesh.hpp"
#include <sstream>

namespace top::range {
inline void checkShelter() {
    SurfaceData data;
    for(int material:{0,2}) {
        MeshBuilder out;
        out.box(0,4,0,8,4,.2f,0x808080,float(material));
        auto count=out.mesh.size();
        out.box(0,8,2,8,.25f,4,0x808080,float(material));
        data.prepare(std::span<const Vertex>(out.mesh));
        data.staticShelter();
        for(size_t i=0;i<data.staging.size();++i) {
            auto p=data.staging[i].source.pattern;
            if(i/6==2 ? !(p.x>.1f && p.y<=0 && p.z==-2048) : p!=Vec{})
                throw std::runtime_error("Canopy must affect only the covered side");
        }
        out.mesh.resize(count);
        data.prepare(std::span<const Vertex>(out.mesh));
        data.staticShelter();
        for(auto& v:data.staging) if(v.source.pattern!=Vec{})
            throw std::runtime_error("Shelter survived canopy removal");
    }
    for(int turn=0;turn<4;++turn) for(bool textured:{false,true}) {
        island::SiteDetails site;
        std::istringstream finish("7 8 2 16777215 1");
        site.read("site_finish",finish,1024);
        std::istringstream home("house 320 -320 34 12 8 3.1 2 2.2 .22 "+
            std::to_string(turn)+" 1 9713221 3553852"+(textured ? " 1 0 1" : ""));
        site.read("site_home",home,1024);
        Landmarks index;
        site.place({256,0,-256},index,[](int,int){return 20.f;},14);
        island::SiteGround pads(site);
        // Draw only the first panel beside the door. Its roof is in the
        // survey, but missing from this upload, as at a page boundary.
        MeshBuilder out;
        island::drawLandmark(out,site.boxes.front(),64,site);
        data.prepare(std::span<const Vertex>(out.mesh));
        data.shelter(index,&pads,site.datum);
        auto front=site.homes.front().rotate({0,0,-1});
        int checked=0;
        for(size_t i=0;i<out.mesh.size();++i) {
            auto& v=data.staging[i].source;
            auto& raw=out.mesh[i];
            if(v.material!=raw.material || v.colour!=raw.colour || v.pos!=raw.pos)
                throw std::runtime_error("Lost home finish or geometry during shelter bake");
            if(std::abs(infantry::dot(front,data.staging[i].normal))<.99f) continue;
            ++checked;
            bool inside=infantry::dot(front,v.pos-Vec{64,20,-64})<3.9f;
            if(inside ? v.pattern.x<.2f : v.pattern.x!=0)
                throw std::runtime_error("Wrong doorway shelter");
            if(v.pattern.z!=-2048 || std::abs(v.pattern.y-(20.45f-v.pos.y))>.001f)
                throw std::runtime_error("Wrong foundation height");
        }
        if(checked!=12) throw std::runtime_error("Missing doorway panels");
    }
}
}
