// vulkan_renderer.hpp uses this file to record and synchronise Vulkan frame work.
// It uses vulkan_pipeline.hpp to bind shaders and construct graphics pipelines.
#pragma once
#include "vulkan_pipeline.hpp"

namespace top::range::gpu {
// One fenced frame owns its command storage, descriptors and transfer
// sources until submission completes. Present semaphores follow images.
class FrameCommands {
protected:
    Device& host;
    vk::Device d;
    Pipelines pipes;
    vk::UniqueCommandPool pool;
    vk::CommandBuffer cmd;
    vk::UniqueSemaphore acquired;
    vk::UniqueFence fence;
    vk::UniqueQueryPool timer;
    vk::UniqueQueryPool worldTimer,statistics;
    unsigned sections{};
    std::array<double,4> worldMs{};
    std::array<uint64_t,8> invocations{};
    // Slots 0..7 time the world. Each projection needs at most four
    // additional boundaries for depth, weather and local smoke combined.
    static constexpr unsigned volumeBase=8,worldSlots=volumeBase+8;
    unsigned volumeTicks{};
    std::array<int,6> volumeEnds{};
    std::array<double,6> volumeMs{-1,-1,-1,-1,-1,-1};
    int volumeMark() {
        if(!worldTimer || !marks) return 0;
        cmd.writeTimestamp(Stage::eBottomOfPipe,*worldTimer,volumeBase+volumeTicks);
        return int(volumeTicks++);
    }
    void readVolumes() {
        volumeMs.fill(-1);
        if(!worldTimer || !marks) return;
        uint64_t ticks[worldSlots-volumeBase]{};
        if(volumeTicks && d.getQueryPoolResults(*worldTimer,volumeBase,volumeTicks,sizeof(ticks),ticks,
            sizeof(uint64_t),vk::QueryResultFlagBits::e64)!=vk::Result::eSuccess) return;
        for(unsigned i=0;i<volumeEnds.size();++i) {
            int end=volumeEnds[i];
            if(end<0) continue; // No projection.
            volumeMs[i]=end==0 ? 0. : double((ticks[end]-ticks[end-1]) & (UINT64_MAX>>(64-timerBits)))*period;
        }
    }
    void worldBegin() {
        if(!worldTimer && !statistics) return;
        if(worldTimer) cmd.writeTimestamp(Stage::eBottomOfPipe,*worldTimer,2*sections);
        if(statistics) cmd.beginQuery(*statistics,sections,{});
    }
    void worldEnd() {
        if(!worldTimer && !statistics) return;
        if(statistics) cmd.endQuery(*statistics,sections);
        if(worldTimer) cmd.writeTimestamp(Stage::eBottomOfPipe,*worldTimer,2*sections+1);
        ++sections;
    }
    uint32_t timerBits{};
    double lastGpu=-1,period{};
    uint64_t submittedFrame{};
    std::array<double,6> passTimes{};
    uint32_t marks{};
    void mark() {
        if(marks && marks<7) cmd.writeTimestamp(Stage::eBottomOfPipe,*timer,marks++);
    }
    bool budget{};
    double deviceMiB() const {
        if(!budget) return -1;
        vk::PhysicalDeviceMemoryBudgetPropertiesEXT b;
        vk::PhysicalDeviceMemoryProperties2 info;
        info.pNext=&b;
        host.physical.getMemoryProperties2(&info);
        double bytes=0;
        for(unsigned i=0;i<info.memoryProperties.memoryHeapCount;++i)
            if(info.memoryProperties.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal)
                bytes+=double(b.heapUsage[i]);
        return bytes/1048576.;
    }
    bool recording{},pending{},rendering{};
    std::vector<Buffer> transfers;
    std::size_t transferCount{};
    // One fenced upload arena per renderer. Coalesce page copies into
    // reusable source blocks and publish them with one vertex input barrier.
    std::vector<Buffer> blocks;
    size_t block{},used{};
    bool copying{};
    void resident(Buffer& target,const void* data,size_t bytes,size_t total,size_t offset=0,vk::BufferUsageFlags usage=vk::BufferUsageFlagBits::eVertexBuffer) {
        if(!bytes) return;
        ScopeTime timer{workStats.uploads};
        using B=vk::BufferUsageFlagBits;
        auto capacity=(total+4095)&~size_t(4095);
        if(!host.discrete) {
            target.allocate(host,capacity,usage);
            target.write(data,bytes,offset);
            return;
        }
        target.allocate(host,capacity,usage|B::eTransferDst,true);
        if(used && used+bytes>blocks[block].capacity) { ++block; used=0; }
        if(block==blocks.size()) blocks.emplace_back();
        auto& source=blocks[block];
        source.allocate(host,std::max<size_t>(bytes,1<<20),B::eTransferSrc);
        source.write(data,bytes,used);
        cmd.copyBuffer(*source.handle,*target.handle,vk::BufferCopy(used,offset,bytes));
        workStats.deviceCopies+=bytes;
        used+=bytes;
        copying=true;
    }
    void publishCopies() {
        if(!copying) return;
        auto target=vk::PipelineStageFlags(Stage::eVertexInput);
        auto access=vk::AccessFlags(vk::AccessFlagBits::eVertexAttributeRead);
        if(host.indirect) {
            target|=Stage::eComputeShader;
            access|=vk::AccessFlagBits::eShaderRead;
        }
        vk::MemoryBarrier barrier(vk::AccessFlagBits::eTransferWrite,access);
        cmd.pipelineBarrier(Stage::eTransfer,target,{},barrier,nullptr,nullptr);
        copying=false;
    }
    Image colour,scene,z,opaque;
    Buffer readback;
    vk::Extent2D size;

    explicit FrameCommands(Device& h):host(h),d(h.device),pipes(h) {
        pool=d.createCommandPoolUnique({{},h.family});
        cmd=d.allocateCommandBuffers({*pool,vk::CommandBufferLevel::ePrimary,1}).front();
        fence=d.createFenceUnique({});
        period=h.physical.getProperties().limits.timestampPeriod/1e6;
        if(h.surface) acquired=d.createSemaphoreUnique({});
        timerBits=h.physical.getQueueFamilyProperties()[h.family].timestampValidBits;
        if(h.measureWorld) {
            if(timerBits) worldTimer=d.createQueryPoolUnique({{},vk::QueryType::eTimestamp,worldSlots});
            using P=vk::QueryPipelineStatisticFlagBits;
            if(h.physical.getFeatures().pipelineStatisticsQuery)
                statistics=d.createQueryPoolUnique({{},vk::QueryType::ePipelineStatistics,4,
                            P::eVertexShaderInvocations|P::eFragmentShaderInvocations});
        }
        if(timerBits) timer=d.createQueryPoolUnique({{},vk::QueryType::eTimestamp,7});
        for(auto& ext:h.physical.enumerateDeviceExtensionProperties())
            if(std::string_view(ext.extensionName.data())=="VK_EXT_memory_budget") budget=true;
    }
    void wait() {
        lastGpu=-1;
        if(pending) {
            auto before=profileStart();
            if(profiling && d.getFenceStatus(*fence)==vk::Result::eSuccess) ++workStats.fenceReady;
            else if(d.waitForFences(*fence,true,UINT64_MAX)!=vk::Result::eSuccess)
                throw std::runtime_error("Vulkan frame wait failed");
            workStats.wait+=millisecondsSince(before);
            if(profiling && timer && marks==7) {
                uint64_t stamp[7]{};
                if(d.getQueryPoolResults(*timer,0,7,sizeof(stamp),stamp,sizeof(uint64_t),vk::QueryResultFlagBits::e64)==vk::Result::eSuccess) {
                    auto ticks=(stamp[6]-stamp[0]) & (UINT64_MAX>>(64-timerBits));
                    lastGpu=double(ticks)*period;
                    workStats.gpuFrame=submittedFrame;
                    for(size_t i=0;i<passTimes.size();++i) passTimes[i]=double((stamp[i+1]-stamp[i]) &
                        (UINT64_MAX>>(64-timerBits)))*period;
                }
            }
            if(worldTimer) readVolumes();
            if(sections) {
                worldMs.fill(-1);
                invocations.fill(0);
                uint64_t ticks[8]{};
                if(worldTimer && d.getQueryPoolResults(*worldTimer,0,2*sections,sizeof(ticks),ticks,8,
                        vk::QueryResultFlagBits::e64)==vk::Result::eSuccess)
                    for(unsigned i=0;i<sections;++i)
                        worldMs[i]=double((ticks[2*i+1]-ticks[2*i]) & (UINT64_MAX>>(64-timerBits)))*period;
                if(statistics && d.getQueryPoolResults(*statistics,0,sections,sizeof(invocations),invocations.data(),
                        16,vk::QueryResultFlagBits::e64)!=vk::Result::eSuccess) invocations.fill(0);
                sections=0;
            }
            d.resetFences(*fence);
            pending=false;
        }
    }
    void start() {
        if(recording) submit();
        wait();
        d.resetCommandPool(*pool);
        pipes.reset();
        if(!blocks.empty() && block+1<blocks.size()) blocks.resize(block+1);
        block=used=0;
        transferCount=0;
        cmd.begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
        // The common vertex shader statically references the lattice
        // origin even in non-grid specialisations (Vulkan maintenance4 off).
        constexpr Four origin{0,0,1,16};
        cmd.pushConstants(*pipes.layout,vk::ShaderStageFlagBits::eVertex,0,sizeof(origin),origin.data());
        if(worldTimer) {
            volumeTicks=0;
            volumeEnds.fill(-1);
            cmd.resetQueryPool(*worldTimer,0,worldSlots);
        }
        if(statistics) cmd.resetQueryPool(*statistics,0,4);
        marks=0;
        if(profiling && timer) {
            marks=1;
            cmd.resetQueryPool(*timer,0,7);
            cmd.writeTimestamp(Stage::eTopOfPipe,*timer,0);
        }
        recording=true;
    }
    void endPass() {
        if(rendering) cmd.endRendering();
        rendering=false;
    }
    void submit(vk::Semaphore signal={}) {
        endPass();
        mark();
        submittedFrame=workStats.frame;
        cmd.end();
        vk::SubmitInfo work;
        work.setCommandBuffers(cmd);
        vk::PipelineStageFlags stage=Stage::eTransfer;
        if(signal) work.setWaitSemaphores(*acquired).setWaitDstStageMask(stage).setSignalSemaphores(signal);
        {
            ScopeTime timerScope{workStats.submit};
            host.queue.submit(work,*fence);
            workStats.submitted=true;
        }
        pending=true;
        recording=false;
    }
    void upload(Image& image,const void* data,std::size_t bytes,bool mipChain=false) {
        endPass();
        if(transferCount==transfers.size()) transfers.emplace_back();
        auto& b=transfers[transferCount++];
        b.upload(host,data,bytes,vk::BufferUsageFlagBits::eTransferSrc);
        workStats.deviceCopies+=bytes;
        image.upload(cmd,*b.handle,mipChain);
    }
    void targets(uint32_t w,uint32_t h) {
        if(size==vk::Extent2D(w,h)) return;
        size=vk::Extent2D(w,h);
        colour.create(host,rgba,w,h,Usage::eColorAttachment|Usage::eTransferSrc);
        scene.create(host,hdr,w,h,Usage::eColorAttachment);
        z.create(host,depth,w,h,Usage::eDepthStencilAttachment|Usage::eTransferSrc);
        opaque.create(host,depth,w,h);
        opaque.change(cmd,read);
    }
    void beginPass(vk::Extent2D area,vk::ImageView depthView,Image* target=nullptr,bool clear=true,bool retainDepth=false) {
        endPass();
        vk::RenderingAttachmentInfo ds(depthView,depthTarget),out;
        ds.loadOp=clear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad;
        ds.storeOp=vk::AttachmentStoreOp::eStore;
        ds.clearValue.depthStencil=vk::ClearDepthStencilValue(target ? 0.f : 1.f,0);
        vk::Rect2D rect({},area);
        vk::RenderingInfo info({},rect,1);
        if(depthView) info.pDepthAttachment=&ds;
        if(target) {
            target->change(cmd,colourTarget);
            if(depthView) z.change(cmd,depthTarget);
            out.imageView=*target->view;
            out.imageLayout=colourTarget;
            out.loadOp=depthView ? ds.loadOp : vk::AttachmentLoadOp::eDontCare;
            out.storeOp=vk::AttachmentStoreOp::eStore;
            info.setColorAttachments(out);
        }
        if(retainDepth) ds.loadOp=vk::AttachmentLoadOp::eLoad;
        cmd.beginRendering(info);
        cmd.setViewport(0,vk::Viewport(0,0,float(area.width),float(area.height),0,1));
        cmd.setScissor(0,rect);
        rendering=true;
    }
    void clearDepth(float value=0) {
        cmd.clearAttachments(vk::ClearAttachment(Aspect::eDepth,0,vk::ClearDepthStencilValue(value,0)),
                             vk::ClearRect({{},size},0,1));
    }
    // Reversed depth. Block only fully covered pixels in the primary
    // projection. The second view restores its own padded rectangle to zero.
    void opticDepth(float radius,bool block) {
        float cx=size.width*.5f,cy=size.height*.5f;
        std::array<vk::ClearRect,16> strips;
        unsigned count=0;
        if(block) {
            float r=radius-2;
            if(r<2) return;
            int low=int(std::ceil(cy-r)),height=int(std::floor(cy+r))-low;
            for(int i=0;i<16;++i) {
                int y=low+height*i/16,end=low+height*(i+1)/16;
                float dy=std::max(cy-y,end-cy);
                int x=int(std::ceil(cx-std::sqrt(std::max(0.f,r*r-dy*dy))));
                if(end>y && 2*x<int(size.width))
                    strips[count++]=vk::ClearRect({{x,y},{size.width-2*x,unsigned(end-y)}},0,1);
            }
        } else {
            int x=std::max(0,int(cx-radius)-1),y=std::max(0,int(cy-radius)-1);
            strips[count++]=vk::ClearRect({{x,y},{size.width-2*x,size.height-2*y}},0,1);
        }
        if(count) cmd.clearAttachments(vk::ClearAttachment(Aspect::eDepth,0,
            vk::ClearDepthStencilValue(block ? 1.f : 0.f,0)),vk::ArrayProxy<const vk::ClearRect>(count,strips.data()));
    }
    void copyDepth(vk::Rect2D area) {
        endPass();
        z.change(cmd,src);
        opaque.change(cmd,dst);
        vk::ImageSubresourceLayers plane(Aspect::eDepth,0,0,1);
        vk::Offset3D offset(area.offset.x,area.offset.y,0);
        vk::Extent3D extent(area.extent.width,area.extent.height,1);
        cmd.copyImage(*z.handle,src,*opaque.handle,dst,vk::ImageCopy(plane,offset,plane,offset,extent));
        opaque.change(cmd,read);
    }
public:
    std::vector<Byte> capture(int w,int h,Image* composed=nullptr) {
        Image& output=composed ? *composed : colour;
        if(output.extent.width!=uint32_t(w) || output.extent.height!=uint32_t(h)) throw std::runtime_error("Vulkan capture dimensions");
        if(!recording) start();
        endPass();
        output.change(cmd,src);
        std::vector<Byte> pixels(std::size_t(w)*h*4);
        readback.allocate(host,pixels.size(),vk::BufferUsageFlagBits::eTransferDst);
        cmd.copyImageToBuffer(*output.handle,src,*readback.handle,
            vk::BufferImageCopy(0,0,0,{Aspect::eColor,0,0,1},{},output.extent));
        submit();
        wait();
        std::memcpy(pixels.data(),readback.mapped,pixels.size());
        return pixels;
    }
    void present(int width,int height,int x,int y,Image* composed=nullptr) {
        Image& output=composed ? *composed : colour;
        if(!recording) return;
        endPass();
        workStats.mode=host.modeName();
        if(host.offscreen) { submit(); return; }
        vk::Extent2D requested(width,height);
        if((!host.chain || requested!=host.extent) && !host.resize(requested)) { submit(); return; }
        uint32_t i{};
        auto before=profileStart();
        auto r=d.acquireNextImageKHR(*host.chain,UINT64_MAX,*acquired,{},&i);
        workStats.acquire=millisecondsSince(before);
        if(r==vk::Result::eErrorOutOfDateKHR) { host.extent=vk::Extent2D{}; submit(); return; }
        if(r!=vk::Result::eSuccess && r!=vk::Result::eSuboptimalKHR) throw std::runtime_error("Cannot acquire Vulkan window");
        auto window=host.images[i];
        output.change(cmd,src);
        vk::ImageSubresourceRange range(Aspect::eColor,0,1,0,1);
        transition(cmd,window,range,Layout::eUndefined,dst);
        vk::ImageSubresourceLayers plane(Aspect::eColor,0,0,1);
        if(requested!=host.extent) x=y=0;
        if(x || y) {
            cmd.clearColorImage(window,dst,vk::ClearColorValue(std::array<float,4>{0,0,0,1}),range);
            transition(cmd,window,range,dst,dst);
        }
        vk::ImageBlit blit(plane,{vk::Offset3D{},vk::Offset3D(output.extent.width,output.extent.height,1)},plane,
            {vk::Offset3D(x,host.extent.height-y,0),vk::Offset3D(host.extent.width-x,y,1)});
        cmd.blitImage(*output.handle,src,window,dst,blit,vk::Filter::eLinear);
        transition(cmd,window,range,dst,Layout::ePresentSrcKHR);
        submit(*host.ready[i]);
        vk::PresentInfoKHR presentInfo(1,&*host.ready[i],1,&*host.chain,&i);
        VkPresentTimeGOOGLE time{uint32_t(workStats.frame),0};
        VkPresentTimesInfoGOOGLE info{VK_STRUCTURE_TYPE_PRESENT_TIMES_INFO_GOOGLE,nullptr,1,&time};
        if(host.measureWorld && host.past) presentInfo.pNext=&info;
        before=profileStart();
        auto result=host.queue.presentKHR(&presentInfo);
        workStats.present=millisecondsSince(before);
        workStats.presented=result==vk::Result::eSuccess || result==vk::Result::eSuboptimalKHR;
        if(workStats.presented) host.feedback();
        if(result==vk::Result::eErrorOutOfDateKHR || result==vk::Result::eSuboptimalKHR || r==vk::Result::eSuboptimalKHR)
            host.extent=vk::Extent2D{};
        else if(result!=vk::Result::eSuccess) throw std::runtime_error("Vulkan present failed");
    }
};
} // namespace top::range::gpu
