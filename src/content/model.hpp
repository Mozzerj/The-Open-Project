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
// TOP2 and renderer bindings use the same explicit byte. Keep zero as
// repeat and trilinear minification with linear magnification for v1 art.
enum class Wrap : std::uint8_t { repeat,clamp,mirror };
enum class Filter : std::uint8_t { trilinear,nearest,linear,nearestMipNearest,linearMipNearest,nearestMipLinear };
struct Sampler {
    Wrap s{},t{};
    Filter min{};
    bool mag{}; // true selects nearest magnification
    constexpr std::uint8_t key() const {
        return std::uint8_t(unsigned(s)|(unsigned(t)<<2)|(unsigned(min)<<4)|(unsigned(mag)<<7));
    }
    static constexpr Sampler fromKey(unsigned k) {
        return {Wrap(k&3),Wrap((k>>2)&3),Filter((k>>4)&7),bool(k&128)};
    }
    constexpr bool valid() const {
        return s<=Wrap::mirror && t<=Wrap::mirror && min<=Filter::nearestMipLinear;
    }
    constexpr bool operator==(const Sampler&) const = default;
};
struct Material {
    std::string name;
    std::array<float,4> colour{1,1,1,1};
    float metallic{},roughness=1;
    std::array<Key,3> images{none,none,none};
    Sampler sampler{};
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
// Material partitions stay indexed. Outfit changes only switch their visibility.
enum Layer : unsigned { body=1,uniform=2,base=4,field=8,vest=16,pack=32,helmet=64,
                        glasses=128,radio=256,head=512,hands=1024,hidden=0 };
constexpr unsigned dressed=body|uniform|vest|pack|helmet|glasses|radio|head|hands;
// Material selectors are compiled once. Zero means the original surface is visible.
struct Look {
    std::array<Key,24> parts{};
    unsigned covered{};
    bool operator==(const Look&) const = default;
};
struct Section {
    unsigned slot{},region{};
    Key part{};
    bool substitute{};
    bool visible(const Look& look) const {
        return bool(region & look.covered)==substitute && (!part || look.parts[slot]==part);
    }
};
struct Instance {
    std::vector<Section> sections;
    Look defaults;
    std::vector<unsigned> layers;
    float build=1;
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
