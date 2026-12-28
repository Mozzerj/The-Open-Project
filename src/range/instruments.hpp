// Presentation projects cached vehicle-local panels into the shared first person
// stream. Only the occupied station samples public terrain and aircraft state.
#pragma once
#include "world.hpp"
#include "meridia.hpp"
#include <charconv>

namespace top::range {
struct FlightReadings {
    float altitude,clearance,speed,climb,heading;
    static FlightReadings read(const Truck& v,const World& w,bool metric){
        auto& f=v.body.pose;
        float datum=w.terrain.streamed?island::activeMap().roadLevel:0;
        float floor=w.support(f.o,f.o.y);
        if(w.terrain.streamed)floor=std::max(floor,-datum);
        float scale=metric?1.f:3.28084f;
        return {(f.o.y+datum)*scale,std::max(0.f,f.o.y-floor-v.cabinLayout()->clearance)*scale,
            std::hypot(v.body.velocity.x,v.body.velocity.z)*(metric?1.f:1.943844f),
            v.body.velocity.y*(metric?1.f:196.8504f),
            std::fmod(360+std::atan2(f.z.x,-f.z.z)*180/infantry::pi,360.f)};
    }
};

struct CockpitView {
    using Vertex=infantry::BodyVertex;
    struct Page {
        std::vector<Vertex> vertices;
        int next{},last=-1;
        bool valid{},working{};
    };
    std::vector<Page> pages;
    const Interior* layout{};
    int host{},zoom{};
    bool north{};
    static constexpr Vec ink{.73f,1,.88f},amber{1,.54f,.07f},cyan{.2f,.8f,1},red{1,.12f,.08f};
    // Coordinates are in a 200 by 110 logical panel, measured from its centre.
    struct Canvas {
        std::vector<Vertex>& mesh;
        Vec origin;
        float sx,sy;
        void quad(float x,float y,float a,float b,float c,float d,Vec colour,float z,int glyph=0){
            auto point=[&](float u,float v,float s,float t){
                mesh.push_back({origin+Vec{-u*sx,v*sy,-z},colour,glyph?91.f:15.f,{s,t,float(glyph)}});
            };
            point(x,y,0,0);point(x+a,y+b,3,0);point(x+a+c,y+b+d,3,5);
            point(x,y,0,0);point(x+a+c,y+b+d,3,5);point(x+c,y+d,0,5);
        }
        void rect(float x,float y,float w,float h,Vec colour,float z=.003f){
            quad(x-w/2,y+h/2,w,0,0,-h,colour,z);
        }
        void line(float x,float y,float u,float v,Vec colour,float z=.004f){
            float dx=u-x,dy=v-y,k=1.4f/std::max(.01f,std::sqrt(dx*dx+dy*dy));
            quad(x,y,dx,dy,-dy*k,dx*k,colour,z);
        }
        void text(float x,float y,std::string_view s,Vec colour=ink,float size=2){
            constexpr int font[]={075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
                025755,065656,074447,065556,074747,074744,074557,055755,072227,011152,055655,044447,
                057755,065555,025552,075744,025573,075765,074717,072222,055557,055552,055775,055255,055222,071247};
            for(char ch:s){
                int bits=ch>='0' && ch<='9'?font[ch-'0']:ch>='A' && ch<='Z'?font[10+ch-'A']:ch=='-'?00700:ch=='+'?02720:0;
                if(bits)quad(x,y,3*size,0,0,-5*size,colour,.006f,bits);
                x+=4*size;
            }
        }
        void number(float x,float y,float n,Vec colour=ink,float size=2){
            char buf[12];
            auto end=std::to_chars(buf,buf+12,int(std::round(std::clamp(n,-99999.f,99999.f)))).ptr;
            text(x,y,{buf,size_t(end-buf)},colour,size);
        }
    };
    static void navigation(Canvas& g,const World& w,const Truck& v){
        auto& f=v.body.pose;
        auto& c=*v.cabinLayout();
        if(!c.navigation){g.text(-33,5,"MAP OFF",amber);return;}
        float range=std::ldexp(c.mapRange,-v.avionics.zoom);
        float a=v.avionics.north?0.f:std::atan2(f.z.x,-f.z.z);
        float cs=std::cos(a),sn=std::sin(a),scale=50/range;
        for(int j=-4;j<=4;++j)for(int i=-8;i<=8;++i){
            float x=f.o.x+(cs*i+sn*j)*11/scale,z=f.o.z+(sn*i-cs*j)*11/scale;
            float h=w.terrain.contains(x,z)?w.terrain.ground(x,z):-10000;
            if(w.terrain.streamed)h+=island::activeMap().roadLevel;
            g.rect(i*11,j*11,11.1f,11.1f,h<0?Vec{.03f,.16f,.27f}:Vec{.13f,.26f,.19f}*(1+std::min(1.f,h*.005f)),.001f);
        }
        auto project=[&](float x,float z){
            x=(x-f.o.x)*scale;z=(z-f.o.z)*scale;
            return Vec{x*cs+z*sn,x*sn-z*cs,0};
        };
        if(w.terrain.streamed){
            auto& routes=island::activeMap().plan.ground.routes;
            int budget=256;
            for(auto& r:routes.spans){
                auto p=project(r.x-w.terrain.originX,r.z-w.terrain.originZ);
                auto q=project(r.x+r.dx-w.terrain.originX,r.z+r.dz-w.terrain.originZ);
                if(std::max(std::abs(p.x),std::abs(q.x))>94 || std::max(std::abs(p.y),std::abs(q.y))>49)continue;
                g.line(p.x,p.y,q.x,q.y,{.61f,.57f,.44f},.002f);
                if(!--budget)break;
            }
        }
        for(auto point:c.points){
            auto p=project(point.x,point.z);
            if(std::abs(p.x)<90 && std::abs(p.y)<46)g.rect(p.x,p.y,6,6,amber);
        }
        auto& cue=v.guidance;
        if(cue.label[0]){
            auto p=project(cue.target.x,cue.target.z);
            float k=std::max({1.f,std::abs(p.x)/87,std::abs(p.y)/14});
            g.line(0,0,p.x/k,p.y/k,amber);
            g.rect(p.x/k,p.y/k,7,7,amber,.005f);
            g.rect(0,37,196,32,{.02f,.035f,.04f},.005f);
            g.text(-94,50,cue.label.data(),amber);
            g.number(63,50,float(cue.delivered),cyan);
            auto delta=cue.target-f.o;
            float bearing=std::atan2(delta.x,-delta.z)*180/infantry::pi;
            g.text(-94,35,"BRG");g.number(-62,35,bearing<0?bearing+360:bearing);
            g.number(-26,35,std::hypot(delta.x,delta.z));g.text(17,35,"M");
            g.text(40,35,v.avionics.north?"N UP":"HDG UP");
        }
        float h=std::atan2(f.z.x,-f.z.z)-a;
        g.line(0,0,10*std::sin(h),10*std::cos(h),ink);
        g.rect(0,0,4,4,cyan,.005f);
        if(!cue.label[0]) {
            g.text(-91,48,v.avionics.north?"N UP":"HDG UP");
            g.number(31,48,range);g.text(83,48,"M");
        }
    }
    static void paint(Canvas& g,const World& w,const Truck& v,const Interior::Display& d){
        auto& f=v.body.pose;
        auto& r=v.rotor;
        auto& p=v.avionics;
        if(d.page==Interior::map)return navigation(g,w,v);
        if(d.page>=Interior::rotor){
            float value=d.page==Interior::rotor?v.rpm:d.page==Interior::fuel?v.fuel:FlightReadings::read(v,w,d.metric).altitude;
            auto needle=[&](float t,float start,Vec colour){
                float a=(t-.5f)*4.6f;
                g.line(start*std::sin(a)*1.8f,start*std::cos(a),80*std::sin(a),44*std::cos(a),colour);
            };
            for(int i=0;i<=10;++i)needle(i*.1f,36,ink);
            needle(saturate((value-d.low)/(d.high-d.low)),0,amber);
            g.text(-31,-19,d.page==Interior::rotor?"RPM":d.page==Interior::fuel?"L":d.metric?"M":"FT",ink,4);
            return;
        }
        if(d.page==Interior::systems){
            auto row=[&](float y,const char* left,float l,const char* right,float n){
                g.text(-96,y,left,cyan);g.number(-57,y,l);g.text(2,y,right,cyan);g.number(49,y,n);
            };
            row(50,"RPM",v.rpm,"L",v.fuel);row(34,"PWR",100*r.power,"COL",100*r.collective);
            row(18,"C",v.temperatureC,"AH",v.chargeAh);
            int i=0;
            for(auto& e:v.spec().aircraft->engines){
                float x=-96+49*i;
                g.text(x,1,"E");g.number(x+8,1,++i);
                bool ok=v.output(e.slot)>0;
                g.text(x+19,1,!ok?"BAD":v.running?"ON":"OFF",ok?ink:red);
                if(i==4)break;
            }
            g.text(-96,-16,"SAS",r.sas?ink:amber);g.text(-63,-16,"PED",r.trim?ink:amber);
            g.text(-30,-16,"HOV",r.hover?ink:amber);g.text(9,-16,p.generating?"GEN":"BAT",cyan);
            constexpr const char* warnings[]={"FUEL","RPM","GEN","ENG","INST"};
            for(int n=0;n<5;++n)if(p.alarms&(1<<n))g.text(-96+n*39,-36,warnings[n],p.accepted&(1<<n)?amber:red);
            return;
        }
        auto t=FlightReadings::read(v,w,d.metric);
        g.text(-97,49,d.metric?"MPS":"KT",cyan);g.number(-64,49,t.speed);
        g.text(-25,49,"HDG",cyan);g.number(4,49,std::round(t.heading)==360?0:t.heading);
        g.text(38,49,d.metric?"M":"FT",cyan);g.number(56,49,t.altitude);
        // Rotate the horizon in body axes, limiting the pitch travel to its window.
        float bank=std::atan2(f.x.y,f.y.y),s=std::sin(bank),b=std::cos(bank);
        float y=-std::clamp(49*f.z.y,-11.f,11.f);
        g.quad(-19*b-12*s,y-19*s+12*b,38*b,38*s,12*s,-12*b,{.09f,.35f,.57f},.001f);
        g.quad(-19*b,y-19*s,38*b,38*s,12*s,-12*b,{.46f,.26f,.13f},.001f);
        g.line(-22*b,y-22*s,22*b,y+22*s,ink);
        g.rect(0,0,16,2,amber,.005f);
        g.text(-96,14,"AGL",cyan);g.number(-96,-3,t.clearance);
        g.text(48,14,d.metric?"MPS":"FPM",cyan);g.number(48,-3,t.climb);
        g.text(-96,-34,"DRIFT",cyan);
        auto drift=[&](Vec delta,Vec colour){
            float x=-infantry::dot(delta,f.x),z=infantry::dot(delta,f.z);
            float k=12/std::max(3.f,std::hypot(x,z));
            g.rect(x*k,-39+z*k,4,4,colour,.005f);
        };
        g.line(-14,-39,14,-39,ink);g.line(0,-52,0,-26,ink);
        if(r.hover)drift(r.target-f.o,amber);
        drift(v.body.velocity,cyan);
        if(p.alarms)g.text(47,-34,"WARN",p.alarms&~p.accepted?red:amber);
    }
    void append(std::vector<Vertex>& out,const World& w,const Player& player,const Truck& v,int tick){
        auto c=v.cabinLayout();
        if(!c || !player.seated || player.vehicleHost!=v.host || v.external || !player.physical.conscious)return;
        int seat=-1;
        for(int i=0;i<c->stations;++i)if(player.deck==v.spec().seats[i])seat=i;
        if(seat<0)return;
        auto& p=v.avionics;
        auto& f=v.body.pose;
        auto project=[&](Vec q){return Vec{infantry::dot(q,player.earAxis()),infantry::dot(q,player.gazeUp()),infantry::dot(q,player.gaze())};};
        infantry::Frame view{project(f.o-player.camera()),project(f.x),project(f.y),project(f.z)};
        bool reset=layout!=c || host!=v.host || zoom!=p.zoom || north!=p.north;
        layout=c;host=v.host;zoom=p.zoom;north=p.north;
        pages.resize(c->screens.size());
        float gain=.18f*p.brightness;
        auto draw=[&](const auto& vertices,float intensity){
            for(auto vertex:vertices){
                vertex.pos=view.point(vertex.pos);vertex.colour=vertex.colour*intensity;
                out.push_back(vertex);
            }
        };
        for(size_t i=0;i<pages.size();++i){
            auto& page=pages[i];
            auto& d=c->screens[i];
            bool working=p.powered && v.function(d.slot)>0;
            bool valid=v.function(d.sensor)>0;
            if(reset || tick>=page.next || tick<page.last || working!=page.working || valid!=page.valid){
                page.vertices.clear();page.last=tick;page.next=tick+(d.period+9)/10;
                page.valid=valid;page.working=working;
                if(working){
                    Canvas canvas{page.vertices,d.centre,d.width/200,d.height/110};
                    if(valid)paint(canvas,w,v,d);
                    else canvas.text(-42,6,"NO DATA",red,3);
                }
            }
            draw(page.vertices,gain);
        }
        constexpr const char* labels[]={"","BUS","LGT","+","-","Z+","Z-","N","ACK","ENG","SAS","PED","HOV"};
        for(auto& button:c->switches){
            Canvas g{buttons,button.centre,.002f,.002f};
            g.text(-16,6,labels[int(button.command)],p.powered?ink:amber,2.7f);
        }
        draw(buttons,p.powered?gain:.3f);buttons.clear();
        Canvas overlay{out,{0,0,.25f},-.0004f,.0004f};
        if(player.panelPointer){overlay.rect(0,0,10,1,ink);overlay.rect(0,0,1,10,ink);}
        if(c->hud && p.powered && seat==0)for(auto& d:c->screens)if(d.page==Interior::flight){
            if(v.function(d.sensor)>0 && v.function(d.slot)>0){
                auto t=FlightReadings::read(v,w,d.metric);
                overlay.number(-144,60,t.speed);overlay.number(110,60,t.clearance);
            }
            break;
        }
    }
    std::vector<Vertex> buttons;
};
}
