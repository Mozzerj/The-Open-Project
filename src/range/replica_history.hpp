// LAN sessions keep a small window of already permitted words. Only a
// successfully decoded revision may become a baseline. A missing base forces
// a fresh image. Transfers and input sequences use independent numbering.
#pragma once
#include "replication.hpp"
namespace top::range::lan {
struct ReplicaHistory {
    using Words=std::vector<uint32_t>;
    struct Frame { int number{}; Words words; };
    std::array<Frame,16> frames;
    size_t next{};
    int confirmed{};
    void clear() {
        for(auto& f:frames) {f.number=0; f.words.clear();}
        next=0;
        confirmed=0;
    }
    const Words* find(int n) const {
        if(n>0) for(auto& f:frames) if(f.number==n) return &f.words;
        return nullptr;
    }
    void remember(int number,Packet& p) {
        if(number<=0 || p.words.size()>131072) throw Invalid{};
        auto& f=frames[next++%frames.size()];
        f.number=number;
        f.words.swap(p.words);
        p.words.clear();
    }
    void acknowledge(int number) {
        if(!number) confirmed=0;
        else if(number>confirmed && find(number)) confirmed=number;
    }
    // Encode runs as (start,length,values). Dense or resized images fall
    // back to literal words when the run headers would make them larger.
    bool encode(Packet& out,const Packet& image) const {
        auto& data=image.words;
        if(data.empty() || data.size()>131072) throw Invalid{};
        auto base=find(confirmed);
        auto start=out.words.size();
        int n=int(data.size());
        if(base && base->size()==data.size()) {
            int id=confirmed;
            out.fields(id,n);
            for(int i=0;i<n;) {
                if(data[i]==(*base)[i]) {++i;continue;}
                int first=i++;
                while(i<n && data[i]!=(*base)[i]) ++i;
                int count=i-first;
                out.fields(first,count);
                out.words.insert(out.words.end(),data.begin()+first,data.begin()+i);
                if(out.words.size()>=start+2+data.size()) break;
            }
            if(out.words.size()<start+2+data.size()) return true;
            out.words.resize(start);
        }
        int zero=0;
        out.fields(zero,n);
        out.words.insert(out.words.end(),data.begin(),data.end());
        return false;
    }
    bool decode(Packet& in,Packet& image) const {
        int id{},n{};
        in.fields(id,n);
        if(n<1 || n>131072 || id<0) throw Invalid{};
        image.reading=true;
        image.cursor=0;
        if(!id) {
            if(size_t(n)!=in.words.size()-in.cursor) throw Invalid{};
            image.words.assign(in.words.begin()+in.cursor,in.words.end());
            in.cursor=in.words.size();
            return true;
        }
        auto base=find(id);
        if(!base) return false;
        if(int(base->size())!=n) throw Invalid{};
        image.words=*base;
        int end=0;
        while(in.cursor<in.words.size()) {
            int at{},length{};
            in.fields(at,length);
            if(at<end || at>=n || length<1 || length>n-at || size_t(length)>in.words.size()-in.cursor)
                throw Invalid{};
            std::copy_n(in.words.begin()+in.cursor,length,image.words.begin()+at);
            end=at+length;
            in.cursor+=length;
        }
        return true;
    }
};
}
