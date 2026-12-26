// The LAN client keeps one rotating credential per endpoint and mission in
// the OS user's profile. Authority keys live only in memory, outside snapshots.
#pragma once
#include "../../game/characters/control.hpp"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
#else
#include <sys/random.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace top::range::lan {
inline std::int64_t monotonicMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline ReturnKey freshKey() {
    ReturnKey key{};
#ifdef _WIN32
    bool ok=BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(key.data()),sizeof(key),
                            BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0;
#else
    bool ok=getrandom(key.data(),sizeof(key),0)==sizeof(key);
#endif
    if(!ok || key==ReturnKey{}) throw std::runtime_error("Cannot issue return credential");
    return key;
}
class ReturnProfile {
    std::filesystem::path file;
public:
    ReturnKey open(std::string endpoint,unsigned version) {
#ifdef _WIN32
        auto root=std::getenv("LOCALAPPDATA");
#else
        auto root=std::getenv("HOME");
#endif
        if(!root || !*root) throw std::runtime_error("User profile unavailable");
        for(char& c:endpoint) if(c==':') c='_';
        if(endpoint.find_first_not_of("0123456789abcdefABCDEF._[]")!=std::string::npos)
            throw std::runtime_error("Expected numeric LAN endpoint");
        auto folder=std::filesystem::path(root)/".open-project"/"lan";
        std::filesystem::create_directories(folder);
        file=folder/(endpoint+"-"+std::to_string(version)+".key");
        ReturnKey key{};
        if(!std::ifstream(file,std::ios::binary).read(reinterpret_cast<char*>(key.data()),sizeof(key))) return {};
        return key;
    }
    void save(const ReturnKey& key) const {
#ifdef _WIN32
        if(std::ofstream(file,std::ios::binary|std::ios::trunc).write(
             reinterpret_cast<const char*>(key.data()),sizeof(key)).flush()) return;
#else
        int fd=::open(file.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0600);
        if(fd>=0) {
            auto n=::write(fd,key.data(),sizeof(key));
            if(::close(fd)==0 && n==sizeof(key)) return;
        }
#endif
        throw std::runtime_error("Cannot store LAN return credential");
    }
};
}
