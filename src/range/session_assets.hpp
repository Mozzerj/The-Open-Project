// carrier_model.hpp and gear_models.hpp use this file to hold the selected visual resources and starting object data.
// It uses physical_objects.hpp to represent movable boxes, hinges and their collision tests.
#pragma once
#include "bindings.hpp"
#include "broadleaf.hpp"
#include "volume_profile.hpp"
#include "../game/ai/senses.hpp"
#include "emission.hpp"
#include <filesystem>
#include <string>
#include <cstdint>
#include "structure.hpp"
#include "physical_objects.hpp"
#include <array>
#include <vector>

namespace top::range {
// A world and its streaming jobs pin the same immutable resource selection.
struct Track;
struct Climate;
// Cosmetic only. Physics continues to sample the surveyed water level.
enum class WaterMotion { legacy, weather, glass, calm, breeze, moderate, chop };
struct SessionAssets {
    ai::Plan perception;
    std::shared_ptr<const Track> track;
    std::vector<SessionAssets> fleet;
    std::string terrain="assets/terrain.rgb",trees="assets/trees/";
    // Keep native paths through both survey reads, including Unicode project folders.
    std::filesystem::path survey="assets/maps/meridia.map";
    std::string vehicle="assets/vehicles/btr80.mesh";
    // Keep the catalogue's compiled model alive for the rig and image table.
    std::shared_ptr<const model::Asset> vehicleAsset;
    VolumeProfile volume;
    float overcast=0;
    float landscapeRange=10000,landscapePixels=3,visibilityMetres=10000,stormVisibility=0;
    float upperHaze=0, fogHeight=55;
    int landscapeBudget=128;
    // Habitat keys index the survey mask. All distances use world metres.
    struct Habitat {
        float trees=1,scale=1,cover=1,rocks=1,wood=1,relief=.12f;
        float infill=0,secondaryScale=.72f,groveMetres=43,openings=0;
        float microRelief=0,clumps=1,channel=0,edgeGrowth=0,shade=0;
        bool exclusion=false;
        float stones=1,shrubs=0,saplings=0,litter=0,reeds=0,hummock=0,spacing=6,cluster=0;
        std::array<float,4> mix{};
        float tuftScale=1;
    };
    std::array<Habitat,26> habitats{};
    bool regional=false,layered=false;
    Vec wetLook{.22f,.16f,0};
    float rutDetail=0,stoneSize=1,leafWidth=1,grassSway=1,grainStrength=0;
    float waterAbsorption=1,waterReflection=0,foam=0,ripple=1;
    WaterMotion waterMotion=WaterMotion::legacy;
    float waveScale=1,waveHeight=.06f; // amplitude multiplier, vertical limit in metres
    float clearing=2,coverRange=115,rockRange=300;
    float detailRange=22,recoveryHours=24;
    Vec reliefDepth{.018f,.033f,.012f}; // loose mineral, mud, snow
    Broadleaf broadleaf=Broadleaf::bare;
    float canopyRange=400,canopyGroup=16;
    float density=.72f,scale=1,channel=68;
    int snowflakes=0;
    int walkable=-1;
    unsigned seed=417;
    Objects objects;
    std::array<float,4> heights{15,18,12,8},radius{.18f,.18f,.18f,.18f},threshold{.48f,.85f,.97f,1};
    std::array<float,8> levels{1,1,1,1,1,1,1,1};
    EmitterSet emitters;
    std::array<int,4> particles{48,44,72,26};
    std::array<std::string,11> labels{"Helmet","Goggles","Radio","Compass","Uniform","Vest","Backpack","Legs","Gloves","Boots","Mask"};
    std::array<unsigned,8> palette{0xf3f4ee,0xced1ca,0xe5e8d9,0xa6aaa6,0x101518,0x121718,0x384044,0x49564e};
    Vec wind{.94f,0,.21f};
    bool flareShadows=true,exactAmmo=false;
    float exposure=1,rolloff=.035f,absorption=.012f,sizeScale=1,opacityScale=1;
    float roadStart=-166,bend=5.6f,secondary=2.1f,extension=3,ditch=.41f,rut=.085f,streamWidth=24;
    float minScale=.68f,maxScale=1.25f,youngScale=.38f;
    unsigned youngEvery=11;
    bool packaged=false,forestry=true;
    std::uint64_t surveyRevision{};
    Structure targets,obstacles;
    // Flat worlds use an optional local bank on the same 2 m lattice as Terrain.
    struct Floor {
        float extent=114,minor{},major{},height{};
        int x{},z{},width{},run{},top{};
        float elevation(int i,int j) const {
            if(!height) return 0;
            float side=saturate((width/2-std::abs(i-x))*.5f);
            return height*side*saturate(1.f-float(std::abs(j-z)-top/2)/run);
        }
    } floor;
    std::array<std::string,4> panels{"upper","step","hatch","visor"};
    std::vector<std::string> seats;
    std::vector<std::string> wheels;
    bool wheeledRig=false;
    Vec turret{0,1.18f,.78f};
    struct Block { float x,y,z,w,h,d; unsigned colour; };
    std::vector<Block> blocks;
    std::vector<model::Instance> models;
    model::Instance wearer;
    struct Wearable { unsigned part{},covers{}; model::Key material=model::none,underHair=0; unsigned tint=0x555c46; };
    std::vector<Wearable> apparel;
    std::vector<model::Look> identities;
    struct JointMap {
        struct Link {unsigned role;};
        // Most assets already use character space. Only retain non-identity corrections.
        struct Correction {unsigned joint; model::Matrix bind;};
        std::vector<Correction> corrections;
        std::array<Vec,15> anchors{};
        std::vector<Link> joints;
        struct Finger {unsigned joint;float cosine,sine,x,y;};
        std::vector<Finger> fingers;
        float palm{};
    } skeleton;
    // Shared only by calendar missions that opt out of simulated weather.
    std::shared_ptr<const Climate> skyOnly;
};
inline const SessionAssets& assets() {
    static const SessionAssets fixture{};
    return installed ? *installed->assets : fixture;
}
}
