// World 2 authors bind layered columns to the same presets used by Soil.
// Simulation and terrain meshes sample this immutable survey in world metres.
// Only the session loader writes the material table, before workers start.
#pragma once
#include "bindings.hpp"
#include "cliff.hpp"
#include "relief.hpp"
#include "road_network.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>
#include <limits>
#include <map>
#include <tuple>

namespace top::range {
enum class SurfaceType { concrete,asphalt,gravel,grass,dirt,wet,mud,deep,sand,snow,ice,rock };
struct SoilProfile {
    float depth,moisture,strength,grip,drag; // metres, saturation, kPa, friction scale, rolling coefficient
};
struct Materials { std::array<SoilProfile,12> values; };
inline const auto& materials() {
    static constexpr std::array<SoilProfile,12> fixture{{
    {0,0,0,1,.008f},{0,0,0,.94f,.012f},{.04f,.1f,180,.76f,.035f},
    {.07f,.3f,120,.8f,.03f},{.09f,.1f,145,.82f,.024f},{.16f,.65f,90,.68f,.05f},
    {.24f,.8f,60,.55f,.068f},{.91f,.99f,24,.43f,.11f},{.36f,.04f,52,.66f,.08f},
    {.29f,.4f,35,.51f,.07f},{0,1,0,.22f,.012f},{0,0,0,.97f,.022f}
}};
    return installed && installed->ground ? installed->ground->values : fixture;
}

inline constexpr std::array<const char*,12> surfaceNames{
    "concrete","asphalt","gravel","grass","dirt","wet","mud","deep","sand","snow","ice","rock"};
inline SurfaceType surfaceNamed(const std::string& name) {
    auto i=std::find(surfaceNames.begin(),surfaceNames.end(),name);
    if(i==surfaceNames.end()) throw std::runtime_error("Unknown surface "+name);
    return SurfaceType(i-surfaceNames.begin());
}

struct SoilColumn {
    SurfaceType cover{},base{};
    float thickness{},subsoil{},wetness{};
    bool defined{};
    float rockDepth() const { return thickness+subsoil; }
    // Water fills a fraction of remaining pore space. Preserve the calibrated
    // preset at zero additional saturation. Rigid materials retain their support.
    SoilProfile layer(SurfaceType id) const {
        auto p=materials()[int(id)];
        float added=(1-p.moisture)*wetness;
        p.moisture+=added;
        if(p.depth>0) {
            p.strength*=1-.75f*added;
            p.grip*=1-.42f*added;
            p.drag*=1+1.8f*added;
        }
        return p;
    }
    int finish() const {return 20+int(cover);}
    float brightness() const {
        auto surface=layer(cover);
        return surface.depth ? 1-.28f*surface.moisture : 1.f;
    }
    SoilProfile resolve(float indentation,float pressure) const {
        auto top=layer(cover);
        if(thickness==0 && subsoil==0) { top.depth=0; return top; }
        if(!top.depth) return top;
        auto below=layer(base);
        // Increasing pressure samples deeper material. Combine compliance in
        // series, keeping tyre friction with the exposed surface.
        float reach=std::max(0.f,thickness-indentation);
        float weight=std::clamp(pressure*.001f,0.f,subsoil);
        float mix=weight>0 ? weight/(weight+reach) : float(reach==0 && subsoil>0);
        if(below.depth && subsoil>0) {
            top.strength=1/((1-mix)/std::max(.01f,top.strength)+mix/std::max(.01f,below.strength));
            top.moisture=std::lerp(top.moisture,below.moisture,mix);
            top.drag=std::lerp(top.drag,below.drag,mix);
            if(reach==0) top.grip=below.grip;
        }
        top.depth=std::min(rockDepth(),std::min(top.depth,thickness)+std::min(below.depth,subsoil));
        return top;
    }
};

struct SoilMap {
    std::shared_ptr<Cliff> cliff;
    // Generated faces own one page each. Keep the authored multi-page
    // exposure separate so its sections can change LOD in lockstep.
    std::unordered_map<std::uint64_t,std::shared_ptr<Cliff>> faces;
    static std::uint64_t faceKey(int x,int z) {
        return (std::uint64_t(unsigned(x)>>5)<<32)|(unsigned(z)>>5);
    }
    const Cliff* pageFace(int x,int z) const {
        if(faces.empty()) return nullptr;
        auto it=faces.find(faceKey(x,z));
        return it==faces.end() ? nullptr : it->second.get();
    }
    const Cliff* wallAt(float x,float z) const {
        if(cliff && cliff->contains(x,z)) return cliff.get();
        if(faces.empty()) return nullptr;
        auto w=pageFace(int(std::floor(x)),int(std::floor(z)));
        return w && w->contains(x,z) ? w : nullptr;
    }
    Relief pages;
    std::string region;
    void readRegion(std::istream& row,std::istream& in) {
        int n;
        std::string line;
        RockField::require(region.empty() && bedStyle && winter.y && row>>n && n==side &&
                           n>=2 && n<=2049 && !(row>>line));
        region.reserve(size_t(n)*n*4);
        for(int i=0;i<n;++i) {
            RockField::require(bool(std::getline(in,line)));
            if(!line.empty() && line.back()=='\r') line.pop_back();
            RockField::require(line.size()==size_t(n)*4 &&
                std::all_of(line.begin(),line.end(),[](unsigned char c){return c>=33 && c<=122;}));
            region+=line;
        }
    }
    float field(float x,float z,int channel) const {
        return blend(x,z).sample([&](int i){return float(region[4*i+channel]-33);});
    }
    std::shared_ptr<RockField> rocks;
    bool pagedBed{}; // No fixed forestry sector at the survey focus.
    RoadNetwork routes;
    // Each 256 m square owns its north and west edges. Unmodified squares
    // cost no samples. The renderer and headless physics use the same bed.
    std::unordered_map<int,std::string> erosion;
    void erosionTile(std::istream& row,int extent) {
        int x,z;
        std::string samples,extra;
        if(!(row>>x>>z>>samples) || row>>extra || x<0 || z<0 || x>=2*extent || z>=2*extent ||
           x%256 || z%256 || samples.size()!=128*128 ||
           std::any_of(samples.begin(),samples.end(),[](unsigned char c){return c<33 || c>123;}) ||
           !erosion.emplace(z/256*1024+x/256,std::move(samples)).second)
            throw std::runtime_error("Invalid or duplicate local erosion tile");
    }
    // One local tile carries signed centimetres, exposure and talus. All
    // layers share survey coordinates so render LOD never moves the bed.
    std::unordered_map<int,std::string> strata;
    // Optional build-time error bounds for local quadtree pages. Coordinates
    // use the north-west survey origin. Old surveys keep midpoint selection.
    struct BedLevel {float error,low,high;};
    std::map<std::tuple<int,int,int>,BedLevel> bedLevels;
    void bedLevel(std::istream& row,int extent) {
        int x,z,w;
        BedLevel b{};
        std::string extra;
        RockField::require((bedStyle || !habitats.empty()) && row>>x>>z>>w>>b.error>>b.low>>b.high && !(row>>extra) &&
            (w>=64 && w<=4096 && (w&(w-1))==0) && x>=0 && z>=0 && x<=2*extent-w && z<=2*extent-w &&
            x%w==0 && z%w==0 && b.error>=0 && b.error<=1e5f && b.low>=-1e5f && b.high<=1e5f &&
            b.low<=b.high && bedLevels.emplace(std::tuple{x,z,w},b).second);
    }
    std::unordered_map<int,std::string> bedDetails;
    void bedDetail(std::istream& row,int extent) {
        int x,z;
        std::string data,extra;
        RockField::require(row>>x>>z>>data && !(row>>extra) && x>=0 && z>=0 &&
            x<2*extent && z<2*extent && x%256==0 && z%256==0 && data.size()==128*128*3 &&
            std::all_of(data.begin(),data.end(),[](unsigned char c){return c>=33 && c<=121;}));
        int key=z/256*1024+x/256;
        RockField::require(strata.contains(key) && bedDetails.emplace(key,std::move(data)).second);
    }
    // Coordinates here are local to the mission, like terrain.node.
    const char* detailAt(int x,int z) const {
        x+=originX+half; z+=originZ+half;
        if(x<0 || z<0 || x>=2*half || z>=2*half) return nullptr;
        auto it=bedDetails.find(z/256*1024+x/256);
        if(it==bedDetails.end()) return nullptr;
        return it->second.data()+3*((z%256/2)*128+x%256/2);
    }
    float centreCut(int x,int z) const {
        if(!habitats.empty() || !pagedBed) return 0;
        if(pages.side) if(auto p=pages.fine(x+originX+half,z+originZ+half)) return (int(p[4])-128)*.01f;
        if(bedDetails.empty()) return 0;
        auto p=detailAt(x,z);
        return p ? .01f*(p[0]-77) : 0;
    }
    // Interpolate the same four 1 m quads emitted by the renderer and Jolt.
    static float centreWeight(float u,float v) {
        return std::max(0.f,std::min({u,v,2-u,2-v,1-std::abs(u-v)}));
    }
    float bedStyle{},bedTint{};
    Vec stone{},ranges{}; // height proxy scale, transition gain, broad repeat and LOD ranges
    Vec winter{}; // threshold, maximum depth and visual displacement ratio
    std::unordered_map<int,std::string> snowTiles;
    void snowTile(std::istream& row,int extent) {
        int x,z;
        std::string data,extra;
        if(!(row>>x>>z>>data) || row>>extra || !winter.y || x<0 || z<0 || x>=extent*2 ||
           z>=extent*2 || x%256 || z%256 || data.size()!=128*128 ||
           !std::all_of(data.begin(),data.end(),[](unsigned char c){return c>=33 && c<=121;}))
            throw std::runtime_error("Invalid bedrock snow tile");
        int key=z/256*1024+x/256;
        if(!strata.contains(key) || !snowTiles.emplace(key,std::move(data)).second)
            throw std::runtime_error("Duplicate or unbound snow tile");
    }
    float snowAt(int x,int z) const {
        x+=half; z+=half;
        if(x<0 || z<0 || x>=2*half || z>=2*half) return 1;
        auto it=snowTiles.find(z/256*1024+x/256);
        if(it!=snowTiles.end()) return (it->second[(z%256/2)*128+x%256/2]-33)/45.f;
        if(pages.side) if(auto p=pages.at(x,z)) return p[1]/90.f;
        return region.empty() ? 1.f : field(x-half,z-half,3)/45.f;
    }
    float hold(float x,float z) const {
        int i=int(std::floor(x*.5f))*2,j=int(std::floor(z*.5f))*2;
        float u=(x-i)*.5f,v=(z-j)*.5f;
        if(u==0 && v==0) return snowAt(i,j);
        return std::lerp(std::lerp(snowAt(i,j),snowAt(i+2,j),u),
                         std::lerp(snowAt(i,j+2),snowAt(i+2,j+2),u),v);
    }
    int rockColumn{},debrisColumn{};
    std::vector<unsigned char> bedPixels;
    unsigned scanSize{};
    Vec scanRange{},scanSteps{},scanSnow{};
    std::vector<unsigned char> scan;
    // The survey stores two BC3 layers per level. A 1 or 2 pixel mip still
    // consumes one complete block. Validate the entire chain before upload.
    void bedScan(std::istream& row,std::istream& source) {
        std::string hex,extra;
        int low,high;
        RockField::require(scan.empty() && ranges.x>0 && !bedPixels.empty() &&
            row>>scanSize>>scanSteps.z>>scanRange.x>>scanRange.y>>scanRange.z>>
            low>>high>>scanSnow.x>>scanSnow.y && (scanSize==1024 || scanSize==2048) &&
            scanSteps.z>=0 && scanSteps.z<=2 && low>=2 && high>=low && high<=16 &&
            scanRange.x>0 && scanRange.x<ranges.y && scanRange.y>=ranges.z &&
            scanRange.z>scanRange.y && scanRange.z<=300 && scanSnow.x>=0 && scanSnow.x<=1 &&
            scanSnow.y>=.02f && scanSnow.y<=.5f);
        scanSteps.x=float(low);
        scanSteps.y=float(high);
        size_t bytes=0;
        for(unsigned n=scanSize;n;n/=2) bytes+=2*std::max(16u,n*n);
        RockField::require(!(row>>extra));
        scan.reserve(bytes);
        while(scan.size()<bytes) {
            auto size=2*std::min<size_t>(32768,bytes-scan.size());
            hex.resize(size);
            RockField::require(bool(source.read(hex.data(),size)));
            if(source.peek()=='\r') source.get();
            RockField::require(source.get()=='\n');
            decodePhoto(hex,scan);
        }
    }
    void bedPhoto(std::istream& row) {
        std::string hex,extra;
        RockField::require(bedStyle && bedPixels.empty() && row>>hex && hex.size()==128*128*6 && !(row>>extra));
        decodePhoto(hex,bedPixels);
        // The optional photograph occupies layer 12 after relief textures.
        bedStyle=(29.f+std::fmod(bedStyle*16.f,1.f))/16.f;
    }
    static void decodePhoto(const std::string& hex,std::vector<unsigned char>& output) {
        auto digit=[](char c){
            if(c>='0' && c<='9') return c-'0';
            RockField::require(c>='a' && c<='f');
            return c-'a'+10;
        };
        output.reserve(hex.size()/2);
        for(size_t i=0;i<hex.size();i+=2) output.push_back(16*digit(hex[i])+digit(hex[i+1]));
    }
    void bedRecord(bool material,std::istream& row,int extent) {
        std::string extra;
        if(material) {
            int texture,tint;
            char rock,debris;
            float repeat;
            RockField::require(!bedStyle && row>>texture>>repeat>>tint>>rock>>debris && texture>=0 && texture<8 &&
                repeat>=1 && repeat<=64 && tint>=0 && tint<=0xffffff && !(row>>extra));
            rockColumn=rock-'A'; debrisColumn=debris-'A';
            RockField::require(unsigned(rockColumn)<26 && unsigned(debrisColumn)<26 &&
                columns[rockColumn].defined && columns[debrisColumn].defined);
            // Pack atlas index and logarithmic repeat into the unused 1..2 interval.
            bedStyle=(17.f+texture+(1.f+std::log2(repeat))/8.f)/16.f;
            bedTint=float(tint);
            return;
        }
        int x,z;
        std::string data;
        RockField::require(bedStyle && row>>x>>z>>data && !(row>>extra) && x>=0 && z>=0 &&
            x<2*extent && z<2*extent && x%256==0 && z%256==0 && data.size()==128*128*5 &&
            std::all_of(data.begin(),data.end(),[](unsigned char c){return c>=33 && c<123;}) &&
            strata.emplace(z/256*1024+x/256,std::move(data)).second);
    }
    const char* bedSample(int x,int z) const {
        x+=half; z+=half;
        if(strata.empty() || x<0 || z<0 || x>=2*half || z>=2*half) return nullptr;
        auto it=strata.find(z/256*1024+x/256);
        if(it==strata.end()) return nullptr;
        return it->second.data()+5*((z%256/2)*128+x%256/2);
    }
    float erosionAt(int x,int z) const {
        float local=pages.side ? pages.delta(x+half,z+half) : 0.f;
        if(auto p=bedSample(x,z)) local=.01f*((p[0]-33)*90+p[1]-33-4000);
        x+=half; z+=half;
        if(erosion.empty() || x<0 || z<0 || x>=2*half || z>=2*half) return local;
        auto it=erosion.find(z/256*1024+x/256);
        return it==erosion.end()?local:local+.01f*(it->second[(z%256/2)*128+x%256/2]-78);
    }
    float initialWear(float x,float z) const {
        return routes.cut(x+originX,z+originZ);
    }
    std::array<SoilColumn,26> columns{};
    std::vector<unsigned char> cells,habitats;
    std::vector<short> water;
    // Only promote maps with high lakes. Keep legacy surveys at two bytes per node.
    std::vector<float> highWater;
    // Only opted-in lake surveys allocate these rows. Trim dry margins
    // and zero-fill gaps so page builders can sample in constant time.
    struct FetchRow {int first{}; std::vector<std::uint32_t> values;};
    std::vector<FetchRow> fetchRows;
    std::uint32_t lakeFetch(float x,float z) const {
        if(fetchRows.empty()) return 0;
        int k=slot(x,z);
        auto& row=fetchRows[k/side];
        auto i=std::size_t(k%side-row.first);
        return i<row.values.size() ? row.values[i] : 0;
    }
    // The same four survey weights feed relief, habitat sampling and wetness.
    struct Blend {
        int a,b,c,d;
        float u,v;
        template<class F> float sample(F get) const {
            return std::lerp(std::lerp(get(a),get(b),u),std::lerp(get(c),get(d),u),v);
        }
        int pick(float x,float z) const {return z<v ? (x<u ? d:c) : (x<u ? b:a);}
    };
    Blend blend(float x,float z) const {
        auto axis=[&](float p){return std::clamp((p+half)*(side-1)/(2.f*half),0.f,float(side-1));};
        float i=axis(x),j=axis(z);
        int l=std::min(int(i),side-2),t=std::min(int(j),side-2),k=t*side+l;
        return {k,k+1,k+side,k+side+1,i-l,j-t};
    }
    struct Environment {unsigned char bank,wet,open;};
    std::vector<Environment> environment;
    struct Site {float bank=200,wet=0,open=0;};
    Site site(float x,float z) const {
        if(environment.empty()) return {};
        auto w=blend(x,z);
        return {w.sample([&](int k){return environment[k].bank*2.f;}),
                w.sample([&](int k){return environment[k].wet/90.f;}),
                w.sample([&](int k){return environment[k].open/90.f;})};
    }
    void climateGrid(std::istream& row,std::istream& in) {
        int n;
        std::string line;
        if(habitats.empty() || !environment.empty() || !(row>>n) || n!=side || row>>line)
            throw std::runtime_error("Invalid environment grid");
        environment.reserve(n*n);
        for(int i=0;i<n;++i) {
            if(!std::getline(in,line)) throw std::runtime_error("Missing environment row");
            if(!line.empty() && line.back()=='\r') line.pop_back();
            if(int(line.size())!=3*n)
                throw std::runtime_error("Invalid environment width");
            auto value=[](char c)->unsigned char {
                if(c<33 || c>123) throw std::runtime_error("Invalid environment sample");
                return c-33;
            };
            for(int j=0;j<3*n;j+=3) environment.push_back({value(line[j]),value(line[j+1]),value(line[j+2])});
        }
    }
    int slot(float x,float z) const {
        auto axis=[&](float v){return int(std::clamp((v+half)*(side-1)/(2.f*half)+.5f,0.f,float(side-1)));};
        return axis(z)*side+axis(x);
    }
    unsigned habitat(float x,float z) const {
        int i=slot(x,z);
        return habitats.empty() ? cells[i] : habitats[i];
    }
    // Water remains in the regional weather budget. Local coefficients
    // describe loose snow available to tyres, boots and the surface shader.
    std::array<float,26> snowCover{};
    bool localSnow{};
    void retention(std::istream& row) {
        char c;
        float amount;
        std::string extra;
        if(!(row>>c>>amount) || row>>extra || c<'A' || c>'Z' ||
           !(amount>=.05f && amount<=2) || snowCover[c-'A'])
            throw std::runtime_error("Invalid or duplicate habitat snow retention");
        snowCover[c-'A']=amount;
        localSnow=true;
    }
    float loose(float x,float z,const RoadNetwork::Sample& hit,float cutMm=-1) const {
        float factor=snowTiles.empty() && region.empty() ? 1.f : hold(x,z);
        if(localSnow && !habitats.empty()) {
            factor*=blend(x,z).sample([&](int k) {
                float h=snowCover[habitats[k]];
                return h>0 ? h : 1.f;
            });
        }
        if(hit.span<0) return factor;
        auto& s=routes.sections[routes.spans[hit.span].section];
        // Only depressions in the authored wheel bed displace loose snow.
        // Live traffic is already represented separately by SoilNode::snow.
        if(s.rutSnow<1) {
            if(cutMm<0) cutMm=routes.cut(hit,x,z)*1000;
            float t=std::clamp((cutMm-2.f)/16.f,0.f,1.f);
            return std::lerp(factor,s.rutSnow,t*t*(3-2*t));
        }
        if(s.snow==1) return factor;
        float edge=hit.distance-s.width*.5f;
        float shoulder=std::max(.35f,s.shoulder);
        if(s.snowEdge>0) {
            if(edge>2*shoulder+s.snowEdge) return factor;
            if(edge< -s.snowEdge-.4f*shoulder) return s.snow;
            float shift=s.snowOffset(x,z);
            edge+=shift;
            float t=std::clamp(edge/shoulder+.4f,0.f,1.f);
            float bank=std::max(0.f,1-std::abs(edge-shoulder)/shoulder);
            return std::lerp(s.snow,factor,t*t*(3-2*t))+
                   .32f*(1-s.snow)*bank*(1+shift/s.width);
        }
        float t=std::clamp((edge+.25f)/shoulder,0.f,1.f);
        float drift=std::max(0.f,1-std::abs(edge-shoulder)/shoulder);
        return std::lerp(s.snow,factor,t)+.32f*(1-s.snow)*drift;
    }
    float level(float x,float z) const {
        return highWater.empty()?levelFrom(water,x,z):levelFrom(highWater,x,z);
    }
    template<class T>
    float levelFrom(const std::vector<T>& samples,float x,float z) const {
        if(samples.empty()) return 0;
        if(environment.empty()) return .01f*samples[slot(x,z)];
        auto w=blend(x,z);
        float weight=w.sample([&](int k){return float(samples[k]>0);});
        return weight>0 ? w.sample([&](int k){return .01f*samples[k];})/weight : 0;
    }
    void regions(std::istream& row,std::istream& in) {
        int n;
        std::string line;
        if(!side || !habitats.empty() || !(row>>n) || n!=side || row>>line)
            throw std::runtime_error("Invalid habitat grid");
        habitats.reserve(n*n);
        for(int i=0;i<n;++i) {
            if(!std::getline(in,line)) throw std::runtime_error("Missing habitat row");
            if(!line.empty() && line.back()=='\r') line.pop_back();
            if(int(line.size())!=n) throw std::runtime_error("Invalid habitat row");
            for(char c:line) {
                if(c<'A'||c>'Z') throw std::runtime_error("Invalid habitat");
                habitats.push_back(c-'A');
            }
        }
    }
    void lake(std::istream& row) {
        int x,z,length;
        double cm;
        if(!(row>>x>>z>>length>>cm) || x<0 || z<0 || z>=side ||
           length<1 || x>=side || length>side-x || !std::isfinite(cm) || cm<1 || cm!=std::floor(cm) || cm>std::sqrt(std::numeric_limits<float>::max())*25.0)
            throw std::runtime_error("Invalid inland water span");
        std::string payload,extra;
        bool directional=bool(row>>payload);
        if((!water.empty() || !highWater.empty()) && directional!=!fetchRows.empty())
            throw std::runtime_error("Mixed directional and plain water spans");
        if(directional) {
            // Each printable byte stores two compass sectors, east first
            // then clockwise. Keep all 24 bits exact in a float mesh channel.
            if(!payload.starts_with("fetch:") || payload.size()!=6+4*std::size_t(length) || row>>extra)
                throw std::runtime_error("Invalid directional lake fetch");
            if(fetchRows.empty()) fetchRows.resize(side);
            auto& r=fetchRows[z];
            if(r.values.empty()) r.first=x;
            if(x<r.first+int(r.values.size())) throw std::runtime_error("Unordered lake fetch spans");
            r.values.resize(x-r.first+length);
            for(int i=0;i<length;++i) {
                auto& bits=r.values[x-r.first+i];
                for(int j=0;j<4;++j) {
                    int value=payload[6+4*i+j]-33;
                    if(value<0 || value>63) throw std::runtime_error("Invalid lake fetch sample");
                    bits|=std::uint32_t(value)<<(6*j);
                }
            }
        }
        if(cm>32767 && highWater.empty()) {
            highWater.resize(side*side);
            std::copy(water.begin(),water.end(),highWater.begin());
            std::vector<short>().swap(water);
        }
        if(!highWater.empty()) std::fill_n(highWater.begin()+z*side+x,length,float(cm));
        else {
            if(water.empty()) water.resize(side*side);
            std::fill_n(water.begin()+z*side+x,length,short(cm));
        }
    }
    int side{},half{},originX{},originZ{};
    std::uint64_t revision{};
    void column(std::istream& row) {
        std::string key,a,b,extra;
        SoilColumn c;
        if(!(row>>key>>a>>c.thickness>>b>>c.subsoil>>c.wetness) || row>>extra ||
           key.size()!=1 || key[0]<'A' || key[0]>'Z' || columns[key[0]-'A'].defined ||
           !(c.thickness>=0 && c.subsoil>=0 && c.rockDepth()<=100 && c.wetness>=0 && c.wetness<=1))
            throw std::runtime_error("Invalid ground column");
        c.cover=surfaceNamed(a);
        c.base=surfaceNamed(b);
        c.defined=true;
        columns[key[0]-'A']=c;
    }
    void read(std::istream& row,std::istream& in) {
        std::string line;
        if(side || !(row>>side) || side<2 || side>2049 || row>>line)
            throw std::runtime_error("Invalid soil grid size");
        cells.reserve(side*side);
        for(int i=0;i<side;++i) {
            if(!std::getline(in,line)) throw std::runtime_error("Missing soil row");
            if(!line.empty() && line.back()=='\r') line.pop_back();
            if(int(line.size())!=side) throw std::runtime_error("Wrong soil row width");
            for(char c:line) {
                if(c<'A' || c>'Z' || !columns[c-'A'].defined) throw std::runtime_error("Unknown soil column");
                cells.push_back(c-'A');
            }
        }
    }
    const SoilColumn& at(float x,float z,RoadNetwork::Sample* route=nullptr) const {
        auto hit=routes.at(x,z);
        if(route) *route=hit;
        if(hit.column>=0) return columns[hit.column];
        if(!strata.empty() || !region.empty()) {
            if(auto p=bedSample(int(std::round(x*.5f))*2,int(std::round(z*.5f))*2)) {
                if(p[3]>=78) return columns[debrisColumn];
                if(p[2]>=78) return columns[rockColumn];
            } else if(!region.empty()) {
                if(field(x,z,1)>=45) return columns[debrisColumn];
                if(field(x,z,0)>=45) return columns[rockColumn];
            }
        }
        return baseAt(x,z);
    }
    const SoilColumn& baseAt(float x,float z) const {
        return columns[cells[slot(x,z)]];
    }
    bool contains(float x,float z) const {
        return std::max(std::abs(x+originX),std::abs(z+originZ))<=half;
    }
    // At most 16,384 cells per axis even for larger mod maps.
    int spacing() const {return std::max(2,half/8192);}
};
}
