// Local and dedicated hosts capture a committed tick before the next step.
// Only immutable byte buffers cross to the bounded background writer.
#pragma once
#include "profile.hpp"
#include "storage.hpp"
namespace top::range {
class Campaign {
    CampaignProfile profile;
    std::unique_ptr<CampaignStore> store;
    // One encoder per authority. The future joins before the cache is
    // destroyed. Reuse unchanged tile bytes only after the last job joins.
    std::map<int,std::vector<std::uint8_t>> terrain;
    unsigned revision{},epoch{};
    std::uint64_t resets{};
    bool captured{};
    std::future<void> writer;
    std::int64_t next{};
    static std::int64_t now() {
        return std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }
    static disk::path folder(const disk::path& root,const std::string& mission,const std::string& slot) {
        auto valid=[](const std::string& key){
            return !key.empty() && key.front()!='.' && key.back()!='.' && key.find("..")==key.npos &&
                key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-.")==key.npos;
        };
        requireSave(valid(mission) && valid(slot),"Invalid save path");
        return root/("mission-"+mission)/("slot-"+slot);
    }
public:
    explicit Campaign(CampaignProfile p,const std::string& mission,const disk::path& root="Saves/Campaigns")
        :profile(std::move(p)) {
        if(profile.enabled()) store=std::make_unique<CampaignStore>(folder(root,mission,profile.slot));
    }
    bool enabled() const {return bool(store);}
    void finish() {if(writer.valid()) writer.get();}
    std::int64_t resume(RangeState& state,const World& world) {
        if(!store) return 0;
        finish();
        captured=false;
        auto image=store->read(profile.lock);
        next=image.tick+100LL*profile.seconds;
        if(!image.serial) return 0;
        requireSave(state.soil.restore(image.terrain),"Incompatible campaign terrain");
        StateArchive{image.actors,true}.state(state,world);
        state.soil.environmentTicks=image.offset;
        if(profile.offlineEnvironment && state.soil.weather.layout) {
            auto elapsed=std::max<std::int64_t>(0,now()-image.stamp);
            requireSave(elapsed<366LL*86400*10,"Environmental catch-up exceeds ten years. Review the host clock");
            state.soil.environmentTicks+=elapsed*100;
            state.soil.advanceWeather(state.contacts.tick);
            state.soil.publish();
        }
        std::cout<<(store->recovered?"Recovered":"Resumed")<<" campaign "<<profile.slot
                 <<" at "<<image.tick*.01<<" seconds"<<std::endl;
        return image.tick;
    }
    // A fork starts from a validated, loaded world. Re-encode into a fresh
    // directory so no mutable state or cleanup dependency crosses campaigns.
    void fork(const std::string& mission,const std::string& slot,RangeState& s,const World& w,
              std::int64_t tick,const disk::path& root="Saves/Campaigns") {
        finish();
        requireSave(store && store->serial,"Save the campaign before duplicating it");
        auto p=profile;
        p.slot=slot;
        requireSave(!disk::exists(folder(root,mission,slot)),"Campaign destination exists");
        Campaign copy(p,mission,root);
        copy.publish(s,w,tick,true);
        copy.finish();
        requireSave(copy.store->read(p.lock).serial==1,"Campaign copy failed validation");
    }
    void publish(RangeState& s,const World& w,std::int64_t tick,bool manual=false) {
        if(!store) return;
        if(writer.valid()) {
            if(!manual && writer.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
            finish();
        }
        if(!manual && tick<next) return;
        CampaignImage image;
        image.stamp=now();
        image.tick=tick;
        image.offset=s.soil.environmentTicks;
        StateArchive{image.actors,false}.state(s,w);
        auto& soil=s.soil;
        image.terrain=soil.saveHeader();
        if(!captured || revision>soil.revision || epoch!=soil.restoreEpoch || resets!=s.contacts.epoch()) {
            terrain.clear();
            for(auto& [k,t]:soil.tiles) soil.saveTile(terrain[k],k,t);
        } else if(revision!=soil.revision) {
            for(auto& [k,dirty]:soil.changed) if(dirty.revision>revision) {
                auto t=soil.tiles.find(k);
                if(t==soil.tiles.end()) terrain.erase(k);
                else {
                    auto& bytes=terrain[k];
                    bytes.clear();
                    soil.saveTile(bytes,k,t->second);
                }
            }
        }
        epoch=soil.restoreEpoch;
        resets=s.contacts.epoch();
        captured=true;
        revision=soil.revision;
        writer=std::async(std::launch::async,[this,image=std::move(image)]() mutable {
            size_t size=image.terrain.size()+4;
            for(auto& tile:terrain) size+=tile.second.size();
            image.terrain.reserve(size);
            // Align page breaks to stable tile groups. Removing one sample
            // should not shift all later pages. Batch sparse groups together.
            int group=-1;
            size_t start=0;
            for(auto& [key,bytes]:terrain) {
                if((group!=key/32 || bytes.size()>=16384) && image.terrain.size()-start>=16384) {
                    start=image.terrain.size();
                    image.boundaries.push_back(start);
                }
                group=key/32;
                image.terrain.insert(image.terrain.end(),bytes.begin(),bytes.end());
            }
            image.terrain.insert(image.terrain.end(),4,0xff);
            store->write(image,profile.lock);
        });
        next=tick+100LL*profile.seconds;
    }
};
}
