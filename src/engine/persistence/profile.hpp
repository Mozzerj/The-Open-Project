// Content resolves these campaign options once. Session owners decide when
// to capture a tick. The package lock identifies the immutable base world.
#pragma once
#include <string>
namespace top {
struct CampaignProfile {
    std::string slot,lock;
    int seconds=300;
    bool offlineEnvironment{},runEmpty{};
    bool enabled() const {return !slot.empty();}
};
}
