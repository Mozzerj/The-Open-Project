// The player and dedicated authority own disk access. Each opted-in mission
// gets one progress file per schema revision. Scripts only receive JSON data.
#pragma once
#include "mission_script.hpp"
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace top::range {
class MissionProgress {
    std::filesystem::path file;
    std::string written;
    double next{},interval{};
public:
    explicit MissionProgress(const MissionProgram* program,std::filesystem::path root="Saves") {
        if(!program || !program->version) return;
        // The public catalog has already validated the qualified identifier.
        file=root/("mission-"+program->name+"-v"+std::to_string(program->version)+".json");
        interval=program->saveSeconds;
        if(!std::filesystem::exists(file)) return;
        auto size=std::filesystem::file_size(file);
        if(!size || size>maxProgressBytes) throw std::runtime_error("Invalid progress size in "+file.string());
        written.resize(size);
        if(!std::ifstream(file,std::ios::binary).read(written.data(),std::streamsize(size)))
            throw std::runtime_error("Cannot read "+file.string());
    }
    const std::string& saved() const { return written; }
    void publish(const std::string& snapshot,double seconds,bool force=false) {
        if(file.empty() || snapshot.empty() || (!force && seconds<next)) return;
        next=seconds+interval;
        if(snapshot==written) return;
        if(snapshot.size()>maxProgressBytes) throw std::runtime_error("Mission progress too large");
        std::filesystem::create_directories(file.parent_path());
        auto temp=file;
        temp+=".tmp";
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        out<<snapshot;
        out.close();
        if(!out) throw std::runtime_error("Cannot save "+file.string());
        std::filesystem::rename(temp,file);
        written=snapshot;
    }
};
}
