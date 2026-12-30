// assembly.hpp uses this file to resolve package dependencies, namespaces and preset inheritance.
// It uses filesystem paths for discovery and ordered tables for deterministic resolution.
#pragma once
#include "model.hpp"
#include <algorithm>
#include <cmath>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace top::content {
namespace fs=std::filesystem;
using Fields=std::map<std::string,std::string>;
inline void check(bool ok,const std::string& message) {
    if(!ok) throw std::runtime_error(message);
}
inline bool identifier(const std::string& s) {
    return !s.empty() && s.size()<=96 && s.front()!='.' && s.back()!='.' &&
        s.find("..")==s.npos && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-.")==s.npos;
}
inline double numeric(const std::string& s,const std::string& label,double lo,double hi) {
    double v{};
    auto end=s.data()+s.size();
    auto result=std::from_chars(s.data(),end,v);
    check(result.ec==std::errc{} && result.ptr==end && std::isfinite(v) && v>=lo && v<=hi,
          label+" out of range: "+s);
    return v;
}
// Schema 1 uses shallow JSON objects. Each record has scalar fields.
// Dotted names give components stable identities without positional arrays.
struct Reader {
    const std::string& source;
    size_t pos=0;
    char peek() {
        pos=source.find_first_not_of(" \r\n\t",pos);
        return pos==source.npos ? 0 : source[pos];
    }
    void take(char c) {
        check(peek()==c,"Expected "+std::string(1,c)+" at byte "+std::to_string(pos));
        ++pos;
    }
    std::string quoted() {
        take('"');
        std::string v;
        while(pos<source.size()) {
            char c=source[pos++];
            if(c=='"') return v;
            if(c=='\\') {
                c=source.at(pos++);
                check(c=='"' || c=='\\' || c=='/',"Use single-line UTF-8 text");
            }
            check(static_cast<unsigned char>(c)>=32 && v.size()<1024,"Invalid text");
            v+=c;
        }
        throw std::runtime_error("Unterminated text");
    }
    std::string scalar() {
        if(peek()=='"') return quoted();
        auto start=pos;
        pos=source.find_first_of(" \t\r\n,}",start);
        auto s=source.substr(start,pos-start);
        if(s!="true" && s!="false") {
            numeric(s,"number",-1.e12,1.e12);
            size_t i=s[0]=='-';
            check(s[i]>='0' && s[i]<='9' &&
                  !(s[i]=='0' && s.size()>i+1 && s[i+1]>='0' && s[i+1]<='9'),"Invalid number");
            auto dot=s.find('.');
            check(dot==s.npos || (dot+1<s.size() && s[dot+1]>='0' && s[dot+1]<='9'),"Invalid decimal");
        }
        return s;
    }
    template<class Fn> void object(Fn fn) {
        take('{');
        std::set<std::string> keys;
        if(peek()!='}') for(;;) {
            auto key=quoted();
            check(identifier(key) && keys.size()<4096 && keys.insert(key).second,"Invalid or duplicate key "+key);
            take(':'); fn(key);
            if(peek()=='}') break;
            take(',');
        }
        take('}');
    }
};
struct Record {
    std::string id;
    Fields values;
    fs::path directory;
    // Preserve the author of an inherited link. A child only needs a direct
    // dependency when it actually supplies the reference itself.
    Fields origins{};
    const std::string& source(const std::string& key) const {
        auto it=origins.find(key);
        return it==origins.end()?id:it->second;
    }
    std::string get(const std::string& key,std::string fallback={}) const {
        auto it=values.find(key);
        return it==values.end()?fallback:it->second;
    }
    std::string require(const std::string& key) const {
        auto v=get(key);
        check(!v.empty(),id+" needs "+key);
        return v;
    }
    double number(const std::string& key,double lo,double hi) const {
        return numeric(require(key),id+"."+key,lo,hi);
    }
    int integer(const std::string& key,int lo,int hi) const {
        auto v=number(key,lo,hi);
        check(std::floor(v)==v,id+" needs integer "+key);
        return int(v);
    }
};
// Stable names cross package and save boundaries. Runtime instances keep
// only a compact index into the immutable table owned by their session.
template<class T> struct Definitions {
    std::vector<T> rows;
    std::map<std::string,int> keys;
    int insert(std::string id,T value) {
        int index=int(rows.size());
        check(keys.emplace(id,index).second,"Duplicate definition "+id);
        rows.push_back(std::move(value));
        return index;
    }
    int find(const std::string& id) const {
        auto it=keys.find(id);
        check(it!=keys.end(),"Unresolved definition "+id);
        return it->second;
    }
};
struct Package {
    std::string id,version;
    Fields dependencies,authoring;
    std::map<std::string,Record> definitions;
    static Package parse(const fs::path& file,const std::string& source) {
        Package p;
        Reader r{source};
        r.object([&](auto k){
            if(k=="id") p.id=r.quoted();
            else if(k=="version") p.version=r.quoted();
            else if(k=="authoring") r.object([&](auto name){p.authoring[name]=r.quoted();});
            else if(k=="requires") r.object([&](auto name){p.dependencies[name]=r.quoted();});
            else if(k=="definitions") r.object([&](auto name){
                Record rec{name,{},file.parent_path()};
                r.object([&](auto field){rec.values[field]=r.scalar();});
                p.definitions.emplace(name,std::move(rec));
            });
            else throw std::runtime_error("Unknown manifest field "+k);
        });
        check(!r.peek() && r.pos==source.npos && identifier(p.id) && p.id.find('.')==p.id.npos &&
              identifier(p.version) && !p.definitions.empty(),"Invalid package");
        return p;
    }
};
// Compile a single inheritance chain once. Never inspect a package origin to
// choose behaviour. Access to foreign definitions requires a declared dependency.
struct PackageLock {
    struct Entry {std::string id,version; std::uint64_t content; bool operator==(const Entry&) const=default;};
    std::vector<Entry> order;
    bool operator==(const PackageLock&) const=default;
};
struct Catalog {
    // A mission uses its own package and its declared dependencies. Share one
    // dependency-first list between all missions from the same package.
    std::map<std::string,std::shared_ptr<const PackageLock>> locks;
    std::map<std::string,model::Result> models;
    std::map<std::string,std::uint64_t> identities;
    std::map<std::string,Package> packages;
    std::map<std::string,Record> records;
    std::set<std::string> visiting;
    std::string load(const fs::path& file,const std::set<std::string>& bundled={}) {
        try {
            check(fs::file_size(file)<=4*1024*1024,"Manifest too large");
            std::ifstream input(file,std::ios::binary);
            std::string src{std::istreambuf_iterator<char>(input),{}};
            check(input.is_open() && !input.bad(),"Cannot read file");
            auto p=Package::parse(file,src);
            auto id=p.id;
            // A previous preview may still be installed in Mods. Keep its files untouched.
            if(!bundled.contains(id)) {
                check(packages.emplace(id,std::move(p)).second,"Duplicate package "+id);
                // A content change detector for mounted manifests, independent of root and CRLF.
                std::uint64_t hash=14695981039346656037ull;
                for(unsigned char b:src) if(b!='\r') hash=(hash^b)*1099511628211ull;
                identities.emplace(id,hash);
            }
            return id;
        } catch(const std::exception& e) {throw std::runtime_error(file.filename().string()+": "+e.what());}
    }
    void order(const std::string& id) {
        if(locks.contains(id)) return;
        check(visiting.size()<64 && visiting.insert(id).second,"Dependency cycle at "+id);
        auto lock=std::make_shared<PackageLock>();
        std::set<std::string> included;
        for(auto& [dep,version]:packages.at(id).dependencies) {
            check(packages.contains(dep) && packages.at(dep).version==version,id+" requires "+dep+" "+version);
            order(dep);
            for(const auto& entry:locks.at(dep)->order)
                if(included.insert(entry.id).second) lock->order.push_back(entry);
        }
        visiting.erase(id);
        lock->order.push_back({id,packages.at(id).version,identities.at(id)});
        locks.emplace(id,std::move(lock));
    }
    static std::string owner(const std::string& id) {return id.substr(0,id.find('.'));}
    void reference(const std::string& from,const std::string& to) const {
        check(owner(from)==owner(to) || packages.at(owner(from)).dependencies.contains(owner(to)),
              from+" needs a dependency on "+owner(to));
    }
    const Record& resolve(const std::string& id) {
        if(records.contains(id)) return records.at(id);
        check(visiting.size()<32 && visiting.insert(id).second,"Preset cycle at "+id);
        auto ns=owner(id);
        check(ns!=id && packages.contains(ns),"Missing definition "+id);
        auto& defs=packages.at(ns).definitions;
        auto key=id.substr(ns.size()+1);
        check(defs.contains(key),"Missing definition "+id);
        auto& def=defs.at(key);
        Record output{id,{},def.directory};
        auto base=def.get("preset");
        if(!base.empty()) {
            reference(id,base);
            auto& parent=resolve(base);
            output.values=parent.values;
            for(auto& [k,v]:parent.values) if(!def.values.contains(k))
                output.origins.emplace(k,parent.source(k));
            // A resource alias keeps the declaring package's base directory.
            if(parent.get("kind")=="resource" && !def.values.contains("path")) output.directory=parent.directory;
            check(def.get("kind",parent.get("kind"))==parent.get("kind"),id+" changes preset type");
        }
        for(auto& [k,v]:def.values) if(k.starts_with("remove.")) {
            check(v=="true" && !base.empty(),id+" invalid component removal");
            auto prefix="part."+k.substr(7)+".";
            check(std::erase_if(output.values,[&](auto& pair){return pair.first.starts_with(prefix);})>0,
                  id+" missing inherited part "+k);
        }
        for(auto& [k,v]:def.values) if(k!="preset" && !k.starts_with("remove.")) output.values[k]=v;
        check(output.values.size()<=4096,id+" has too many fields");
        output.require("kind");
        visiting.erase(id);
        return records.emplace(id,std::move(output)).first->second;
    }
    const Record& lookup(const std::string& id,const std::string& kind) const {
        auto it=records.find(id);
        check(it!=records.end() && it->second.get("kind")==kind,"Expected "+kind+" "+id);
        return it->second;
    }
    const Record& link(const Record& from,const std::string& key,const std::string& kind) const {
        auto id=from.require(key);
        reference(from.source(key),id);
        return lookup(id,kind);
    }
    void compile() {
        for(auto& [id,p]:packages) order(id);
        for(auto& [id,p]:packages) for(auto& entry:p.definitions) resolve(id+"."+entry.first);
    }
};
// Resolve a complete set before the caller publishes it. Registry objects
// contain no open streams, renderer handles or mutable gameplay state.
inline std::vector<fs::path> manifests(const fs::path& root) {
    // An authoring preview may select a single runtime export beside source
    // metadata and survey recipes. Keep multi-package folder discovery intact.
    if(root.extension()==".json" && fs::is_regular_file(root)) return {root};
    std::vector<fs::path> paths;
    if(fs::is_directory(root)) for(auto& entry:fs::directory_iterator(root)) {
        auto p=entry.path();
        if(entry.is_directory()) p/="package.json";
        if(p.extension()==".json" && fs::is_regular_file(p)) paths.push_back(p);
    }
    std::sort(paths.begin(),paths.end());
    return paths;
}
}
