// The package compiler and the offline tests share this translation unit.
// cgltf reads interchange data. meshoptimizer runs only on a cache miss.
#include "model.hpp"
#include <bit>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <set>
#include <atomic>
#include <chrono>
#include <span>
#include <numeric>
#include <limits>
#include <map>
#define CGLTF_IMPLEMENTATION
#include "../../third_party/cgltf/cgltf.h"
#include "../../third_party/meshoptimizer/allocator.cpp"
#include "../../third_party/meshoptimizer/indexgenerator.cpp"
#include "../../third_party/meshoptimizer/vcacheoptimizer.cpp"
#include "../../third_party/meshoptimizer/vfetchoptimizer.cpp"
#include "../../third_party/meshoptimizer/simplifier.cpp"

namespace top::model {
namespace {
namespace fs=std::filesystem;
using Bytes=std::vector<unsigned char>;
constexpr size_t budget=256u<<20;
void require(bool ok,std::string_view why) { if(!ok) throw std::runtime_error(std::string(why)); }
Bytes readFile(const fs::path& p,size_t limit=budget) {
    auto size=fs::file_size(p);
    require(size && size<=limit,"Empty or oversized file "+p.string());
    Bytes b(size);
    require(bool(std::ifstream(p,std::ios::binary).read((char*)b.data(),size)),"Cannot read "+p.string());
    return b;
}
fs::path sibling(const fs::path& path,const std::string& uri) {
    fs::path name(uri);
    require(!uri.empty() && !name.has_root_path() && uri.find_first_of(":\\?#")==uri.npos &&
            std::find(name.begin(),name.end(),"..")==name.end(),"Expected relative model dependency "+uri);
    auto root=fs::canonical(path).parent_path();
    auto target=fs::canonical(root/name);
    auto rel=target.lexically_relative(root);
    require(!rel.empty() && *rel.begin()!=".." && fs::is_regular_file(target),"Invalid dependency "+uri);
    return target;
}
struct Fingerprint {
    uint64_t value=14695981039346656037ull;
    void mix(const void* p,size_t n) {
        value=(value^n)*1099511628211ull;
        // Mix full words for binary resources. This is a change detector,
        // never an authenticity check. Every decoded section is validated.
        auto* data=static_cast<const unsigned char*>(p);
        while(n>=8) {
            uint64_t word;
            std::memcpy(&word,data,8);
            value=(value^word)*1099511628211ull;
            data+=8;n-=8;
        }
        for(size_t i=0;i<n;i++) value=(value^data[i])*1099511628211ull;
    }
};
struct Source {
    Bytes raw;
    std::unique_ptr<cgltf_data,decltype(&cgltf_free)> doc{nullptr,cgltf_free};
    std::vector<Bytes> external;
    std::vector<Bytes> images;
    void open(const fs::path& file,Fingerprint& key,size_t& room) {
        auto read=[&](const fs::path& path) {
            auto b=readFile(path,room);
            room-=b.size();
            key.mix(b.data(),b.size());
            return b;
        };
        raw=read(file);
        cgltf_options opt{};
        opt.memory.user_data=&room;
        opt.memory.alloc_func=[](void* user,cgltf_size size)->void* {
            auto& available=*static_cast<size_t*>(user);
            if(size>available) return nullptr;
            available-=size;
            return std::malloc(size);
        };
        opt.memory.free_func=[](void*,void* data){std::free(data);};
        cgltf_data* parsed=nullptr;
        require(cgltf_parse(&opt,raw.data(),raw.size(),&parsed)==cgltf_result_success,"Invalid GLB or glTF");
        doc.reset(parsed);
        auto& d=*doc;
        require(d.asset.version && std::string_view(d.asset.version)=="2.0" && !d.extensions_required_count,
                "Export glTF 2.0 without required extensions");
        require(d.nodes_count && d.nodes_count<=65535 && d.accessors_count<100000,"Invalid scene size");
        for(size_t i=0;i<d.buffers_count;++i) {
            auto& b=d.buffers[i];
            require(b.size && b.size<=budget,"Invalid buffer length");
            if(!b.uri) {
                require(i==0 && d.bin && d.bin_size>=b.size,"Missing GLB binary chunk");
                b.data=const_cast<void*>(d.bin);
            } else if(std::string_view(b.uri).starts_with("data:")) {
                std::string_view uri=b.uri;
                auto pos=uri.find(";base64,");
                require(pos!=uri.npos && uri.size()-pos-8==4*((b.size+2)/3) && b.size<=room,"Invalid embedded buffer");
                require(cgltf_load_buffer_base64(&opt,b.size,b.uri+pos+8,&b.data)==cgltf_result_success,"Invalid base64");
                b.data_free_method=cgltf_data_free_method_memory_free;
            } else {
                external.push_back(read(sibling(file,b.uri)));
                require(external.back().size()>=b.size,"Short buffer "+std::string(b.uri));
                b.data=external.back().data();
            }
        }
        for(size_t i=0;i<d.buffer_views_count;i++) {
            auto& v=d.buffer_views[i];
            require(v.buffer && v.offset<=v.buffer->size && v.size<=v.buffer->size-v.offset &&
                    !v.has_meshopt_compression,"Invalid or compressed buffer view");
        }
        for(size_t i=0;i<d.accessors_count;++i) {
            auto& a=d.accessors[i];
            auto size=cgltf_calc_size(a.type,a.component_type);
            require(!a.is_sparse && a.buffer_view && a.count && a.count<=budget/4 && size &&
                    a.stride>=size && a.stride<=256 && a.offset<=a.buffer_view->size &&
                    (a.offset+a.buffer_view->offset)%cgltf_component_size(a.component_type)==0 &&
                    a.stride%cgltf_component_size(a.component_type)==0,"Invalid or sparse accessor "+std::to_string(i));
        }
        require(cgltf_validate(&d)==cgltf_result_success,"Invalid glTF references, dimensions or indices");
        for(size_t i=0;i<d.images_count;i++) {
            auto& image=d.images[i];
            if(image.uri) images.push_back(read(sibling(file,image.uri)));
            else {
                auto* v=image.buffer_view;
                require(v && v->size<=room,"Missing or oversized image");
                room-=v->size;
                auto* b=cgltf_buffer_view_data(v);
                images.emplace_back(b,b+v->size);
            }
        }
    }
};
template<size_t N> std::array<float,N> sample(const cgltf_accessor* a,size_t i) {
    std::array<float,N> v;
    if(!a || i>=a->count || cgltf_num_components(a->type)!=N || !cgltf_accessor_read_float(a,i,v.data(),N) ||
       !std::all_of(v.begin(),v.end(),[](float x){return std::isfinite(x);}))
        throw std::runtime_error("Missing, non-finite or incorrectly sized attribute");
    return v;
}
Vec vector(const cgltf_accessor* a,size_t i) {
    auto v=sample<3>(a,i);
    return {v[0],v[1],v[2]};
}
Vec cross(Vec a,Vec b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
float length2(Vec a) {return a.x*a.x+a.y*a.y+a.z*a.z;}
Vec unit(Vec a) {float v=length2(a);return v>0 ? a*(1/std::sqrt(v)) : Vec{0,1,0};}
void importPrimitive(Asset& out,const cgltf_data& d,Key n,const cgltf_primitive& src,size_t& room,const Asset* base) {
    const auto& node=out.nodes[n];
    require(src.type==cgltf_primitive_type_triangles && !src.targets_count && !src.has_draco_mesh_compression,
            node.name+" needs uncompressed triangles without morph targets");
    Primitive p;
    p.node=n;
    p.material=src.material ? Key(src.material-d.materials)+1 : 0;
    auto attr=[&](cgltf_attribute_type kind){return cgltf_find_accessor(&src,kind,0);};
    auto pos=attr(cgltf_attribute_type_position),norm=attr(cgltf_attribute_type_normal);
    auto uv=attr(cgltf_attribute_type_texcoord),tan=attr(cgltf_attribute_type_tangent);
    auto joints=attr(cgltf_attribute_type_joints),weights=attr(cgltf_attribute_type_weights);
    require(pos && pos->type==cgltf_type_vec3,node.name+" needs POSITION");
    size_t count=src.indices ? src.indices->count : pos->count;
    require(count && count%3==0 && count*4+(sizeof(Vertex)+sizeof(Influence))*pos->count<=room,
            node.name+" invalid triangle count or asset memory budget exceeded");
    room-=count*4+(sizeof(Vertex)+sizeof(Influence))*pos->count;
    if(!uv) {
        auto& material=out.materials[p.material];
        auto check=[&](const Material& m) {
            for(auto id:m.images) require(id==none,node.name+" needs TEXCOORD_0 for material "+m.name);
        };
        check(material);
        // Visual LODs can inherit a texture even when their own source has no images.
        if(base) for(auto& m:base->materials) if(m.name==material.name) {check(m);break;}
    }
    require(!cgltf_find_accessor(&src,cgltf_attribute_type_joints,1) &&
            !cgltf_find_accessor(&src,cgltf_attribute_type_weights,1),node.name+" supports four joint influences");
    require((joints!=nullptr)==(node.skin!=none) && bool(joints)==bool(weights),node.name+" incomplete skin attributes");
    p.vertices.resize(pos->count);
    if(joints) p.influences.resize(pos->count);
    for(size_t i=0;i<pos->count;++i) {
        auto& v=p.vertices[i];
        v.position=vector(pos,i);
        if(norm) v.normal=unit(vector(norm,i));
        if(uv) v.uv=sample<2>(uv,i);
        if(tan) v.tangent=sample<4>(tan,i);
        if(joints) {
            auto j=sample<4>(joints,i),w=sample<4>(weights,i);
            auto& inf=p.influences[i];
            double total=std::accumulate(w.begin(),w.end(),0.);
            if(!(total>0)) throw std::runtime_error(node.name+" zero skin weight");
            double sum=0;
            unsigned previous=0;
            for(int k=0;k<4;k++) {
                if(j[k]<0 || j[k]>=d.skins[node.skin].joints_count || j[k]!=std::floor(j[k]) || w[k]<0)
                    throw std::runtime_error(node.name+" invalid skin index or weight");
                inf.joint[k]=uint16_t(j[k]);
                sum+=w[k];
                unsigned end=unsigned(std::round(sum/total*65535));
                inf.weight[k]=uint16_t(end-previous);
                previous=end;
            }
        }
    }
    p.indices.reserve(count);
    for(size_t i=0;i<count;i+=3) {
        Key ix[3];
        for(int j=0;j<3;++j) {
            size_t id=src.indices ? cgltf_accessor_read_index(src.indices,i+j) : i+j;
            if(id>=pos->count) throw std::runtime_error(node.name+" invalid vertex index");
            ix[j]=Key(id);
        }
        auto& a=p.vertices[ix[0]];
        Vec normal=cross(p.vertices[ix[1]].position-a.position,p.vertices[ix[2]].position-a.position);
        if(length2(normal)<1e-20f) continue;
        for(auto id:ix) {
            p.indices.push_back(id);
            if(!norm) p.vertices[id].normal=p.vertices[id].normal+normal;
        }
    }
    require(!p.indices.empty(),node.name+" contains no usable triangles");
    if(!norm) for(auto& v:p.vertices) v.normal=unit(v.normal);
    if(uv && !tan) {
        // Generate an orthogonal tangent on existing UV seams. Authored
        // tangents take precedence for normal maps with mirrored islands.
        for(size_t i=0;i<p.indices.size();i+=3) {
            auto& a=p.vertices[p.indices[i]];
            auto& b=p.vertices[p.indices[i+1]];
            auto& c=p.vertices[p.indices[i+2]];
            float u=b.uv[0]-a.uv[0],v=b.uv[1]-a.uv[1],s=c.uv[0]-a.uv[0],t=c.uv[1]-a.uv[1];
            float det=u*t-s*v;
            if(std::abs(det)<1e-12f) continue;
            auto dir=((b.position-a.position)*t-(c.position-a.position)*v)*(1/det);
            for(auto* vert:{&a,&b,&c}) {
                auto& q=vert->tangent;
                q[0]+=dir.x;q[1]+=dir.y;q[2]+=dir.z;q[3]=det<0 ? -1.f : 1.f;
            }
        }
        for(auto& v:p.vertices) {
            auto& q=v.tangent;auto n=v.normal;
            Vec t{q[0],q[1],q[2]};
            t=t-n*(n.x*t.x+n.y*t.y+n.z*t.z);
            if(length2(t)<1e-12f) t=cross(n,std::abs(n.y)<.9f ? Vec{0,1,0} : Vec{1,0,0});
            t=unit(t);q={t.x,t.y,t.z,q[3] ? q[3] : 1.f};
        }
    }
    out.levels[0].push_back(std::move(p));
}
Sampler baseSampler(const cgltf_sampler& src) {
    auto wrap=[](cgltf_wrap_mode mode) {
        switch(mode) {
            case cgltf_wrap_mode_repeat:return Wrap::repeat;
            case cgltf_wrap_mode_clamp_to_edge:return Wrap::clamp;
            case cgltf_wrap_mode_mirrored_repeat:return Wrap::mirror;
            default:throw std::runtime_error("Unsupported glTF sampler wrap");
        }
    };
    Sampler sampler{wrap(src.wrap_s),wrap(src.wrap_t)};
    switch(src.min_filter) {
        case cgltf_filter_type_undefined:
        case cgltf_filter_type_linear_mipmap_linear:break;
        case cgltf_filter_type_nearest:sampler.min=Filter::nearest;break;
        case cgltf_filter_type_linear:sampler.min=Filter::linear;break;
        case cgltf_filter_type_nearest_mipmap_nearest:sampler.min=Filter::nearestMipNearest;break;
        case cgltf_filter_type_linear_mipmap_nearest:sampler.min=Filter::linearMipNearest;break;
        case cgltf_filter_type_nearest_mipmap_linear:sampler.min=Filter::nearestMipLinear;break;
        default:throw std::runtime_error("Unsupported glTF sampler minFilter");
    }
    require(!src.mag_filter || src.mag_filter==cgltf_filter_type_linear || src.mag_filter==cgltf_filter_type_nearest,
            "Unsupported glTF sampler magFilter");
    sampler.mag=src.mag_filter==cgltf_filter_type_nearest;
    return sampler;
}
Asset import(Source& source,size_t& room,const Asset* base=nullptr) {
    auto& d=*source.doc;
    Asset a;
    a.images=std::move(source.images);
    a.materials.emplace_back().name="default";
    for(size_t i=0;i<d.materials_count;i++) {
        auto& src=d.materials[i];
        auto& mat=a.materials.emplace_back();
        mat.name=src.name ? src.name : "material"+std::to_string(i);
        auto& pbr=src.pbr_metallic_roughness;
        if(src.has_pbr_metallic_roughness) {
            std::copy_n(pbr.base_color_factor,4,mat.colour.begin());
            mat.metallic=pbr.metallic_factor;
            mat.roughness=pbr.roughness_factor;
        }
        int slot=0;
        for(auto view:{pbr.base_color_texture,src.normal_texture,pbr.metallic_roughness_texture}) {
            if(view.texture) {
                require(view.texture->image && !view.texcoord && !view.has_transform,mat.name+" needs ordinary UV0 textures");
                mat.images[slot]=Key(view.texture->image-d.images);
                if(slot==0 && view.texture->sampler) mat.sampler=baseSampler(*view.texture->sampler);
            }
            slot++;
        }
    }
    std::set<std::string> names;
    const auto* scene=d.scene ? d.scene : d.scenes_count ? d.scenes : nullptr;
    std::vector<bool> roots(d.nodes_count,!scene);
    if(scene) for(size_t i=0;i<scene->nodes_count;i++) roots[scene->nodes[i]-d.nodes]=true;
    for(size_t i=0;i<d.nodes_count;i++) {
        auto& src=d.nodes[i];
        auto& n=a.nodes.emplace_back();
        n.name=src.name && *src.name ? src.name : "node"+std::to_string(i);
        require(names.insert(n.name).second,"Duplicate node "+n.name);
        if(src.parent) n.parent=Key(src.parent-d.nodes);
        if(src.skin) n.skin=Key(src.skin-d.skins);
        auto* root=&src;
        for(unsigned depth=0;root->parent;++depth) {
            require(depth<256,"Excessive hierarchy depth or cycle");
            root=root->parent;
        }
        n.visible=roots[root-d.nodes];
        cgltf_node_transform_local(&src,n.local.data());
        cgltf_node_transform_world(&src,n.world.data());
        if(n.visible && src.mesh)
            for(size_t j=0;j<src.mesh->primitives_count;j++) importPrimitive(a,d,Key(i),src.mesh->primitives[j],room,base);
    }
    require(!a.levels[0].empty(),"No visible mesh in the default scene");
    for(size_t i=0;i<d.skins_count;i++) {
        auto& src=d.skins[i];
        auto& skin=a.skins.emplace_back();
        require(src.joints_count && src.joints_count<=65535 && src.joints_count*sizeof(Matrix)<=room,"Invalid skin size");
        room-=src.joints_count*sizeof(Matrix);
        for(size_t k=0;k<src.joints_count;k++) {
            skin.joints.push_back(Key(src.joints[k]-d.nodes));
            skin.inverseBind.push_back(src.inverse_bind_matrices ? sample<16>(src.inverse_bind_matrices,k)
                : Matrix{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1});
        }
    }
    for(size_t i=0;i<d.animations_count;i++) {
        auto& anim=d.animations[i];
        auto& clip=a.clips.emplace_back();
        clip.name=anim.name ? anim.name : "clip"+std::to_string(i);
        for(size_t j=0;j<anim.channels_count;j++) {
            auto& src=anim.channels[j];
            auto& channel=clip.channels.emplace_back();
            auto* s=src.sampler;
            require(src.target_node && s && s->input && s->output && src.target_path>=1 && src.target_path<=3,
                    clip.name+" needs translation, rotation or scale channels");
            channel.node=Key(src.target_node-d.nodes);
            channel.path=src.target_path;
            channel.interpolation=s->interpolation;
            size_t width=channel.path==2 ? 4 : 3;
            size_t bytes=(s->input->count+s->output->count*width)*sizeof(float);
            require(bytes<=room && cgltf_num_components(s->output->type)==width,"Invalid animation size");
            room-=bytes;
            for(size_t k=0;k<s->input->count;k++) channel.times.push_back(sample<1>(s->input,k)[0]);
            channel.values.resize(width*s->output->count);
            require(cgltf_accessor_unpack_floats(s->output,channel.values.data(),channel.values.size())==
                    channel.values.size(),"Incomplete animation channel");
        }
    }
    return a;
}
// Remap all streams together so UV seams, hard edges and joint bindings survive.
void optimise(Primitive& p) {
    auto& idx=p.indices;
    auto& v=p.vertices;
    auto& weights=p.influences;
    meshopt_Stream streams[]={{v.data(),sizeof(Vertex),sizeof(Vertex)},
                              {weights.data(),sizeof(Influence),sizeof(Influence)}};
    std::vector<Key> remap(v.size());
    auto n=meshopt_generateVertexRemapMulti(remap.data(),idx.data(),idx.size(),v.size(),streams,weights.empty()?1:2);
    auto reorder=[&](size_t size) {
        meshopt_remapIndexBuffer(idx.data(),idx.data(),idx.size(),remap.data());
        meshopt_remapVertexBuffer(v.data(),v.data(),v.size(),sizeof(Vertex),remap.data());
        v.resize(size);
        if(!weights.empty()) {
            meshopt_remapVertexBuffer(weights.data(),weights.data(),weights.size(),sizeof(Influence),remap.data());
            weights.resize(size);
        }
    };
    reorder(n);
    meshopt_optimizeVertexCache(idx.data(),idx.data(),idx.size(),n);
    auto fetched=meshopt_optimizeVertexFetchRemap(remap.data(),idx.data(),idx.size(),n);
    reorder(fetched);
}
void levels(Asset& a,std::array<Source,6>& sources,const Recipe& recipe,size_t& room) {
    for(auto& p:a.levels[0]) optimise(p);
    constexpr float ratios[]={1,.5f,.2f,.06f,.015f,.05f};
    for(int level=1;level<6;level++) {
        auto& dest=a.levels[level];
        if(sources[level].doc) {
            auto manual=import(sources[level],room,level<5?&a:nullptr);
            for(auto& p:manual.levels[0]) {
                auto& src=manual.nodes[p.node];
                auto node=std::find_if(a.nodes.begin(),a.nodes.end(),[&](auto& n){return n.name==src.name;});
                auto mat=std::find_if(a.materials.begin(),a.materials.end(),[&](auto& m){return m.name==manual.materials[p.material].name;});
                require(node!=a.nodes.end() && node->world==src.world && mat!=a.materials.end() &&
                        node->skin==src.skin,"LOD nodes, transforms, skins or materials differ: "+src.name);
                if(src.skin!=none) {
                    auto& left=a.skins[src.skin]; auto& right=manual.skins[src.skin];
                    require(left.inverseBind==right.inverseBind,"LOD bind pose mismatch");
                    for(size_t i=0;i<left.joints.size();i++)
                        require(a.nodes[left.joints[i]].name==manual.nodes[right.joints[i]].name,"LOD joint order mismatch");
                }
                p.node=Key(node-a.nodes.begin()); p.material=Key(mat-a.materials.begin());
                optimise(p);
                dest.push_back(std::move(p));
            }
        } else if(recipe.automatic) {
            int previous=level-1;
            while(previous && a.levels[previous].empty()) --previous;
            auto& prior=a.levels[previous];
            size_t before=0,after=0,spent=0;
            for(auto& p:prior) before+=p.indices.size();
            for(auto& base:a.levels[0]) {
                size_t bytes=base.vertices.size()*(sizeof(Vertex)+sizeof(Influence))+base.indices.size()*4;
                require(bytes<=room,"LOD memory budget exceeded");
                auto& p=dest.emplace_back(base);
                auto& idx=p.indices;
                size_t target=std::max<size_t>(3,size_t(idx.size()/3*ratios[level])*3);
                if(target<idx.size()) {
                    float weights[]={.25f,.25f,.25f,.5f,.5f};
                    auto& v=p.vertices;
                    auto count=meshopt_simplifyWithAttributes(idx.data(),idx.data(),idx.size(),&v.front().position.x,
                        v.size(),sizeof(Vertex),&v.front().normal.x,sizeof(Vertex),weights,5,nullptr,
                        target,recipe.error,meshopt_SimplifyLockBorder);
                    if(count && count<idx.size()) {
                        idx.resize(count);
                        optimise(p);
                    }
                }
                room-=bytes;
                spent+=bytes;
                after+=idx.size();
            }
            // Empty levels reuse the previous range. Avoid carrying copies
            // when seam constraints stop further useful simplification.
            if(after*100>=before*95) {dest.clear();room+=spent;}
        }
    }
}
// TOP2 is little endian. V2 adds one packed base sampler byte per material.
// Counts are checked against both the input and an aggregate allocation budget.
struct Archive {
    Bytes& bytes;
    bool reading;
    size_t offset=0,room=budget*2;
    void block(void* data,size_t n) {
        if(!n) return;
        require(n<=budget-offset,"Oversized TOP2");
        if(reading) {
            require(n<=bytes.size()-offset,"Truncated TOP2");
            std::memcpy(data,bytes.data()+offset,n);
        } else {
            auto p=static_cast<unsigned char*>(data);
            bytes.insert(bytes.end(),p,p+n);
        }
        offset+=n;
    }
    template<class T> void scalar(T& value) {
        static_assert(std::is_trivially_copyable_v<T>);
        block(&value,sizeof(T));
    }
    template<class V> void count(V& v) {
        Key n=Key(v.size());
        scalar(n);
        size_t size=sizeof(typename V::value_type);
        require(n<=room/size && (!reading || n<=bytes.size()-offset),"Invalid TOP2 section size");
        room-=n*size;
        if(reading) v.resize(n);
    }
    template<class V> void array(V& v) {
        static_assert(std::is_trivially_copyable_v<typename V::value_type>);
        count(v); block(v.data(),v.size()*sizeof(typename V::value_type));
    }
    void transfer(Asset& a) {
        static_assert(std::endian::native==std::endian::little && sizeof(Vertex)==48);
        Key magic=0x32504f54,version=1;
        if(!reading && std::any_of(a.materials.begin(),a.materials.end(),
            [](auto& m){return m.sampler.key()!=0;})) version=2;
        scalar(magic);scalar(version);
        require(magic==0x32504f54 && (version==1 || version==2),"Expected TOP2 version 1 or 2");
        count(a.nodes);
        for(auto& n:a.nodes) {
            array(n.name);scalar(n.parent);scalar(n.skin);scalar(n.local);scalar(n.world);
            Key active=n.visible;scalar(active);n.visible=active!=0;
        }
        count(a.materials);
        for(auto& m:a.materials) {
            array(m.name);scalar(m.colour);scalar(m.metallic);scalar(m.roughness);scalar(m.images);
            if(version==2) {
                auto key=m.sampler.key();
                scalar(key);
                m.sampler=Sampler::fromKey(key);
                require(m.sampler.valid() && (!key || m.images[0]!=none),"Invalid TOP2 base sampler");
            }
        }
        count(a.images);
        for(auto& b:a.images) array(b);
        count(a.skins);
        for(auto& s:a.skins) {array(s.joints);array(s.inverseBind);}
        count(a.clips);
        for(auto& clip:a.clips) {
            array(clip.name);count(clip.channels);
            for(auto& c:clip.channels) {
                scalar(c.node);scalar(c.path);scalar(c.interpolation);array(c.times);array(c.values);
            }
        }
        for(auto& level:a.levels) {
            count(level);
            for(auto& p:level) {
                scalar(p.node);scalar(p.material);array(p.vertices);array(p.influences);
                if(p.vertices.size()>65535) array(p.indices);
                else {
                    count(p.indices);
                    std::array<uint16_t,1024> block16;
                    for(size_t start=0;start<p.indices.size();start+=block16.size()) {
                        auto n=std::min(block16.size(),p.indices.size()-start);
                        if(!reading) for(size_t i=0;i<n;i++) block16[i]=uint16_t(p.indices[start+i]);
                        block(block16.data(),n*2);
                        if(reading) std::copy_n(block16.begin(),n,p.indices.begin()+start);
                    }
                }
            }
        }
        Fingerprint sum;
        sum.mix(bytes.data(),offset);
        auto expected=sum.value;
        scalar(expected);
        require(expected==sum.value && offset==bytes.size(),"TOP2 checksum or length mismatch");
    }
};
template<class T> bool finite(const T& v) {
    return std::all_of(v.begin(),v.end(),[](float x){return std::isfinite(x);});
}
void validate(Asset& a) {
    require(!a.levels[0].empty() && a.nodes.size()<=65535,"Missing geometry or excessive node count");
    std::set<std::string> names;
    for(auto& n:a.nodes) {
        require(!n.name.empty() && names.insert(n.name).second && finite(n.local) && finite(n.world) &&
                (n.skin==none || n.skin<a.skins.size()),"Invalid node or transform");
        Key k=n.parent;
        for(int i=0;k!=none;i++) {
            require(k<a.nodes.size() && i<256,"Invalid hierarchy");
            k=a.nodes[k].parent;
        }
    }
    for(auto& m:a.materials) {
        auto fraction=[](float x){return x>=0 && x<=1;};
        require(std::all_of(m.colour.begin(),m.colour.end(),fraction) &&
                fraction(m.metallic) && fraction(m.roughness),"Invalid material");
        for(auto i:m.images) require(i==none || i<a.images.size(),"Invalid texture index");
    }
    for(auto& s:a.skins) {
        require(s.joints.size()==s.inverseBind.size(),"Invalid skin size");
        for(auto j:s.joints) require(j<a.nodes.size(),"Invalid joint");
        for(auto& m:s.inverseBind) require(finite(m),"Invalid bind matrix");
    }
    for(auto& clip:a.clips) for(auto& c:clip.channels) {
        require(c.node<a.nodes.size() && c.path>=1 && c.path<=3 && c.interpolation<=2 &&
            !c.times.empty() && c.times.front()>=0 && finite(c.times) && finite(c.values) &&
            std::adjacent_find(c.times.begin(),c.times.end(),std::greater_equal<>())==c.times.end() &&
            c.times.size()*(c.path==2?4:3)*(c.interpolation==2?3:1)==c.values.size(),"Invalid clip "+clip.name);
    }
    a.low={1e8f,1e8f,1e8f};a.high=a.low*(-1);
    for(auto& level:a.levels) for(auto& p:level) {
        require(p.node<a.nodes.size() && p.material<a.materials.size() &&
                !p.indices.empty() && !(p.indices.size()%3),"Invalid primitive");
        auto& n=a.nodes[p.node];
        require(p.influences.size()==(n.skin==none ? 0 : p.vertices.size()),"Invalid weight count");
        for(auto& influence:p.influences) {
            for(auto j:influence.joint) if(j>=a.skins[n.skin].joints.size()) throw std::runtime_error("Invalid skin joint");
            if(std::accumulate(influence.weight.begin(),influence.weight.end(),0)!=65535)
                throw std::runtime_error("Weights must sum to one");
        }
        for(auto i:p.indices) if(i>=p.vertices.size()) throw std::runtime_error("Invalid TOP2 index");
        for(auto& v:p.vertices) {
            Vec x=point(n.world,v.position);
            if(!(std::abs(x.x)<1e8f && std::abs(x.y)<1e8f && std::abs(x.z)<1e8f &&
                std::isfinite(length2(v.normal)) && finite(v.uv) && finite(v.tangent)))
                throw std::runtime_error("Invalid vertex");
            a.low={std::min(a.low.x,x.x),std::min(a.low.y,x.y),std::min(a.low.z,x.z)};
            a.high={std::max(a.high.x,x.x),std::max(a.high.y,x.y),std::max(a.high.z,x.z)};
        }
    }
}
}
Asset load(const std::filesystem::path& file) {
    auto bytes=readFile(file);
    Asset asset;
    Archive{bytes,true}.transfer(asset);
    validate(asset);
    return asset;
}
Result compile(const Recipe& recipe,const std::filesystem::path& cache) {
    const auto& file=recipe.files[0];
    require(recipe.error>=0 && recipe.error<=1,"LOD error outside 0..1");
    if(file.extension()==".top2") {
        for(int i=1;i<6;i++) require(recipe.files[i].empty(),"TOP2 already includes its LODs");
        return {std::make_shared<Asset>(load(file)),file,true};
    }
    Fingerprint key;
    constexpr Key compilerRevision=2;
    key.mix(&compilerRevision,sizeof(compilerRevision));
    key.mix(&recipe.automatic,sizeof(recipe.automatic)); key.mix(&recipe.error,sizeof(recipe.error));
    size_t room=budget;
    std::array<Source,6> sources;
    for(int i=0;i<6;i++) if(!recipe.files[i].empty()) {
        auto& f=recipe.files[i];
        require(f.extension()==".glb" || f.extension()==".gltf","Expected .glb, .gltf or .top2");
        key.mix(&i,sizeof(i));
        sources[i].open(f,key,room);
    }
    require(sources[0].doc!=nullptr,"Missing source");
    // Preserve cache names for unaffected v1 art. An older compiler discarded
    // sampler intent and could accept a visual override without inherited UVs.
    bool revised=sources[0].doc->samplers_count!=0;
    if(sources[0].doc->images_count) for(int i=1;i<=4 && !revised;i++) if(auto& doc=sources[i].doc) {
        for(size_t j=0;j<doc->meshes_count && !revised;j++) {
            auto& mesh=doc->meshes[j];
            for(size_t p=0;p<mesh.primitives_count;p++)
                if(!cgltf_find_accessor(&mesh.primitives[p],cgltf_attribute_type_texcoord,0)) {revised=true;break;}
        }
    }
    if(revised) {
        constexpr Key materialRevision=1;
        key.mix(&materialRevision,sizeof(materialRevision));
    }
    fs::create_directories(cache);
    auto target=fs::absolute(cache)/(std::to_string(key.value)+".top2");
    if(fs::is_regular_file(target)) {
        try {return {std::make_shared<Asset>(load(target)),target,true};}
        catch(const std::runtime_error&) {} // Rebuild a stale or damaged disposable entry.
    }
    auto asset=std::make_shared<Asset>(import(sources[0],room));
    levels(*asset,sources,recipe,room);
    validate(*asset);
    Bytes bytes;
    Archive{bytes,false}.transfer(*asset);
    static std::atomic<unsigned> serial{};
    auto tmp=target;
    tmp+="."+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"."+std::to_string(serial++)+".tmp";
    try {
        std::ofstream out(tmp,std::ios::binary);
        out.write((const char*)bytes.data(),bytes.size());out.close();
        require(bool(out),"Cannot write model cache");
        std::error_code error;
        fs::rename(tmp,target,error);
        if(error) {
            if(fs::is_regular_file(target) && readFile(target)==bytes) fs::remove(tmp);
            else {fs::remove(target);fs::rename(tmp,target);}
        }
    } catch(...) {std::error_code ec;fs::remove(tmp,ec);throw;}
    return {asset,target,false};
}
}
