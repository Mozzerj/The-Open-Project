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
    vk::UniqueFence fence;
    bool recording{},pending{},rendering{};
    std::vector<Buffer> transfers;
    std::size_t transferCount{};
    Image colour,scene,z,opaque;
    Buffer readback;
    vk::Extent2D size;

    explicit FrameCommands(Device& h):host(h),d(h.device),pipes(h) {
        pool=d.createCommandPoolUnique({{},h.family});
        cmd=d.allocateCommandBuffers({*pool,vk::CommandBufferLevel::ePrimary,1}).front();
        fence=d.createFenceUnique({});
    }
    void wait() {
        if(pending) {
            if(d.waitForFences(*fence,true,UINT64_MAX)!=vk::Result::eSuccess)
                throw std::runtime_error("Vulkan frame wait failed");
            d.resetFences(*fence);
            pending=false;
        }
    }
    void start() {
        if(recording) submit();
        wait();
        d.resetCommandPool(*pool);
        pipes.reset();
        transferCount=0;
        cmd.begin({vk::CommandBufferUsageFlagBits::eOneTimeSubmit});
        recording=true;
    }
    void endPass() {
        if(rendering) cmd.endRendering();
        rendering=false;
    }
    void submit(vk::Semaphore signal={}) {
        endPass();
        cmd.end();
        vk::SubmitInfo work;
        work.setCommandBuffers(cmd);
        vk::PipelineStageFlags stage=Stage::eTransfer;
        if(signal) work.setWaitSemaphores(*host.acquired).setWaitDstStageMask(stage).setSignalSemaphores(signal);
        host.queue.submit(work,*fence);
        pending=true;
        recording=false;
    }
    void upload(Image& image,const void* data,std::size_t bytes,bool mipChain=false) {
        endPass();
        if(transferCount==transfers.size()) transfers.emplace_back();
        auto& b=transfers[transferCount++];
        b.upload(host,data,bytes,vk::BufferUsageFlagBits::eTransferSrc);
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
    void beginPass(vk::Extent2D area,vk::ImageView depthView,Image* target=nullptr,bool clear=true) {
        endPass();
        vk::RenderingAttachmentInfo ds(depthView,depthTarget),out;
        ds.loadOp=clear ? vk::AttachmentLoadOp::eClear : vk::AttachmentLoadOp::eLoad;
        ds.storeOp=vk::AttachmentStoreOp::eStore;
        ds.clearValue.depthStencil=vk::ClearDepthStencilValue(1,0);
        vk::Rect2D rect({},area);
        vk::RenderingInfo info({},rect,1);
        info.pDepthAttachment=&ds;
        if(target) {
            target->change(cmd,colourTarget);
            z.change(cmd,depthTarget);
            out.imageView=*target->view;
            out.imageLayout=colourTarget;
            out.loadOp=ds.loadOp;
            out.storeOp=vk::AttachmentStoreOp::eStore;
            info.setColorAttachments(out);
        }
        cmd.beginRendering(info);
        cmd.setViewport(0,vk::Viewport(0,0,float(area.width),float(area.height),0,1));
        cmd.setScissor(0,rect);
        rendering=true;
    }
    void clearDepth() {
        cmd.clearAttachments(vk::ClearAttachment(Aspect::eDepth,0,vk::ClearDepthStencilValue(1,0)),
                             vk::ClearRect({{},size},0,1));
    }
    void copyDepth() {
        endPass();
        z.change(cmd,src);
        opaque.change(cmd,dst);
        vk::ImageSubresourceLayers plane(Aspect::eDepth,0,0,1);
        cmd.copyImage(*z.handle,src,*opaque.handle,dst,vk::ImageCopy(plane,{},plane,{},z.extent));
        opaque.change(cmd,read);
        beginPass(size,*z.view,&scene,false);
    }
public:
    std::vector<Byte> capture(int w,int h) {
        if(size!=vk::Extent2D(uint32_t(w),uint32_t(h))) throw std::runtime_error("Vulkan capture dimensions");
        if(!recording) start();
        endPass();
        colour.change(cmd,src);
        std::vector<Byte> pixels(std::size_t(w)*h*4);
        readback.allocate(host,pixels.size(),vk::BufferUsageFlagBits::eTransferDst);
        cmd.copyImageToBuffer(*colour.handle,src,*readback.handle,
            vk::BufferImageCopy(0,0,0,{Aspect::eColor,0,0,1},{},colour.extent));
        submit();
        wait();
        std::memcpy(pixels.data(),readback.mapped,pixels.size());
        return pixels;
    }
    void present() {
        if(!recording) return;
        endPass();
        if((!host.chain || size!=host.extent) && !host.resize(size)) { submit(); return; }
        uint32_t i{};
        auto r=d.acquireNextImageKHR(*host.chain,UINT64_MAX,*host.acquired,{},&i);
        if(r==vk::Result::eErrorOutOfDateKHR) { host.extent=vk::Extent2D{}; submit(); return; }
        if(r!=vk::Result::eSuccess && r!=vk::Result::eSuboptimalKHR) throw std::runtime_error("Cannot acquire Vulkan window");
        auto window=host.images[i];
        colour.change(cmd,src);
        vk::ImageSubresourceRange range(Aspect::eColor,0,1,0,1);
        transition(cmd,window,range,Layout::eUndefined,dst);
        vk::ImageSubresourceLayers plane(Aspect::eColor,0,0,1);
        vk::ImageBlit blit(plane,{vk::Offset3D{},vk::Offset3D(size.width,size.height,1)},plane,
            {vk::Offset3D(0,host.extent.height,0),vk::Offset3D(host.extent.width,0,1)});
        cmd.blitImage(*colour.handle,src,window,dst,blit,vk::Filter::eNearest);
        transition(cmd,window,range,dst,Layout::ePresentSrcKHR);
        submit(*host.ready[i]);
        vk::PresentInfoKHR presentInfo(1,&*host.ready[i],1,&*host.chain,&i);
        auto result=host.queue.presentKHR(&presentInfo);
        if(result==vk::Result::eErrorOutOfDateKHR || result==vk::Result::eSuboptimalKHR || r==vk::Result::eSuboptimalKHR)
            host.extent=vk::Extent2D{};
        else if(result!=vk::Result::eSuccess) throw std::runtime_error("Vulkan present failed");
    }
};
} // namespace top::range::gpu
