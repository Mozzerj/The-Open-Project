// The normal regression runner exercises source, cached and published
// models with the same public compiler as the package loader.
#include "../src/content/model.hpp"
#include "../src/content/pose.hpp"
#include "../src/range/rigid_asset.hpp"
#include <chrono>
#include <iostream>
#include <fstream>
#include <cassert>
using namespace top::model;
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
template<class F> void reject(F f) {
    try {f();} catch(const std::exception&){return;}
    throw std::runtime_error("Accepted invalid model");
}
template<class T> void append(std::string& s,T v){s.append(reinterpret_cast<const char*>(&v),sizeof(v));}
void save(const fs::path& file,const std::string& bytes) {std::ofstream(file,std::ios::binary)<<bytes;}
int main(){
    auto dir=fs::temp_directory_path()/("top-model-"+std::to_string(Clock::now().time_since_epoch().count()));
    fs::create_directory(dir);
    struct Cleanup {fs::path p;~Cleanup(){fs::remove_all(p);}} cleanup{dir};
    Recipe r{};
    r.files[0]="docs/authoring/sandbox/scale.gltf";
    auto first=compile(r,dir);
    auto a=load(first.path);
    auto& cube=a.levels.front().at(0);
    assert(!first.reused && cube.indices.size()==36 && cube.vertices.size()==24);
    assert(a.low.y==0 && a.high.y==1 && a.materials.at(cube.material).name=="Ochre");
    assert(top::range::RigidAsset(first.path.string()).parts.at("body").size()==36);
    auto copy=compile(r,dir);
    assert(copy.reused && copy.path==first.path);
    save(copy.path,"TOP2");
    reject([&]{load(copy.path);});
    assert(!compile(r,dir).reused);
    r.automatic=false;r.files[2]=r.files[5]=r.files[0];
    auto custom=compile(r,dir);
    assert(custom.path!=first.path && custom.asset->levels[2].size()==1 && custom.asset->levels[5].size()==1);
    Recipe published{};published.files[0]=custom.path;
    assert(compile(published,dir).asset->levels[2][0].indices.size()==36);
    std::string bin;
    for(float f:{0,0,0,1,0,0,0,1,0}) append(bin,f);
    bin.append(12,'\0');
    for(int i=0;i<3;i++) append(bin,Key(255));
    for(float f:{0,1,0,0,0,0,1,0}) append(bin,f);
    assert(bin.size()==92);
    std::string doc=R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":92}],
    "bufferViews":[{"buffer":0,"byteLength":92}],
    "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
    {"bufferView":0,"byteOffset":36,"componentType":5121,"count":3,"type":"VEC4"},
    {"bufferView":0,"byteOffset":48,"componentType":5121,"normalized":true,"count":3,"type":"VEC4"},
    {"bufferView":0,"byteOffset":60,"componentType":5126,"count":2,"type":"SCALAR"},
    {"bufferView":0,"byteOffset":68,"componentType":5126,"count":2,"type":"VEC3"}],
    "nodes":[{"name":"root","translation":[2,0,0],"children":[1,2]},{"name":"socket"},{"mesh":0,"skin":0}],
    "skins":[{"joints":[1]}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"WEIGHTS_0":2}}]}],
    "animations":[{"name":"move","samplers":[{"input":3,"output":4}],"channels":[{"sampler":0,"target":{"node":1,"path":"translation"}}]}]})";
    while(doc.size()%4)doc+=' ';
    std::string glb;
    for(Key v:{0x46546c67u,2u,Key(28+doc.size()+bin.size()),Key(doc.size()),0x4e4f534au})append(glb,v);
    glb+=doc;append(glb,Key(bin.size()));append(glb,0x004e4942u);glb+=bin;
    r={};r.files[0]=dir/"rig.glb";
    save(r.files[0],glb);
    auto rig=load(compile(r,dir).path);
    assert(rig.nodes[1].parent==0 && rig.low.x==2 && rig.clips.at(0).channels.at(0).times[1]==1);
    assert(rig.skins.at(0).joints[0]==1 && rig.levels[0][0].influences[1].weight[0]==65535);
    glb.pop_back();save(r.files[0],glb);reject([&]{compile(r,dir);});
    r.files[0]=dir/"rig.gltf";
    doc.insert(doc.find("92}")+2,",\"uri\":\"rig.bin\"");
    save(r.files[0],doc);save(dir/"rig.bin",bin);
    auto prev=compile(r,dir);
    bin[2]=64;save(dir/"rig.bin",bin);
    assert(compile(r,dir).path!=prev.path);
    bin[36]=1;save(dir/"rig.bin",bin);
    reject([&]{compile(r,dir);});
    assert(load(prev.path).low.x==2);
    doc.insert(doc.find("rig.bin"),"../");save(r.files[0],doc);
    reject([&]{compile(r,dir);});
    // A planar patch with locked perimeter can shed internal vertices.
    std::string patch;
    for(int j=0;j<17;j++) for(int i=0;i<17;i++) {
        append(patch,float(i));append(patch,0.f);append(patch,float(j));
    }
    for(int j=0;j<16;j++) for(int i=0;i<16;i++) {
        int n=j*17+i;
        for(int k:{0,17,1,1,17,18}) append(patch,uint16_t(n+k));
    }
    save(dir/"patch.bin",patch);
    save(r.files[0],R"({"asset":{"version":"2.0"},"buffers":[{"uri":"patch.bin","byteLength":6540}],
        "bufferViews":[{"buffer":0,"byteLength":3468},{"buffer":0,"byteOffset":3468,"byteLength":3072}],
        "accessors":[{"bufferView":0,"componentType":5126,"count":289,"type":"VEC3"},
        {"bufferView":1,"componentType":5123,"count":1536,"type":"SCALAR"}],
        "nodes":[{"mesh":0}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}]})");
    auto reduced=compile(r,dir);
    assert(reduced.asset->levels[1].at(0).indices.size()<1536);
    auto size=fs::file_size(reduced.path);
    fs::remove(reduced.path);
    assert(fs::file_size(compile(r,dir).path)==size);
    Channel movement{0,1,0,{0,2},{0,0,0,2,0,0}};
    assert(sampleChannel(movement,1)[0]==1);
    movement.interpolation=1;
    assert(sampleChannel(movement,1)[0]==0 && sampleChannel(movement,2)[0]==2);
    movement.interpolation=2;
    movement.values={0,0,0, 0,0,0, 1,0,0, 0,0,0, 2,0,0, 0,0,0};
    assert(sampleChannel(movement,1)[0]==1.25f);
    assert(blend({0,0,0,1},{0,0,0,-1},.5f,true)[3]==1);
    Recipe soldier{};
    soldier.files[0]="docs/authoring/sandbox/woodland.glb";
    Instance preview{};
    preview.asset=compile(soldier,dir).asset;
    auto& body=*preview.asset;
    assert(body.clips.size()==2 && body.skins.size()==1 && body.levels[0].at(0).indices.size()/3<=10000);
    Palette bind(preview);
    assert(bind.evaluate(0) && !bind.evaluate(1));
    for(auto& row:bind.rows) for(int i=0;i<3;i++) for(int j=0;j<4;j++)
        assert(std::abs(row[i][j]-(i==j?1:0))<.00001f);
    preview.motion.clip=0;
    Palette base(preview);
    preview.motion.overlay=1;
    preview.motion.weight=.8f;
    preview.motion.mask=Key(std::find_if(body.nodes.begin(),body.nodes.end(),
                       [](auto& n){return n.name=="head";})-body.nodes.begin());
    Palette animated(preview);
    assert(base.evaluate(2) && animated.evaluate(2) && !animated.evaluate(2));
    assert(base.rows!=animated.rows && base.rows.front()==animated.rows.front());
    auto pose=animated.rows;
    assert(animated.evaluate(10) && animated.rows==pose);
    auto* data=animated.rows.data();
    auto start=Clock::now();
    for(int i=0;i<10000;++i) animated.evaluate(i*.01);
    assert(animated.rows.data()==data);
    std::cout<<"PASS standing pose, mask and clocks. Joints="<<animated.rows.size()
             <<" bytes="<<animated.rows.size()*sizeof(Rows)<<" mean_pose_us="
             <<std::chrono::duration<double,std::micro>(Clock::now()-start).count()/10000<<"\n";
    auto begin=Clock::now();
    for(int i=0;i<100;i++) assert(load(first.path).levels[0][0].vertices.size()==24);
    std::cout<<"PASS glTF GLB rig, LOD, cache, sidecars, invalid inputs, TOP2 cube bytes="<<fs::file_size(first.path)
             <<" mean_us="<<std::chrono::duration<double,std::micro>(Clock::now()-begin).count()/100<<"\n";
}
