// The only Recast/Detour dependency. Rasterise the authoritative footprint
// and build a compact reusable polygon mesh. Never accept partial paths.
#include "navmesh.hpp"
#include <Recast.h>
#include <DetourNavMeshBuilder.h>
#include <DetourNavMeshQuery.h>
namespace top::range::nav {
struct Mesh { dtNavMesh mesh;dtNavMeshQuery query; };
Tile bake(Vec origin,int width,const Profile& p,const std::vector<Sample>& cells){
    if(width<=0 || cells.empty())return {};
    float low=1e8f,high=-1e8f;
    for(auto& c:cells)if(c.area){low=std::min(low,c.floor);high=std::max(high,c.floor);}
    if(high<low || high-low>300)return {};
    float lo[]={origin.x,low-.05f,origin.z},hi[]={origin.x+width*p.cell,high+3,origin.z+width*p.cell};
    rcContext ctx(false);
    rcHeightfield field;
    rcCompactHeightfield compact;
    rcContourSet contours;
    rcPolyMesh polys;
    if(!rcCreateHeightfield(&ctx,field,width,width,lo,hi,p.cell,.05f))return {};
    for(auto c:cells){
        int i=c.column;
        if(i>=width*width)return {};
        if(!c.area)continue;
        int y=int(std::round((c.floor-low)*20));
        if(!rcAddSpan(&ctx,field,i%width,i/width,y,y+1,c.area,0))return {};
    }
    int climb=int(std::max(p.step,p.cell*p.grade)*20);
    if(!rcBuildCompactHeightfield(&ctx,int(std::ceil(p.height*20)),climb,field,compact) ||
       !rcBuildRegionsMonotone(&ctx,compact,0,1,8) ||
       !rcBuildContours(&ctx,compact,.3f,16,contours) ||
       !rcBuildPolyMesh(&ctx,contours,6,polys) || !polys.npolys)return {};
    for(int i=0;i<polys.npolys;i++)polys.flags[i]=1;
    dtNavMeshCreateParams params{};
    params.verts=polys.verts;params.vertCount=polys.nverts;params.polys=polys.polys;
    params.polyAreas=polys.areas;params.polyFlags=polys.flags;params.polyCount=polys.npolys;
    params.nvp=6;params.cs=p.cell;params.ch=.05f;
    params.walkableHeight=p.height;params.walkableRadius=p.radius;params.walkableClimb=p.step;
    std::copy(lo,lo+3,params.bmin);std::copy(hi,hi+3,params.bmax);params.buildBvTree=true;
    unsigned char* bytes{};int size{};
    auto tile=std::make_shared<Mesh>();
    if(!dtCreateNavMeshData(&params,&bytes,&size))return {};
    if(dtStatusFailed(tile->mesh.init(bytes,size,DT_TILE_FREE_DATA))){dtFree(bytes);return {};}
    if(dtStatusFailed(tile->query.init(&tile->mesh,2048)))return {};
    return tile;
}
bool path(const Tile& tile,Vec from,Vec to,const Profile& p,std::vector<Vec>& out,int& nodes){
    if(!tile)return false;
    auto& q=tile->query;
    dtQueryFilter filter;
    for(int k=0;k<12;k++)filter.setAreaCost(k+1,p.costs[k]);
    const float a[]={from.x,from.y,from.z},b[]={to.x,to.y,to.z},extent[]={p.cell,1,p.cell};
    dtPolyRef first{},last{},refs[256];int count=0;
    float start[3],end[3];
    if(dtStatusFailed(q.findNearestPoly(a,extent,&filter,&first,start)) || !first ||
       dtStatusFailed(q.findNearestPoly(b,extent,&filter,&last,end)) || !last)return false;
    auto status=q.findPath(first,last,start,end,&filter,refs,&count,256);
    if(dtStatusFailed(status) || !count || refs[count-1]!=last)return false;
    nodes+=count;
    float corners[3*256];int n=0;
    status=q.findStraightPath(start,end,refs,count,corners,nullptr,nullptr,&n,256);
    if(dtStatusFailed(status) || (status&DT_BUFFER_TOO_SMALL) || !n)return false;
    out.clear();
    for(int i=1;i<n;++i)out.push_back({corners[i*3],corners[i*3+1],corners[i*3+2]});
    if(out.empty())out.push_back(to);
    else out.back()=to;
    return true;
}
}
