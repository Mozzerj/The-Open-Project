// Creator starts one local session in the player. The public catalogue resolves
// presets and dependencies, then these checks prevent a bundled ID shadowing
// either the selected project or its disposable camera mission.
#pragma once
#include "../range/content.hpp"
#include "../range/free_camera.hpp"

namespace top::creator {
struct WorldPreview {
    std::filesystem::path root;
    std::string mission;

    std::unique_ptr<range::data::Library> open() const {
        using namespace content;
        check(root.is_absolute() && root.filename()!="Mods" && identifier(mission) && mission.ends_with(".explore"),
              "Expected an absolute Creator build folder and a qualified .explore mission");
        auto map=root/"Map",view=root/"View";
        check(manifests(root)==std::vector<fs::path>{map/"package.json",view/"package.json"},
              "Expected only Map and View packages in the Creator build");
        auto index=std::make_unique<range::data::Library>("assets/package.json",root,false,
                                                         std::set<std::string>{},std::string{},true);
        if(!index->listings.contains(mission) && !index->issues.empty())
            throw std::runtime_error(index->issues.front());
        const auto& c=index->catalog;
        const auto& m=c.lookup(mission,"mission");
        check(m.directory==view && index->listings.contains(mission),
              "Creator mission did not resolve to its View package: "+mission);
        check(m.get("network_slots").empty() && m.get("campaign_slots","false")=="false",
              "Creator requires a local preview without campaign slots");
        const auto& world=c.link(m,"world","world");
        check(world.directory==map && c.link(world,"survey","resource").directory==map,
              "Creator world and survey must resolve to the built Map package: "+world.id);
        return index;
    }

    // The normal mission has already placed the spawn on the final terrain.
    // Look steeply enough to keep that point in view at the default field of view.
    static void position(range::FreeCamera& camera,const range::World& world) {
        camera.active=true;
        camera.starting=false;
        camera.view.eye=0;
        camera.view.feet=world.start+range::Vec{0,80,0};
        camera.view.yaw=world.heading;
        camera.view.pitch=-1.18f;
    }
};
}
