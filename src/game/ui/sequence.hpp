// Menu and creator playback sample the same package keys by time. No event
// queues accumulate across loops, and no script runs in the frame loop.
#pragma once
#include "../../range/content.hpp"

namespace top::range::backdrop {
struct Clock {
    double elapsed{};
    float advance(double dt,bool active,float period) {
        if(active) elapsed=std::fmod(elapsed+std::max(0.,dt),double(period));
        return float(elapsed);
    }
};
struct Key {
    float time{};
    Vec position{};
    float yaw{},pitch{};
};
struct Path {
    std::vector<Key> keys;
    void load(const std::string& text,float duration,bool scalar=false,bool control=false) {
        std::istringstream input(text);
        while((input>>std::ws).peek()!=EOF) {
            Key k;
            auto read=[&](float& v,float bound){
                content::check(bool(input>>v) && std::isfinite(v) && std::abs(v)<=bound,"Invalid scene key");
            };
            read(k.time,duration);
            read(k.position.x,scalar?1:256);
            if(control) {
                read(k.position.y,1); read(k.position.z,1);
                content::check(k.position.z>=0 && (k.position.x>=0 || k.position.x==-1) &&
                               (keys.empty() || std::round(k.time*100)>std::round(keys.back().time*100)),
                               "Invalid drive input or duplicate tick");
            } else if(!scalar) {
                read(k.position.y,100);
                read(k.position.z,256);
                read(k.yaw,100); read(k.pitch,1.55f);
            }
            content::check(keys.size()<64 && (keys.empty()?k.time==0:k.time>keys.back().time),
                           "Scene keys must start at zero and increase");
            keys.push_back(k);
        }
        content::check(!keys.empty(),"Empty scene track");
    }
    Key at(float t) const {
        if(keys.empty()) return {};
        auto b=std::upper_bound(keys.begin(),keys.end(),t,[](float time,const Key& k){return time<k.time;});
        if(b==keys.begin()) return keys.front();
        auto a=b-1;
        if(b==keys.end()) return *a;
        float f=(t-a->time)/(b->time-a->time);
        return {t,infantry::blend(a->position,b->position,f),std::lerp(a->yaw,b->yaw,f),std::lerp(a->pitch,b->pitch,f)};
    }
    float value(float t,float fallback) const {return keys.empty()?fallback:saturate(at(t).position.x);}
};
struct Sequence {
    Path camera,vehicle,person,light,motor,wind,drive,lamps;
    Sequence(content::Fields tracks,const std::string& script,float duration) {
        if(!script.empty()) {
            auto size=std::filesystem::file_size(script);
            content::check(size<=65536,"Scene script exceeds 64 KiB");
            std::string source(size,' ');
            content::check(bool(std::ifstream(script,std::ios::binary).read(source.data(),size)),"Cannot read scene script");
            auto result=sceneTracks(source);
            content::Reader reader{result};
            reader.object([&](auto key){tracks[key]=reader.quoted();});
            content::check(!reader.peek(),"Trailing scene script data");
        }
        for(auto& [name,text]:tracks) {
            if(name=="camera") camera.load(text,duration);
            else if(name=="vehicle") vehicle.load(text,duration);
            else if(name=="drive") drive.load(text,std::min(duration,60.f),true,true);
            else if(name=="person") person.load(text,duration);
            else if(name=="light") light.load(text,duration,true);
            else if(name=="lamps") lamps.load(text,duration,true);
            else if(name=="motor") motor.load(text,duration,true);
            else if(name=="wind") wind.load(text,duration,true);
            else throw std::runtime_error("Unknown scene track "+name);
        }
        content::check(drive.keys.empty() || (drive.keys.size()>1 && vehicle.keys.size()==1),
                       "Drive requires one vehicle spawn and at least two input keys");
        content::check(!camera.keys.empty(),"Missing camera track");
    }
};
}
