// vulkan_frame.hpp uses this file to bind shaders and construct graphics pipelines.
// It uses vulkan_resources.hpp to allocate and upload Vulkan buffers, textures and descriptors.
#pragma once
#include "vulkan_resources.hpp"
#include <map>

namespace top::range::gpu {
enum class Pass { shadow,branches, sky, solid, sprites, flash, smoke, resolve, overlay, portrait };
struct Pipelines {
    Device& host;
    vk::Device d;
    vk::UniqueDescriptorSetLayout bindings;
    vk::UniquePipelineLayout layout;
    vk::UniqueShaderModule vertex,fragment,cutout;
    std::map<Pass,vk::UniquePipeline> states;
    vk::UniqueSampler linear,clamp,nearest,compare;
    static constexpr uint32_t draws=320;
    vk::UniqueDescriptorPool pool;
    Buffer params;
    uint32_t stride{},index{};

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
        std::array<vk::DescriptorSetLayoutBinding,10> defs;
        defs[0]={0,T::eUniformBuffer,1,vk::ShaderStageFlagBits::eAllGraphics};
        for(uint32_t i=1;i<defs.size();++i) defs[i]={i,T::eCombinedImageSampler,1,vk::ShaderStageFlagBits::eFragment};
        bindings=d.createDescriptorSetLayoutUnique({{},defs});
        layout=d.createPipelineLayoutUnique({{},*bindings});
        std::array sizes={vk::DescriptorPoolSize(T::eUniformBuffer,draws),vk::DescriptorPoolSize(T::eCombinedImageSampler,9*draws)};
        pool=d.createDescriptorPoolUnique({{},draws,sizes});
        auto alignment=h.physical.getProperties().limits.minUniformBufferOffsetAlignment;
        stride=uint32_t((sizeof(Params)+alignment-1)/alignment*alignment);
        params.allocate(h,stride*draws,vk::BufferUsageFlagBits::eUniformBuffer);
        vk::SamplerCreateInfo info;
        info.magFilter=info.minFilter=vk::Filter::eLinear;
        info.mipmapMode=vk::SamplerMipmapMode::eLinear;
        info.maxLod=10; // Up to a 1024-square terrain layer.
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
        bool shadow=pass==Pass::shadow || pass==Pass::branches;
        bool test=shadow || pass==Pass::solid || pass==Pass::portrait;
        bool sprite=pass==Pass::sprites;
        bool blend=sprite || pass==Pass::flash || pass==Pass::smoke || pass==Pass::overlay;
        auto format=pass==Pass::resolve || pass==Pass::overlay || pass==Pass::portrait ? rgba : hdr;
        vk::PipelineRenderingCreateInfo render;
        if(!shadow) render.setColorAttachmentFormats(format);
        render.depthAttachmentFormat=depth;
        vk::PipelineShaderStageCreateInfo stages[]={
            {{},vk::ShaderStageFlagBits::eVertex,*vertex,"main"},
            {{},vk::ShaderStageFlagBits::eFragment,pass==Pass::branches ? *cutout : *fragment,"main"}};
        // Unused inputs read a single zero record with zero stride.
        bool mesh=test;
        std::array<vk::VertexInputBindingDescription,2> inputs={
            vk::VertexInputBindingDescription(0,mesh ? sizeof(SurfaceData::LitVertex):0,vk::VertexInputRate::eVertex),
            vk::VertexInputBindingDescription(1,sizeof(ParticleSprite),vk::VertexInputRate::eInstance)};
        static_assert(sizeof(SurfaceData::LitVertex)==52 && sizeof(ParticleSprite)==60);
        constexpr uint32_t offsets[]={0,12,24,28,0,12,24,36,48,40};
        std::array<vk::VertexInputAttributeDescription,10> attrs;
        for(uint32_t i=0;i<10;++i)
            attrs[i]={i,uint32_t(i>=4 && i<9),i==2 ? Format::eR32Sfloat:Format::eR32G32B32Sfloat,offsets[i]};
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
        vk::GraphicsPipelineCreateInfo ci({},pass==Pass::shadow?1:2,stages,&vi,&ia,nullptr,&viewport,&raster,&samples,&ds,&colour,&dyn,*layout);
        ci.pNext=&render;
        state=d.createGraphicsPipelineUnique(*host.cache,ci).value;
        return *state;
    }
    void reset() { d.resetDescriptorPool(*pool); index=0; }
    void bind(vk::CommandBuffer cmd,Pass pass,const Params& values,const std::array<Image*,9>& maps) {
        if(index>=draws) throw std::runtime_error("Range Vulkan draw capacity exceeded");
        uint32_t offset=index++*stride;
        std::memcpy(static_cast<Byte*>(params.mapped)+offset,&values,sizeof(values));
        auto set=d.allocateDescriptorSets({*pool,*bindings}).front();
        vk::DescriptorBufferInfo block(*params.handle,offset,sizeof(Params));
        std::array<vk::WriteDescriptorSet,10> writes;
        writes[0]={set,0,0,1,vk::DescriptorType::eUniformBuffer,nullptr,&block};
        std::array<vk::DescriptorImageInfo,9> textures;
        vk::Sampler samplers[]={*compare,*clamp,*nearest,*linear,*clamp,*linear,*linear,values.mode==18 ? *clamp : *nearest,*linear};
        for(uint32_t i=0;i<9;++i) {
            textures[i]={samplers[i],*maps[i]->view,read};
            writes[i+1]={set,i+1,0,1,vk::DescriptorType::eCombinedImageSampler,&textures[i]};
        }
        d.updateDescriptorSets(writes,nullptr);
        cmd.bindPipeline(vk::PipelineBindPoint::eGraphics,pipeline(pass));
        cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics,*layout,0,set,nullptr);
    }
};
} // namespace top::range::gpu
