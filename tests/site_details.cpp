// Exercise World 2 fixtures using the actual static mesh and collision paths.
// The sloped lattice and shifted origin expose bad height or coordinate frames.
#include "../src/range/landmark_mesh.hpp"
#include <iostream>
#include <sstream>

using namespace top::range;

static void require(bool valid,const char* message) {
    if(!valid) throw std::runtime_error(message);
}

static void village() {
    island::SiteDetails limit;
    std::istringstream exact("exact 0 0 11 5.2 7.5 4.2 3.2 3.9 .2 2 0 123 456");
    limit.read("site_home",exact,512);
    // A home straddling four physical cells, away from the survey origin.
    constexpr Vec centre{64,20,-64},origin{256,0,-256};
    constexpr Vec fronts[]={{0,0,-1},{1,0,0},{0,0,1},{-1,0,0}};
    for(int turn=0;turn<4;++turn) for(bool windows:{true,false}) {
        island::SiteDetails site;
        std::istringstream record("home 320 -320 34 12 8 3.1 2 2.2 .22 "+
            std::to_string(turn)+(windows ? " 1 " : " 0 ")+"9713221 3553852");
        site.read("site_home",record,1024);
        Landmarks index;
        site.place(origin,index,[](int,int){return 20.f;},14);
        auto front=fronts[turn],side=fronts[(turn+1)%4];
        auto& h=site.homes.front();
        require(h.centre==Vec{320,34,-320} && h.entrance()==h.centre+front*3.89f,"Survey doorway");
        auto trace=[&](Vec position,Vec direction,float limit) {
            Vec start=centre+position;
            float first=-1;
            index.nearby(start,[&](Box b){
                float hit=boxEntry(b,start,direction,limit);
                if(hit>=0 && (first<0 || hit<first)) first=hit;
            });
            return first;
        };
        for(float lateral:{-.67f,0.f,.67f}) for(float y:{.01f,1.82f,2.19f})
            require(trace(Vec{0,y,0}+side*lateral,front,6)<0,"Door gap blocked");
        require(trace({0,2.3f,0},front,6)>0 && trace(side*1.1f+Vec{0,1,0},front,6)>0,
                "Missing lintel or jamb");
        for(Vec dir:{side,side*(-1),front*(-1)}) {
            require((trace({0,1.6f,0},dir,8)<0)==windows,"Window opening");
            require(trace({0,.8f,0},dir,8)>0 && trace({0,2.2f,0},dir,8)>0,"Window edges");
        }
        float ridge=trace({0,8,0},{0,-1,0},8);
        require(std::abs(ridge-3.3f)<.001f &&
                trace(front*3.8f+Vec{0,8,0},{0,-1,0},8)>ridge+1,"Roof profile");
        require(trace({0,1,0},{0,-1,0},2)<0,"Unexpected slab on terrain");
        for(auto& item:site.boxes) {
            MeshBuilder out;
            island::drawLandmark(out,item,256,site);
            require(out.mesh.size()==36,"Unexpected static geometry");
            for(auto v:out.mesh) {
                auto d=v.pos-item.bounds.lo,e=v.pos-item.bounds.hi;
                require(std::min({d.x,d.y,d.z})>-.001f && std::max({e.x,e.y,e.z})<.001f,
                        "Visual geometry outside solid");
            }
        }
        require(site.boxes.size()==(windows ? 28u : 16u),"Home box count");
        // Bind wall and roof only on a renamed copy. Exercise full RGB24
        // precision, negative UVs and shifted survey origins at every turn.
        island::SiteDetails copy;
        std::istringstream wall("7 8 2 16777215 1"),roof("0 0 4 16777213 0");
        copy.read("site_finish",wall,1024);
        copy.read("site_finish",roof,1024);
        std::istringstream shell("other"+record.str().substr(4)+" 1 0 2");
        copy.read("site_home",shell,1024);
        Landmarks solids;
        copy.place(origin,solids,[](int,int){return 20.f;},14);
        require(copy.boxes.size()==site.boxes.size(),"Finish changed cover");
        unsigned textured=0;
        for(std::size_t i=0;i<site.boxes.size();++i) {
            auto& a=site.boxes[i];auto& b=copy.boxes[i];
            require(a.bounds.lo==b.bounds.lo && a.bounds.hi==b.bounds.hi && a.form==b.form &&
                    a.colour==b.colour && a.solid()==b.solid(),"Finish changed the solid");
            MeshBuilder out;
            island::drawLandmark(out,b,256,copy);
            require(out.mesh.size()==36,"Material added geometry");
            bool top=b.colour==h.roof;
            if(!top && b.colour!=h.colour) {
                require(!b.finish && out.mesh[0].material==2,"Trim fallback");
                continue;
            }
            ++textured;
            for(unsigned j=0;j<36;++j) {
                auto& vertex=out.mesh[j];
                require(vertex.material==(top?2.5f:2.5f+32711.f/65536.f) &&
                        vertex.colour.x==(top?16777213.f:16777215.f),"Lost site material bits");
                auto d=vertex.pos-centre;
                auto x=d.x*side.x+d.z*side.z,z=-d.x*front.x-d.z*front.z;
                auto uv=vertex.colour*(top?4.f:2.f);
                bool sideWall=j<24 && int(j/6%2)!=turn%2;
                require(std::abs(uv.y-(sideWall?z:x))<.001f && std::abs(uv.z-(j>=24?z:-d.y))<.001f,
                        "Panel lost its shell UVs");
            }
        }
        require(textured==(windows?22u:13u),"Unexpected textured panel count");
    }
    island::SiteDetails fence;
    for(auto text:{"326 -308 314 -308 1 10","330 -308 334 -308 1 10"}) {
        std::istringstream row(text);
        fence.read("site_fence",row,1024);
    }
    Landmarks index;
    fence.place(origin,index,[](int x,int){return x*.05f;},14);
    require(fence.boxes.size()==4,"Long fence subdivision");
    for(float x=58;x<=78;x+=.25f) {
        bool blocked=false;
        Vec eye{x,x*.05f+.8f,-53};
        index.nearby(eye,[&](Box b){blocked|=boxEntry(b,eye,{0,0,1},2)>=0;});
        require(blocked==(x<=70 || x>=74),"Fence gap or grade");
    }
}

int main() try {
    village();
    island::SiteDetails site;
    auto read=[&](const char* text) {
        std::istringstream row(text);
        std::string type;
        row>>type;
        site.read(type,row,1024);
    };
    read("marking 254 -256 260 -256 1 16777215");
    read("beacon 256 -250 .5 16776960");
    read("parking east 280 -240 -45 12");
    read("site_box 256 -256 12 8 10 0");
    for(auto text:{"marking 1 0 1 0 .5 1","marking 0 0 129 0 1 1","beacon 0 0 .5 16777216",
                   "beacon 0 0 -1 1","parking east 0 0 90 12","parking bad/id 1 0 0 1",
                   "parking bad 0 0 -361 1","site_box 0 0 47 4 1 1","site_box 1023 0 4 4 4 1",
                   "site_box 0 0 1 1 1 0 extra"}) {
        try {read(text);} catch(const std::runtime_error&) {continue;}
        throw std::runtime_error("Bad fixture accepted");
    }
    auto ground=[](float x,float z){return 10.f+.1f*x+.2f*z;};
    Landmarks solids;
    site.place({256,0,-256},solids,ground);
    auto& spot=site.parking.at("east");
    require(spot.centre==Vec{24,0,16} && spot.heading==-45 && spot.radius==12,"Parking metadata");
    int found=0;
    solids.nearby({},[&](Box b){
        ++found;
        require(b.lo.y<ground(-6,-4) && b.hi.y>=ground(6,4)+9.99f,"Foundation on a slope");
        require(boxEntry(b,{0,b.hi.y+5,0},{0,-1,0},10)==5,"Building roof ray");
    });
    require(found==1,"Only buildings should block traffic");
    MeshBuilder out;
    island::drawFixtures(site,ground,[&](float,float)->MeshBuilder& {return out;});
    int lamps=0,paint=0;
    for(auto& v:out.mesh) {
        Vec p=v.pos;
        if(v.material==15) {
            ++lamps;
            require(std::abs(p.y-ground(0,6)-.5f)<.081f && v.colour.z==0,"Lens on slope");
        } else if(v.colour==Vec{1,1,1}) {
            ++paint;
            require(std::abs(p.y-ground(p.x,p.z)-.035f)<.001f,"Marking floats above road");
        }
    }
    require(lamps==36 && paint==18,"Static mesh counts");
    read("site_home east.0-a_b 1020 -900 24.5 20 8 3 2 2.1 .15 1 1 123 456");
    read("site_home small 0 0 -10000 5 5 2.6 3 2.3 .5 0 0 0 16777215");
    read("site_fence -40 30 0 30 2.5 0");
    read("site_fence 30 2 30 1.5 .5 16777215");
    read("site_yard 964 -1022 120 4");
    auto& h=site.homes.at(site.homeById.at("east.0-a_b"));
    require(h.centre==Vec{1020,24.5f,-900} && h.extent()==Vec{8,3,20} &&
            h.turn==1 && h.windows && h.colour==123 && h.roof==456,"Rotated survey footprint");
    require(site.fences[1].b==Vec{30,0,1.5f} && site.yards[0].depth==4,"Yard and fence coordinates");
    for(auto text:{"site_home small 0 0 0 5 5 3 2 2.1 .2 1 1 1 1",
                   "site_home NO 0 0 0 5 5 3 2 2.1 .2 1 1 1 1",
                   "site_home x 1020 -900 0 20 8 3 2 2.1 .15 0 1 1 1",
                   "site_home x 0 0 10001 5 5 3 2 2.1 .2 1 1 1 1",
                   "site_home x 0 0 0 5 5 3 4 2.1 .2 1 1 1 1",
                   "site_home x 0 0 0 5 5 3 2 2.8 .2 1 1 1 1",
                   "site_home x 0 0 0 5 5 3 2 2.1 .2 4 1 1 1",
                   "site_home x 0 0 0 5 5 3 2 2.1 .2 1 2 1 1",
                   "site_home x 0 0 0 5 5 3 2 2.1 .2 1 0 1 -1",
                   "site_home x 0 0 0 5 5 3 2 2.1 .2 1 0 1 1 1 0 0",
                   "site_home x 0 0 0 5 5 3 2 2.1 .2 1 0 1 1 0 0",
                   "site_finish 8 0 1 0 1","site_finish 1 9 1 0 0","site_finish 0 0 0 1 1",
                   "site_finish 1 2 1 0 1.1","site_finish 1 2 1 16777216 .8",
                   "site_fence 0 0 1 .1 1 1","site_fence 0 0 0 0 1 1","site_fence 0 0 0 41 1 1",
                   "site_fence 0 0 0 1 1 16777216","site_yard 0 0 120 121","site_yard 1023 -2 4 4",
                   "site_yard 0 0 20 20 extra"}) {
        try {read(text);} catch(const std::runtime_error&) {continue;}
        throw std::runtime_error("Bad settlement record accepted");
    }
    site.beacons.resize(16376); // Eight other fixtures complete the shared budget.
    bool full=false;
    try {read("beacon 0 0 1 1");} catch(const std::runtime_error&) {full=true;}
    require(full,"Fixture budget must include all record types");
    std::cout<<"PASS survey fixtures\n";
} catch(const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
