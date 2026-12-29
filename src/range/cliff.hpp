// World 2 depth chart shared by the terrain worker and physical queries.
// A monotone elevation axis admits undercuts without voxelising the mountain.
#pragma once
#include "rocks.hpp"

namespace top::range {
struct Cliff {
    // Local +X always climbs. Quarter turns keep the shared 2 m lattice
    // exact and preserve winding for collision and lighting.
    int turn{};
    bool singlePage{};
    int width() const {return turn%2 ? length : run;}
    int depth() const {return turn%2 ? run : length;}
    Vec rotate(Vec d) const {
        if(turn==1) return {-d.z,d.y,d.x};
        if(turn==2) return {-d.x,d.y,-d.z};
        if(turn==3) return {d.z,d.y,-d.x};
        return d;
    }
    Vec local(Vec p) const {
        float u=p.x-x,v=p.z-z;
        if(turn==1) return {x+v,p.y,z+(length-u)};
        if(turn==2) return {x+(run-u),p.y,z+(length-v)};
        if(turn==3) return {x+(run-v),p.y,z+u};
        return p;
    }
    Vec world(Vec p) const {
        float u=p.x-x,v=p.z-z;
        if(turn==1) return {x+(length-v),p.y,z+u};
        if(turn==2) return {x+(run-u),p.y,z+(length-v)};
        if(turn==3) return {x+v,p.y,z+(run-u)};
        return p;
    }
    int run{2},x{},z{},length{},segments{},rows{},columns{};
    float closeRange{},middleRange{};
    std::vector<short> mm;
    std::vector<unsigned char> sky;
    std::vector<float> toe,crest;

    std::array<std::vector<float>,2> ends;
    Cliff(std::istream& input,int half,bool traced=false,bool page=false,std::istream* binary=nullptr) : singlePage(page) {
        auto check=[](bool ok){if(!ok) throw std::runtime_error("Invalid World 2 cliff");};
        if(page) check(input>>turn && turn>=0 && turn<4);
        if(traced) check(input>>run && (run==4 || run==8 || run==16));
        check(input>>x>>z>>length>>segments>>rows>>closeRange>>middleRange &&
              x>0 && x<2*half && z>0 && z<2*half && x%2==0 && z%2==0 &&
              length>=4 && length%2==0 && length<=256 && z+depth()<2*half &&
              (binary ? (x%32+width()<=32 && z%32+depth()<=32) :
               (x%32>=2 && x%32<=30-width() && (!page || (z%32>=2 && z%32<=30-depth())))) &&
              (traced || (z%32>=2 && length<=30-z%32)) &&
              (segments==8 || segments==16 || segments==32) && rows>=16 && rows<=256 && rows%8==0 &&
              closeRange>0 && closeRange<middleRange && middleRange<=2000);
        check(!traced || (rows%(4*run)==0 && length*segments*rows<=524288));
        x-=half; z-=half;
        columns=length/2*segments;
        mm.resize((columns+1)*(rows+1));
        for(int j=0;j<=rows;++j) for(int i=0;i<=columns;++i) {
            auto& d=mm[j*(columns+1)+i];
            if(binary) {
                unsigned char b[2];
                check(bool(binary->read(reinterpret_cast<char*>(b),2)));
                int raw=b[0]+256*b[1];
                d=short(raw>=32768 ? raw-65536 : raw);
            } else check(bool(input>>d));
            check(std::abs(d)<=run*1000 && run*1000*j>=d*rows && run*1000*(j-rows)<=d*rows &&
                  (!d || (i && i<columns && j && j<rows)));
        }
        if(binary) check(binary->get()=='\n');
        // Scan down once. A nearer lip higher up blocks falling snow.
        sky.resize(mm.size());
        for(int i=0;i<=columns;++i) {
            float nearest=float(run);
            for(int j=rows;j>=0;--j) {
                int k=j*(columns+1)+i;
                float d=float(run)*j/rows-mm[k]*.001f;
                sky[k]=static_cast<unsigned char>(255*saturate(1-(d-nearest)*9));
                nearest=std::min(nearest,d);
            }
        }
        std::string extra;
        check(!(input>>extra));
    }
    template<class Height> void fit(int ox,int oz,Height sample) {
        x-=ox; z-=oz;
        auto height=[&](int a,int b){
            auto p=world({float(a),0,float(b)});
            return sample(int(p.x),int(p.z));
        };
        for(int side=0;side<2;++side) for(int i=0;i<=run;i+=2)
            ends[side].push_back(height(x+i,z+side*length));
        for(int j=0;j<=length;j+=2) {
            toe.push_back(height(x,z+j));
            crest.push_back(height(x+run,z+j));
            if(!(crest.back()>toe.back()+1)) throw std::runtime_error("Cliff needs rising terrain");
        }
    }
    bool replaces(int a,int b) const {return a>=x && a<x+width() && b>=z && b<z+depth();}
    Vec point(int i,int j) const {return world(localPoint(i,j));}
    Vec localPoint(int i,int j) const {
        int k=std::min(i/segments,length/2-1);
        float f=float(i-k*segments)/segments,t=float(j)/rows;
        float y=std::lerp(std::lerp(toe[k],toe[k+1],f),std::lerp(crest[k],crest[k+1],f),t);
        if(run>2 && (i==0 || i==columns)) {
            const auto& bank=ends[i==columns];
            int m=std::min(int(t*run/2),run/2-1);
            y=std::lerp(bank[m],bank[m+1],t*run/2-m);
        }
        return {x+(run*t-.001f*mm[j*(columns+1)+i]),y,
                z+2.f*i/segments};
    }
    // One fixed physical resolution regardless of camera, streaming or PiP.
    static constexpr int step=2;
    template<class Emit> void triangles(int first,int last,Emit emit) const {
        for(int i=first;i<last;i+=step) {
            Vec a=point(i,0),b=point(i+step,0);
            for(int j=step;j<=rows;j+=step) {
                Vec c=point(i+step,j),d=point(i,j);
                emit(a,b,c); emit(a,c,d);
                a=d; b=c;
            }
        }
    }
    bool contains(float u,float v) const {
        return u>=x && u<x+width() && v>=z && v<z+depth();
    }
    int column(float v) const {
        return std::clamp(int((v-z)*segments/(2*step))*step,0,columns-step);
    }
    // Slice the same two triangles as Jolt at constant Z, walking uphill.
    // The lowest crossing supports feet. Higher solid spans block headroom.
    template<class Emit> float spans(float u,float v,Emit emit) const {
        Vec q=local({u,0,v});
        int i=column(q.z);
        float f=((q.z-z)*segments*.5f-i)/step;
        if(q.x>=x+run) return std::lerp(point(i,rows).y,point(i+step,rows).y,f);
        // Work relative to the probe so world-coordinate rounding cannot
        // shift a shallow intersection several millimetres up the face.
        auto offset=[&](Vec a){return turn==0 ? a.x-u : turn==1 ? a.z-v : turn==2 ? u-a.x : v-a.z;};
        auto slice=[&](Vec a,Vec b){return Vec{std::lerp(offset(a),offset(b),f),std::lerp(a.y,b.y,f),0};};
        Vec a=point(i,0),prev=slice(a,point(i+step,0));
        float floor=prev.y,bottom=0;
        bool first=true;
        auto edge=[&](Vec q){
            if((prev.x<=0)!=(q.x<=0)) {
                float y=std::lerp(prev.y,q.y,-prev.x/(q.x-prev.x));
                if(first) {floor=y;first=false;}
                else if(q.x<=0) bottom=y;
                else emit(bottom,y);
            }
            prev=q;
        };
        for(int j=step;j<=rows;j+=step) {
            Vec b=point(i+step,j),d=point(i,j);
            edge(slice(a,b)); edge(slice(d,b));
            a=d;
        }
        return floor;
    }
    float ray(Vec eye,Vec dir,float start,float limit) const {
        Vec p=local(eye+dir*start),q=local(eye+dir*limit);
        if(std::max(p.x,q.x)<x || std::min(p.x,q.x)>x+run ||
           std::max(p.z,q.z)<z || std::min(p.z,q.z)>z+length) return -1;
        auto cross=[](Vec a,Vec b){return Vec{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
        auto dot=[](Vec a,Vec b){return a.x*b.x+a.y*b.y+a.z*b.z;};
        float hit=-1;
        triangles(column(std::min(p.z,q.z)),column(std::max(p.z,q.z))+step,[&](Vec a,Vec b,Vec c){
            Vec e=b-a,f=c-a,h=cross(dir,f);
            float det=dot(e,h);
            if(std::abs(det)<1e-9f) return;
            Vec s=eye-a,k=cross(s,e);
            float u=dot(s,h)/det,v=dot(dir,k)/det;
            if(u<-.00001f || v<-.00001f || u+v>1.00001f) return;
            float t=dot(f,k)/det;
            if(t>=start && t<=limit) hit=limit=t;
        });
        return hit;
    }
};
}
