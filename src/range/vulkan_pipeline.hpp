// vulkan_frame.hpp uses this file to bind shaders and construct graphics pipelines.
// It uses vulkan_resources.hpp to allocate and upload Vulkan buffers, textures and descriptors.
#pragma once
#include "vulkan_resources.hpp"
#include <deque>
#include <map>

namespace top::range::gpu {
enum class Pass { shadow,gridDepth,gridColour,groundDepth,branches, plants, terrain, sky, solid, fragments, sprites, flash, smoke, weather, resolve, overlay, portrait };
struct Pipelines {
    Device& host;
    vk::Device d;
    vk::UniqueDescriptorSetLayout bindings;
    vk::UniquePipelineLayout layout;
    vk::UniqueShaderModule vertex,fragment,cutout;
    std::map<Pass,vk::UniquePipeline> states;
    vk::UniqueSampler linear,clamp,nearest,compare;
    static constexpr uint32_t draws=320;
    uint32_t stride{},index{};
    std::array<uint32_t,3> start{},current{};
    Params previous{};

    vk::UniqueShaderModule shader(const char* path) {
        std::ifstream file(path,std::ios::binary|std::ios::ate);
        auto length=std::streamoff(file.tellg());
        if(length<=0 || length%4) throw std::runtime_error(std::string("Missing or invalid shader ")+path);
        std::vector<uint32_t> code(length/4);
        if(!file.seekg(0).read(reinterpret_cast<char*>(code.data()),length)) throw std::runtime_error(path);
        return d.createShaderModuleUnique({{},std::size_t(length),code.data()});
    }
    explicit Pipelines(Device& h) : host(h),d(h.device) {
        vertex=shader("build/ridge.vert.spv");
        fragment=shader("build/ridge.frag.spv");
        cutout=shader("build/branches.frag.spv");
        using T=vk::DescriptorType;
        std::array<vk::DescriptorSetLayoutBinding,15> defs;
        defs[0]={0,T::eUniformBuffer,1,vk::ShaderStageFlagBits::eAllGraphics};
        for(uint32_t i=1;i<=9;++i) defs[i]={i,T::eCombinedImageSampler,1,vk::ShaderStageFlagBits::eFragment};
        for(uint32_t i:{12u,13u,14u}) defs[i]={i,T::eCombinedImageSampler,1,vk::ShaderStageFlagBits::eFragment};
        defs[3].stageFlags=vk::ShaderStageFlagBits::eAllGraphics;
        for(uint32_t i:{10u,11u}) defs[i]={i,T::eUniformBuffer,1,vk::ShaderStageFlagBits::eAllGraphics};
        bindings=d.createDescriptorSetLayoutUnique({{},defs});
        vk::PushConstantRange grid(vk::ShaderStageFlagBits::eVertex,0,sizeof(Four));
        layout=d.createPipelineLayoutUnique({{},*bindings,grid});
        auto alignment=h.physical.getProperties().limits.minUniformBufferOffsetAlignment;
        for(unsigned i=0;i<3;++i) {
            start[i]=stride;
            stride+=uint32_t((paramBytes[i]+alignment-1)/alignment*alignment);
        }
        addPage();
        vk::SamplerCreateInfo info;
        info.magFilter=info.minFilter=vk::Filter::eLinear;
        info.mipmapMode=vk::SamplerMipmapMode::eLinear;
        info.maxLod=VK_LOD_CLAMP_NONE; // Each image view bounds its own mip chain.
        linear=d.createSamplerUnique(info);
        info.addressModeU=info.addressModeV=info.addressModeW=vk::SamplerAddressMode::eClampToEdge;
        info.maxLod=0;
        clamp=d.createSamplerUnique(info);
        info.compareEnable=true;
        info.compareOp=vk::CompareOp::eLessOrEqual;
        compare=d.createSamplerUnique(info);
        info.compareEnable=false;
        info.magFilter=info.minFilter=vk::Filter::eNearest;
        info.mipmapMode=vk::SamplerMipmapMode::eNearest;
        nearest=d.createSamplerUnique(info);
    }
    vk::Pipeline pipeline(Pass pass) {
        auto& state=states[pass];
        if(state) return *state;
        ++workStats.pipelineBuilds;
        bool grid=pass==Pass::gridDepth || pass==Pass::gridColour;
        bool ground=grid || pass==Pass::terrain || pass==Pass::groundDepth;
        bool shadow=pass==Pass::gridDepth || pass==Pass::shadow || pass==Pass::groundDepth || pass==Pass::branches;
        bool plant=pass==Pass::plants || pass==Pass::branches;
        bool test=ground || plant || shadow || pass==Pass::solid || pass==Pass::portrait;
        bool sprite=pass==Pass::sprites;
        bool blend=sprite || pass==Pass::flash || pass==Pass::smoke || pass==Pass::overlay;
        auto format=pass==Pass::resolve || pass==Pass::overlay || pass==Pass::portrait ? rgba : hdr;
        vk::PipelineRenderingCreateInfo render;
        if(!shadow) render.setColorAttachmentFormats(format);
        if(pass!=Pass::weather) render.depthAttachmentFormat=depth;
        vk::PipelineShaderStageCreateInfo stages[]={
            {{},vk::ShaderStageFlagBits::eVertex,*vertex,"main"},
            {{},vk::ShaderStageFlagBits::eFragment,pass==Pass::branches ? *cutout : *fragment,"main"}};
        // Compile the two high-volume families from the common material source.
        uint32_t family=ground ? 1 : pass==Pass::plants ? 2 :
                        (pass==Pass::weather || pass==Pass::smoke) ? 3 : 0;
        vk::SpecializationMapEntry field(0,0,sizeof(family));
        vk::SpecializationInfo info(1,&field,sizeof(family),&family);
        if(family) stages[1].pSpecializationInfo=&info;
        // Unused inputs read a single zero record with zero stride.
        bool mesh=test;
        test|=pass==Pass::fragments;
        std::array<vk::VertexInputBindingDescription,2> inputs={
            vk::VertexInputBindingDescription(0,mesh ? sizeof(SurfaceData::LitVertex):0,vk::VertexInputRate::eVertex),
            vk::VertexInputBindingDescription(1,plant ? sizeof(SurfaceData::Plant) : sizeof(ParticleSprite),vk::VertexInputRate::eInstance)};
        static_assert(sizeof(SurfaceData::LitVertex)==52 && sizeof(ParticleSprite)==60);
        constexpr uint32_t offsets[]={0,12,24,28,0,12,24,36,48,40};
        std::array<vk::VertexInputAttributeDescription,10> attrs;
        for(uint32_t i=0;i<10;++i)
            attrs[i]={i,uint32_t(i>=4 && i<9),i==2 ? Format::eR32Sfloat:Format::eR32G32B32Sfloat,plant && (i==7 || i==8) ? 0u : offsets[i]};
        // Packed ground uses the same 40-byte material record with a
        // two-component octahedral normal. Other meshes stay unchanged.
        uint32_t packed=grid ? 2u : unsigned(ground);
        vk::SpecializationMapEntry vertexField(1,0,sizeof(packed));
        vk::SpecializationInfo vertexInfo(1,&vertexField,sizeof(packed),&packed);
        if(ground) {
            stages[0].pSpecializationInfo=&vertexInfo;
            inputs[0].stride=grid ? 24 : 44;
            if(grid) {
                attrs[0].format=Format::eR32Sfloat;
                attrs[1].offset=4;
                attrs[2].offset=16;
                attrs[3].offset=4;
                attrs[9].offset=20;
            }
            attrs[9].format=Format::eR16G16Snorm;
        }
        vk::PipelineVertexInputStateCreateInfo vi({},inputs,attrs);
        vk::PipelineInputAssemblyStateCreateInfo ia({},vk::PrimitiveTopology::eTriangleList);
        vk::PipelineViewportStateCreateInfo viewport({},1,nullptr,1,nullptr);
        vk::PipelineRasterizationStateCreateInfo raster;
        raster.lineWidth=1;
        vk::PipelineMultisampleStateCreateInfo samples;
        vk::PipelineDepthStencilStateCreateInfo ds({},test||sprite||pass==Pass::flash,test,shadow || pass==Pass::portrait ? vk::CompareOp::eLess : vk::CompareOp::eGreater);
        using B=vk::BlendFactor;
        vk::PipelineColorBlendAttachmentState attachment(blend,pass==Pass::smoke ? B::eOne:B::eSrcAlpha,
            B::eOneMinusSrcAlpha,vk::BlendOp::eAdd,B::eOne,B::eOneMinusSrcAlpha,vk::BlendOp::eAdd,vk::ColorComponentFlags(15));
        vk::PipelineColorBlendStateCreateInfo colour;
        if(!shadow) colour.setAttachments(attachment);
        std::array dynamic={vk::DynamicState::eViewport,vk::DynamicState::eScissor};
        vk::PipelineDynamicStateCreateInfo dyn({},dynamic);
        vk::GraphicsPipelineCreateInfo ci({},shadow && !plant ? 1:2,stages,&vi,&ia,nullptr,&viewport,&raster,&samples,&ds,&colour,&dyn,*layout);
        ci.pNext=&render;
        state=d.createGraphicsPipelineUnique(*host.cache,ci).value;
        return *state;
    }
    // FrameCommands waits on its fence before reusing these slots. Uniform
    // contents change independently of the texture bindings.
    struct Slot {
        vk::DescriptorSet set;
        std::array<uint64_t,12> images{};
        std::array<uint32_t,3> offsets{};
        bool linearResolve{};
        vk::Sampler sheet{};
    };
    // A mod can need more bindings than a stock frame. Keep the original
    // first page and reuse overflow pages after the frame fence. Previously
    // recorded draws keep their original uniform buffer and descriptors.
    struct Page {
        vk::UniqueDescriptorPool pool;
        Buffer params;
        std::array<Slot,draws> slots{};
    };
    std::deque<Page> pages;
    void addPage() {
        using T=vk::DescriptorType;
        auto& page=pages.emplace_back();
        std::array sizes={vk::DescriptorPoolSize(T::eUniformBuffer,3*draws),vk::DescriptorPoolSize(T::eCombinedImageSampler,12*draws)};
        page.pool=d.createDescriptorPoolUnique({{},draws,sizes});
        page.params.allocate(host,stride*draws,vk::BufferUsageFlagBits::eUniformBuffer);
    }
    void reset() { index=0; }
    void bind(vk::CommandBuffer cmd,Pass pass,const Params& values,const std::array<Image*,12>& maps,vk::Sampler sheet={}) {
        auto page=index/draws,local=index%draws;
        if(page==pages.size()) addPage();
        auto& [pool,params,slots]=pages[page];
        auto& slot=slots[local];
        uint32_t src=0;
        for(unsigned i=0;i<3;++i) {
            auto data=reinterpret_cast<const Byte*>(&values)+src;
            auto old=reinterpret_cast<Byte*>(&previous)+src;
            auto bytes=paramBytes[i];
            if(!local || std::memcmp(old,data,bytes)!=0) {
                current[i]=local*stride+start[i];
                std::memcpy(old,data,bytes);
                std::memcpy(static_cast<Byte*>(params.mapped)+current[i],data,bytes);
                workStats.uniformWrites+=bytes;
            }
            src+=bytes;
        }
        ++index;
        std::array<uint64_t,12> images;
        for(size_t i=0;i<images.size();++i) images[i]=maps[i]->generation;
        bool linearResolve=values.mode==18 || values.mode==21;
        if(!slot.set || slot.offsets!=current || images!=slot.images || slot.linearResolve!=linearResolve || slot.sheet!=sheet) {
            if(!slot.set) slot.set=d.allocateDescriptorSets({*pool,*bindings}).front();
            slot.images=images;
            slot.linearResolve=linearResolve;
            slot.sheet=sheet;
            auto set=slot.set;
            slot.offsets=current;
            std::array<vk::DescriptorBufferInfo,3> blocks;
            std::array<vk::WriteDescriptorSet,15> writes;
            for(unsigned i=0;i<3;++i) {
                unsigned binding=i ? i+9 : 0;
                blocks[i]=vk::DescriptorBufferInfo(*params.handle,current[i],paramBytes[i]);
                writes[binding]={set,binding,0,1,vk::DescriptorType::eUniformBuffer,nullptr,&blocks[i]};
            }
            std::array<vk::DescriptorImageInfo,12> textures;
            vk::Sampler samplers[]={*compare,sheet ? sheet : *clamp,*nearest,*linear,*linear,*linear,*linear,linearResolve ? *clamp : *nearest,*linear,*linear,*clamp,*clamp};
            for(uint32_t i=0;i<textures.size();++i) {
                textures[i]={samplers[i],*maps[i]->view,read};
                unsigned binding=i>=9 ? i+3 : i+1;
                writes[binding]={set,binding,0,1,vk::DescriptorType::eCombinedImageSampler,&textures[i]};
            }
            d.updateDescriptorSets(writes,nullptr);
        }
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics,pipeline(pass));
        cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics,*layout,0,slot.set,nullptr);
    }
};
} // namespace top::range::gpu
