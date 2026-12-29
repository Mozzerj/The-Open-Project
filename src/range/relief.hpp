// The World 2 loader owns compact residuals from the public terrain baker.
// Physics and streamed terrain share one immutable index in survey metres.
#pragma once
#include <algorithm>
#include <cstdint>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace top::range {
struct Relief {
    int side{};
    float quantum{};
    std::vector<uint32_t> index;
    std::vector<unsigned char> samples;
    // Zero skips the page. Odd offsets select 2 m samples with a signed
    // centre cut. Even offsets select 4 m samples. Both store cut, snow,
    // and two components of the filtered terrain normal.
    void read(std::istream& row,std::istream& in,int half) {
        int count;
        size_t bytes;
        std::string extra;
        auto check=[](bool ok){if(!ok) throw std::runtime_error("Invalid relief page table");};
        check(!side && row>>count>>bytes>>quantum && !(row>>extra) &&
              half<=16384 && count>0 && count<=(half/16)*(half/16) &&
              bytes>=size_t(count)*256 && bytes<=size_t(count)*1280 &&
              bytes<=256*1024*1024 && quantum>=.01f && quantum<=.25f);
        side=half/16;
        index.resize(side*side);
        samples.resize(bytes+2);
        size_t pos=2;
        for(int i=0;i<count;++i) {
            unsigned char tag[4];
            check(bool(in.read(reinterpret_cast<char*>(tag),4)));
            int x=tag[0]+256*tag[1],z=tag[2]+256*(tag[3]&127);
            bool fine=tag[3]&128;
            size_t size=fine ? 1280 : 256;
            check(x<side && z<side && !index[z*side+x] && pos+size<=samples.size());
            index[z*side+x]=uint32_t(pos)+fine;
            check(bool(in.read(reinterpret_cast<char*>(samples.data()+pos),size)));
            pos+=size;
        }
        check(pos==samples.size() && in.get()=='\n');
    }
    uint32_t offset(int x,int z) const {
        if(unsigned(x)>=unsigned(side*32) || unsigned(z)>=unsigned(side*32)) return 0;
        return index[(z/32)*side+x/32];
    }
    const unsigned char* fine(int x,int z) const {
        auto k=offset(x,z);
        return k&1 ? samples.data()+k-1+5*((z%32/2)*16+x%32/2) : nullptr;
    }
    const unsigned char* at(int x,int z) const {
        auto k=offset(x,z);
        if(!k) return nullptr;
        if(k&1) return samples.data()+k-1+5*((z%32/2)*16+x%32/2);
        return samples.data()+k+4*((z%32/4)*8+x%32/4);
    }
    float delta(int x,int z) const {
        auto p=at(x,z);
        if(!p) return 0;
        auto sample=[&](int i,int j){auto q=at(i,j);return q ? int(*q)-128 : 0;};
        float a=int(*p)-128;
        if(!((x|z)&2) || (offset(x,z)&1)) return quantum*a;
        int i=x&~3,j=z&~3;
        if(!(x&2)) return quantum*.5f*(a+sample(i,j+4));
        if(!(z&2)) return quantum*.5f*(a+sample(i+4,j));
        return quantum*.5f*(a+sample(i+4,j+4));
    }
};
}
