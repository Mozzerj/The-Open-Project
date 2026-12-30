// Shell and desktop input share this package compiler and gesture recogniser.
// Only named commands cross into the simulation. Profile edits stay on the client.
#pragma once
#include "pilot_input.hpp"
#include <array>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <cstdint>
#include <stdexcept>
namespace top::range::bind {
enum class Op {forward,back,left,right,sprint,walk,combat,crouch,prone,lean_left,lean_right,stance_up,stance_down,fine_left,fine_right,stance_next,stance_prev,look,jump,ready,aim,focus,fire,reload,quick_reload,mode,safety,cycle,inspect_mag,inspect_chamber,zero_up,zero_down,zoom_in,zoom_out,backup,attachment,deploy,primary,sidearm,finder,inventory,interact,next,previous,release,select,cancel,single,scroll_up,scroll_down,gear,diff,pressure,camera,fly,rise,descend,faster,slower,review,pip,mute,cursor,stats,drill,freeze,actors,injure,reset,preview,save,perception,scoreboard,give_up,collective_up,collective_down,pedal_left,pedal_right,engine,auto_pedal,stability,hover,set_trim,force_trim,clear_trim,centre_view,view_left,view_right,view_up,view_down,panel_cursor,panel_click,panel_bus,panel_light,panel_up,panel_down,map_in,map_out,map_orientation,panel_ack,count};
inline constexpr const char* names[]={"forward","back","left","right","sprint","walk","combat","crouch","prone","lean_left","lean_right","stance_up","stance_down","fine_left","fine_right","stance_next","stance_prev","look","jump","ready","aim","focus","fire","reload","quick_reload","mode","safety","cycle","inspect_mag","inspect_chamber","zero_up","zero_down","zoom_in","zoom_out","backup","attachment","deploy","primary","sidearm","finder","inventory","interact","next","previous","release","select","cancel","single","scroll_up","scroll_down","gear","diff","pressure","camera","fly","rise","descend","faster","slower","review","pip","mute","cursor","stats","drill","freeze","actors","injure","reset","preview","save","perception","scoreboard","give_up","collective_up","collective_down","pedal_left","pedal_right","engine","auto_pedal","stability","hover","set_trim","force_trim","clear_trim","centre_view","view_left","view_right","view_up","view_down","panel_cursor","panel_click","panel_bus","panel_light","panel_up","panel_down","map_in","map_out","map_orientation","panel_ack"};
enum Gesture {press,hold,toggle,tap,twice,delayed};
inline constexpr const char* gestures[]={"press","hold","toggle","tap","double","long"};
inline constexpr int wheelUp=256,wheelDown=257,numEnter=258;
inline const std::map<int,std::string> labels={{1,"LMB"},{2,"RMB"},{4,"MMB"},{5,"Mouse4"},{6,"Mouse5"},{9,"Tab"},{16,"Shift"},{17,"Ctrl"},{18,"Alt"},{32,"Space"},{36,"Home"},{37,"Left"},{38,"Up"},{39,"Right"},{40,"Down"},{33,"PgUp"},{34,"PgDn"},{107,"Add"},{109,"Subtract"},{256,"WheelUp"},{257,"WheelDown"},{numEnter,"NumEnter"}};
inline std::string label(int key) {
    if(!key) return "-";
    if(labels.contains(key)) return labels.at(key);
    if(key>=112 && key<=123) return "F"+std::to_string(key-111);
    if((key>=48 && key<=57)||(key>=65 && key<=90)) return std::string(1,char(key));
    return "Key"+std::to_string(key);
}
inline int code(const std::string& text) {
    for(int i=1;i<=numEnter;i++) if(label(i)==text) return i;
    throw std::runtime_error("Unknown key "+text);
}
struct Key {
    int vk{},mod{},how{};
    bool operator==(const Key&) const=default;
    std::string text() const {return (mod ? label(mod)+"+" : "")+label(vk);}
    bool valid() const {return vk>=0 && vk<=numEnter && vk!=27 && mod>=0 && mod<256 && how>=0 && how<=delayed;}
};
struct Action {
    std::string id,title;
    Op op;
    int contexts;
    Key original,keys[2];
    bool on{};
};
struct Profile {
    std::vector<Action> rows;
    std::vector<Channel> channelsById;
    PilotSettings pilot;
    unsigned revision=0;
    std::map<std::string,std::array<Key,2>> saved;
    int delay=280;
    struct Button {bool down{},used{};uint64_t start{},last{};int modifier{},context{};};
    std::array<Button,numEnter+1> buttons{};
    int context=1;
    void clear() {buttons={};for(auto& a:rows)a.on=false;}
    template<class Catalog> void load(const Catalog& c,std::vector<std::string>* issues=nullptr) {
        rows.clear();clear();delay=280;saved.clear();pilot={};channelsById.clear();++revision;
        for(auto& [id,r]:c.records) if(r.get("kind")=="controls") {
            auto before=rows.size(),axes=channelsById.size();
            try {append(id,r);}
            catch(const std::exception& e) {
                if(!issues) throw;
                rows.resize(before);
                channelsById.resize(axes);
                issues->push_back(e.what());
            }
        }
    }
    template<class Record> void append(const std::string& id,const Record& r) {
        for(auto& [field,value]:r.values) if(field.starts_with("axis.")){
            auto it=std::find(std::begin(channels),std::end(channels),value);
            if(it==std::end(channels) || field.size()==5)throw std::runtime_error(id+" invalid "+field);
            channelsById.push_back({id+"."+field,Axis(it-channels)});
        }
        for(auto& [field,value]:r.values) if(field.starts_with("bind.")) {
            std::istringstream in(value);
            std::string command,key,gesture,extra;
            int mask{};
            if(!(in>>command>>key>>gesture>>mask) || mask<=0 || mask>63 || in>>extra)
                throw std::runtime_error(id+" invalid "+field);
            auto op=std::find(std::begin(names),std::end(names),command);
            auto g=std::find(std::begin(gestures),std::end(gestures),gesture);
            if(op==std::end(names)||g==std::end(gestures)) throw std::runtime_error(id+" unknown action or gesture "+field);
            auto split=key.find('+');
            Key k{code(key.substr(split+1)),split==key.npos?0:code(key.substr(0,split)),int(g-gestures)};
            if(!k.valid()) throw std::runtime_error(id+" invalid binding");
            rows.push_back({id+"."+field.substr(5),field.substr(5),Op(op-names),mask,k,{k,{}}});
        }
    }
    void read(const std::string& path="controls.ini") {
        std::ifstream stream(path);
        int ms;std::string id;Key a,b;
        if(!(stream>>ms)) return;
        delay=std::clamp(ms,150,500);
        saved.clear();
        ++revision;
        bool legacyFlight=true;
        while(stream>>id){
            if(id=="@flight1"){legacyFlight=false;pilot.read(stream);break;}
            if(!(stream>>a.vk>>a.mod>>a.how>>b.vk>>b.mod>>b.how))break;
            if(a.valid() && b.valid()) saved[id]={a,b};
        }
        // A pre-scoreboard profile saved every default. Migrate only the
        // unchanged cursor binding so a held scoreboard keeps mouse capture.
        bool legacy=std::none_of(rows.begin(),rows.end(),[&](auto& row){
            return row.op==Op::scoreboard && saved.contains(row.id);
        });
        for(auto& row:rows) {
            auto it=saved.find(row.id);
            row.keys[0]=it==saved.end()?row.original:it->second[0];
            row.keys[1]=it==saved.end()?Key{}:it->second[1];
            // Old profiles stored all defaults. Only migrate the untouched SAR01 keys.
            if(legacyFlight && !row.keys[1].vk &&
               ((row.id=="core.controls.collective_up" && row.keys[0]==Key{'R',0,hold}) ||
                (row.id=="core.controls.collective_down" && row.keys[0]==Key{'F',0,hold})))
                row.keys[0]=row.original;
            if(legacy && row.op==Op::cursor && row.keys[0]==Key{9,0,press} && !row.keys[1].vk &&
               std::any_of(rows.begin(),rows.end(),[](auto& r){return r.op==Op::scoreboard && r.original.vk==9;}))
                row.keys[0]=row.original;
        }
        // A newly shipped action must never shadow a saved player binding.
        for(auto& row:rows)if(!saved.contains(row.id) && conflicts(row,row.keys[0]))row.keys[0]={};
        clear();
    }
    void save(const std::string& path="controls.ini") {
        for(auto& a:rows) saved[a.id]={a.keys[0],a.keys[1]};
        std::ofstream f(path);f<<delay<<'\n';
        for(auto& [id,pair]:saved) {
            f<<id;
            for(auto k:pair) f<<" "<<k.vk<<" "<<k.mod<<" "<<k.how;
            f<<'\n';
        }
        pilot.write(f);++revision;
        if(!f.flush()) throw std::runtime_error("Cannot save "+path);
    }
    bool conflicts(const Action& a,Key k) const {
        if(!k.vk)return false;
        if(a.keys[0].vk==a.keys[1].vk && a.keys[0].mod==a.keys[1].mod)return true;
        for(auto& b:rows) if(&a!=&b && (a.contexts&b.contexts)) for(auto& other:b.keys)
            if( k.vk==other.vk && k.mod==other.mod && !(k.how==tap && other.how==delayed) &&
                !(other.how==tap && k.how==delayed))return true;
        return false;
    }
    std::string prompt(Op cmd) const {
        for(auto& a:rows)if(a.op==cmd)return (a.keys[0].vk?a.keys[0]:a.keys[1]).text();
        return "-";
    }
    // Chords win before single-key matches. Ignore repeat messages and complete double taps on release.
    template<class Send> void event(int vk,bool down,uint64_t now,Send send) {
        if(vk<=0 || vk>numEnter)return;
        auto& b=buttons[vk];
        if(b.down==down)return;
        b.down=down;
        if(down) {
            b.start=now;b.used=false;b.modifier=0;b.context=context;
            if((context&16) && std::any_of(rows.begin(),rows.end(),[&](auto& a){
                return (a.contexts&16) && (a.keys[0].vk==vk || a.keys[1].vk==vk);})) b.context=16;
            for(auto& a:rows) if(a.contexts&b.context) for(auto k:a.keys)
                if(vk==k.vk && k.mod && buttons[k.mod].down)b.modifier=k.mod;
            for(int m:{16,17,18}) if(m!=vk && buttons[m].down){buttons[m].used=true;buttons[m].last=0;}
            if(b.modifier) {buttons[b.modifier].used=true;buttons[b.modifier].last=0;}
        }
        bool shortTap=!down && !b.used && now-b.start<=unsigned(delay);
        bool second=shortTap && b.last && b.start-b.last<=unsigned(delay);
        for(auto& a:rows) if(a.contexts&b.context) for(auto k:a.keys) if(k.vk==vk && k.mod==b.modifier) {
            if(k.how==hold) send(a.op,down);
            if(k.how==press && down) send(a.op,true);
            if(k.how==toggle && down) {
                if(!a.on && (a.op==Op::prone || a.op==Op::crouch))
                    for(auto& other:rows) if(other.on && other.op!=a.op &&
                        (other.op==Op::prone || other.op==Op::crouch))send(other.op,other.on=false);
                send(a.op,a.on=!a.on);
            }
            if(k.how==tap && shortTap) send(a.op,true);
            if(k.how==twice && second) send(a.op,true);
            if(k.how==delayed && !down && a.on) send(a.op,a.on=false);
        }
        if(!down)b.last=shortTap && !second?now:0;
    }
    template<class Send> void poll(uint64_t now,Send send) {
        for(auto& a:rows) for(auto k:a.keys) if(k.how==delayed && k.vk) {
            auto& b=buttons[k.vk];
            if(!a.on && b.down && !b.used && k.mod==b.modifier && (a.contexts&b.context) && now-b.start>unsigned(delay))
                send(a.op,a.on=true);
        }
    }
};
inline Profile profile;
}
