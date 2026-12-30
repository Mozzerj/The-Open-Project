// Campaigns use two independent manifests and immutable pages in a local
// slot. One OS lease excludes concurrent hosts. Only the writer touches disk.
#pragma once
#include "state.hpp"
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <string_view>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/file.h>
#include <unistd.h>
#endif
namespace top::range {
namespace disk=std::filesystem;
class SlotLease {
#ifdef _WIN32
    HANDLE handle=INVALID_HANDLE_VALUE;
#else
    int handle=-1;
#endif
public:
    explicit SlotLease(const disk::path& dir) {
        disk::create_directories(dir);
        auto path=dir/"owner.lock";
#ifdef _WIN32
        handle=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        requireSave(handle!=INVALID_HANDLE_VALUE,"Campaign already open or unavailable");
#else
        handle=::open(path.c_str(),O_CREAT|O_RDWR|O_CLOEXEC,0600);
        if(handle<0 || flock(handle,LOCK_EX|LOCK_NB)) {
            if(handle>=0) close(handle);
            throw std::runtime_error("Campaign already open or unavailable");
        }
#endif
    }
    SlotLease(const SlotLease&)=delete;
    ~SlotLease() {
#ifdef _WIN32
        CloseHandle(handle);
#else
        close(handle);
#endif
    }
};
struct CampaignImage {
    std::uint64_t serial{};
    std::int64_t tick{},stamp{},offset{};
    Bytes actors,terrain;
    std::vector<size_t> boundaries;
};
struct CampaignStore {
    disk::path dir;
    SlotLease lease;
    explicit CampaignStore(disk::path path):dir(std::move(path)),lease(dir) {}
    static constexpr size_t pageSize=65536,maxBytes=512u<<20;
    // Detect accidental damage. Only locally owned saves may be opened.
    static std::uint64_t digest(std::span<const std::uint8_t> bytes) {
        std::uint64_t h=14695981039346656037ull;
        for(auto b:bytes) h=(h^b)*1099511628211ull;
        return h;
    }
    static Bytes load(const disk::path& path,size_t limit) {
        auto size=disk::file_size(path);
        requireSave(size && size<=limit,"Campaign record size invalid");
        Bytes data(size);
        std::ifstream in(path,std::ios::binary);
        requireSave(bool(in.read(reinterpret_cast<char*>(data.data()),std::streamsize(size))),"Campaign read failed");
        return data;
    }
    void put(const disk::path& path,std::span<const std::uint8_t> data) const {
        auto temp=dir/"pending";
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
        out.close();
        requireSave(bool(out),"Campaign write failed");
#ifdef _WIN32
        HANDLE file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        requireSave(file!=INVALID_HANDLE_VALUE,"Cannot sync campaign");
        bool flushed=FlushFileBuffers(file)!=0;
        CloseHandle(file);
        requireSave(flushed,"Campaign sync failed");
        requireSave(MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH),
                    "Cannot publish campaign");
#else
        int fd=::open(temp.c_str(),O_RDONLY);
        requireSave(fd>=0,"Cannot open campaign for sync");
        int error=fsync(fd);
        close(fd);
        requireSave(!error,"Campaign sync failed");
        disk::rename(temp,path);
#endif
    }
    void syncDir() const {
#ifndef _WIN32
        int fd=::open(dir.c_str(),O_RDONLY|O_DIRECTORY);
        requireSave(fd>=0,"Cannot open campaign folder");
        int error=fsync(fd);
        close(fd);
        requireSave(!error,"Cannot sync campaign folder");
#endif
    }
    using Pages=std::set<std::string>;
    void transfer(StateArchive& a,Bytes& data,Pages& keep,std::span<const size_t> cuts={}) const {
        auto size=data.size();
        a.field(size);
        requireSave(size>0 && size<=maxBytes,"Campaign section exceeds v1 storage budget");
        if(a.reading) data.resize(size);
        for(size_t start=0;start<size;) {
            while(!cuts.empty() && cuts.front()<=start) cuts=cuts.subspan(1);
            auto end=cuts.empty()?size:cuts.front();
            auto length=std::uint32_t(std::min(pageSize,end-start));
            a.field(length);
            requireSave(length && length<=pageSize && length<=size-start,"Invalid campaign page length");
            auto page=std::span(data).subspan(start,length);
            start+=length;
            auto hash=a.reading?0ull:digest(page);
            a.field(hash);
            auto name="page-"+std::to_string(hash);
            auto path=dir/name;
            keep.insert(name);
            Bytes copy;
            if(disk::exists(path) && disk::file_size(path)==page.size()) copy=load(path,pageSize);
            if(!a.reading && (copy.empty() || digest(copy)!=hash)) {
                put(path,page);
                copy=load(path,pageSize);
            }
            requireSave(copy.size()==page.size() && digest(copy)==hash,"Damaged campaign page");
            if(a.reading) std::copy(copy.begin(),copy.end(),page.begin());
            else requireSave(std::equal(copy.begin(),copy.end(),page.begin()),"Page collision");
        }
    }
    disk::path manifest(int i) const {return dir/(i?"odd.save":"even.save");}
    Pages previous;
    std::uint64_t serial{};
    bool recovered{};
    // Only explain a failed exact comparison. No fields can be ignored or
    // upgraded here, even if an older generation would match.
    static std::string mismatch(std::string_view saved,std::string_view current) {
        if(saved.starts_with("M08.3/")) return "M08.3 save is incompatible. Choose a fresh slot";
        auto take=[](std::string_view& text) {
            auto part=text.substr(0,text.find('/'));
            text.remove_prefix(std::min(text.size(),part.size()+1));
            return part;
        };
        auto before=saved,after=current;
        for(auto reason:{"save format changed","mission changed","map changed","map revision changed","host/solo mode changed"})
            if(take(before)!=take(after)) return reason;
        auto package=[](std::string_view token) {
            auto end=token.find('@');
            return end==token.npos ? std::string{} : std::string(token.substr(0,end));
        };
        while(!before.empty() || !after.empty()) {
            auto a=take(before),b=take(after);
            if(a==b) continue;
            auto oldId=package(a),newId=package(b);
            if(oldId==newId) return oldId.empty() ? "mission script changed" : "required package "+oldId+" changed";
            if(!oldId.empty() && current.find("/"+oldId+"@")==current.npos) return "dropped dependency "+oldId;
            if(!newId.empty() && saved.find("/"+newId+"@")==saved.npos) return "added dependency "+newId;
            return "package order changed";
        }
        return "save identity changed";
    }
    CampaignImage read(const std::string& lock) {
        CampaignImage best;
        std::string bestLock;
        bool existing=false;
        for(int i:{0,1}) {
            auto path=manifest(i);
            if(!disk::exists(path)) continue;
            existing=true;
            CampaignImage image;
            Pages pages;
            std::string original;
            try {
                auto data=load(path,1<<20);
                requireSave(data.size()>8);
                std::uint64_t expected{};
                std::memcpy(&expected,data.data()+data.size()-8,8);
                data.resize(data.size()-8);
                requireSave(digest(data)==expected);
                StateArchive a{data,true};
                a.same(0x31435054u);
                a.fields(original,image.serial,image.tick,image.stamp,image.offset);
                requireSave(image.serial && int(image.serial%2)==i && image.tick>=0 && image.offset>=0);
                transfer(a,image.actors,pages);
                transfer(a,image.terrain,pages);
                requireSave(a.pos==data.size());
            } catch(const std::runtime_error&) {
                recovered=true;
                continue;
            }
            if(image.serial>best.serial) {
                best=std::move(image);
                bestLock=std::move(original);
                previous=std::move(pages);
            }
        }
        requireSave(!existing || best.serial,"No valid campaign generation. Originals retained");
        if(best.serial && bestLock!=lock)
            throw std::runtime_error("Campaign requires matching mission content. "+mismatch(bestLock,lock)+". Originals retained");
        serial=best.serial;
        return best;
    }
    void write(CampaignImage& image,std::string lock) {
        Bytes data;
        StateArchive a{data,false};
        Pages keep;
        image.serial=serial+1;
        a.same(0x31435054u);
        a.fields(lock,image.serial,image.tick,image.stamp,image.offset);
        transfer(a,image.actors,keep);
        transfer(a,image.terrain,keep,image.boundaries);
        requireSave(data.size()+8<=1<<20,"Campaign manifest exceeds v1 budget");
        auto checksum=digest(data);
        a.field(checksum);
        syncDir();
        put(manifest(int(image.serial%2)),data);
        syncDir();
        serial=image.serial;
        for(auto& entry:disk::directory_iterator(dir)) {
            auto name=entry.path().filename().string();
            if(name.starts_with("page-") && name.find_first_not_of("0123456789",5)==name.npos &&
               !keep.contains(name) && !previous.contains(name)) disk::remove(entry.path());
        }
        previous=std::move(keep);
    }
};
}
