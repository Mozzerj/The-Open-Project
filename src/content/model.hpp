// Package preparation creates immutable indexed models. Renderers borrow the
// same data, while simulation uses separately approved shapes and anchors.
#pragma once
#include "../range/math.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace top::model {
using range::Vec;
using Matrix=std::array<float,16>;
using Key=std::uint32_t;
constexpr Key none=~Key{};
struct Node {
    std::string name;
    Key parent=none,skin=none;
    Matrix local{},world{};
    bool visible{};
};
struct Material {
    std::string name;
    std::array<float,4> colour{1,1,1,1};
    float metallic{},roughness=1;
    std::array<Key,3> images{none,none,none};
};
struct Vertex {
    Vec position{},normal{};
    std::array<float,2> uv{};
    std::array<float,4> tangent{};
};
struct Influence {
    std::array<std::uint16_t,4> joint{},weight{};
};
struct Primitive {
    Key node{},material{};
    std::vector<Vertex> vertices;
    std::vector<Influence> influences;
    std::vector<Key> indices;
};
struct Skin { std::vector<Key> joints; std::vector<Matrix> inverseBind; };
struct Channel {
    Key node{},path{},interpolation{};
    std::vector<float> times,values;
};
struct Clip { std::string name; std::vector<Channel> channels; };
struct Asset {
    std::vector<Node> nodes;
    std::vector<Material> materials;
    std::vector<std::vector<unsigned char>> images;
    std::vector<Skin> skins;
    std::vector<Clip> clips;
    std::array<std::vector<Primitive>,6> levels; // close through distant, then shadow
    Vec low{},high{};
};
struct Recipe {
    std::array<std::filesystem::path,6> files;
    bool automatic=true;
    float error=.02f;
};
struct Result {
    std::shared_ptr<const Asset> asset;
    std::filesystem::path path;
    bool reused{};
};
Result compile(const Recipe&,const std::filesystem::path& cache);
Asset load(const std::filesystem::path&);
// A visual binding carries no hit boxes or simulation authority.
struct Playback {
    Key clip=none,overlay=none,mask=none;
    float speed=1,weight=1,phase=0;
    std::vector<std::pair<std::string,Key>> roles;
};
struct Instance {
    Playback motion;
    std::shared_ptr<const Asset> asset;
    Vec at{};
    float scale=1,yaw{};
};
inline Vec point(const Matrix& m,Vec v) {
    return {m[0]*v.x+m[4]*v.y+m[8]*v.z+m[12],m[1]*v.x+m[5]*v.y+m[9]*v.z+m[13],
            m[2]*v.x+m[6]*v.y+m[10]*v.z+m[14]};
}
}
