// Renderer uses this compute pass for distant regional tree cards. Near
// models, casters and unsupported devices keep SurfaceData's reference path.
// Each renderer owns its descriptors and waits before updating the inputs.
#pragma once
#include <bit>
#include "vulkan_pipeline.hpp"
namespace top::range::gpu {
struct CrownPass {
    using Root=SurfaceData::Root;
    struct Batch {
        Buffer input,poses,commands;
        std::vector<Root> last;
        vk::DescriptorSet set{};
        unsigned count{};
    };
    std::array<Batch,treeGroups-cardStart> batches;
    vk::UniqueDescriptorSetLayout bindings;
    vk::UniquePipelineLayout layout;
    vk::UniqueDescriptorPool pool;
    vk::UniquePipeline pipeline;
    struct Projection { Four eye,forward,right; std::array<uint32_t,4> draw; };
    static constexpr auto compute=vk::ShaderStageFlagBits::eCompute;
    static constexpr auto storage=vk::DescriptorType::eStorageBuffer;
    size_t maxBatches{};
    explicit CrownPass(Pipelines& pipes) {
        auto limits=pipes.host.physical.getProperties().limits;
        maxBatches=std::min<size_t>({limits.maxComputeWorkGroupCount[0],limits.maxDrawIndirectCount,
                                    (limits.maxStorageBufferRange-4095)/(128*sizeof(SurfaceData::Plant))});
        auto d=pipes.d;
        std::array<vk::DescriptorSetLayoutBinding,3> defs;
        for(unsigned i=0;i<3;++i) defs[i]={i,storage,1,compute};
        bindings=d.createDescriptorSetLayoutUnique({{},defs});
        vk::PushConstantRange range(compute,0,sizeof(Projection));
        layout=d.createPipelineLayoutUnique({{},*bindings,range});
        uint32_t n=uint32_t(batches.size());
        vk::DescriptorPoolSize size(storage,3*n);
        pool=d.createDescriptorPoolUnique({{},n,size});
        for(auto& b:batches) b.set=d.allocateDescriptorSets({*pool,*bindings}).front();
        auto shader=pipes.shader("build/crowns.comp.spv");
        vk::PipelineShaderStageCreateInfo stage({},compute,*shader,"main");
        pipeline=d.createComputePipelineUnique(*pipes.host.cache,{{},stage,*layout}).value;
    }
    void prepare(Device& host,vk::CommandBuffer cmd,SurfaceData& scene) {
        auto& view=*scene.lastView;
        using B=vk::BufferUsageFlagBits;
        cmd.bindPipeline(vk::PipelineBindPoint::eCompute,*pipeline);
        for(unsigned i=0;i<batches.size();++i) {
            auto& b=batches[i];
            auto& list=scene.farRoots[i];
            auto& g=scene.groups[cardStart+i];
            b.count=uint32_t((list.size()+63)/64);
            if(!b.count) continue;
            unsigned views=view.pip ? 2 : 1;
            size_t groups=b.count*views;
            b.poses.allocate(host,groups*64*sizeof(SurfaceData::Plant),B::eStorageBuffer|B::eVertexBuffer,true);
            b.commands.allocate(host,groups*sizeof(vk::DrawIndexedIndirectCommand),B::eStorageBuffer|B::eIndirectBuffer,true);
            std::array buffers={*b.input.handle,*b.poses.handle,*b.commands.handle};
            for(unsigned j=0;j<3;++j) {
                vk::DescriptorBufferInfo info(buffers[j],0,VK_WHOLE_SIZE);
                vk::WriteDescriptorSet write(b.set,j,0,1,storage,nullptr,&info);
                host.device.updateDescriptorSets(write,nullptr);
            }
            auto vector=[](Vec a,float w)->Four{return {a.x,a.y,a.z,w};};
            float lens=.62f/view.zoom*std::min(1.f,view.aspect)*(view.pip ? .81f : 1.f);
            Projection p{vector(view.eye,view.aspect),vector(view.forward,!view.pip && view.zoom>1 ? 1.f:0.f),
                         vector(view.right,lens),{uint32_t(list.size()),uint32_t(g.count),uint32_t(g.first),
                                                 std::bit_cast<uint32_t>(scene.lensTreeRange2)}};
            cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute,*layout,0,b.set,nullptr);
            cmd.pushConstants(*layout,compute,0,sizeof(p),&p);
            cmd.dispatch(b.count,views,1);
        }
        using A=vk::AccessFlagBits;
        vk::MemoryBarrier ready(A::eShaderWrite,A::eVertexAttributeRead|A::eIndirectCommandRead);
        cmd.pipelineBarrier(Stage::eComputeShader,Stage::eVertexInput|Stage::eDrawIndirect,{},ready,nullptr,nullptr);
    }
};
}
