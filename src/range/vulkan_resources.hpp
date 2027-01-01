// vulkan_pipeline.hpp uses this file to allocate and upload Vulkan buffers, textures and descriptors.
// It uses vulkan_device.hpp to select a Vulkan device and manage queues and presentation.
#pragma once
#include "vulkan_device.hpp"
#include "surface_data.hpp"
#include <cstring>
#include "profile.hpp"

namespace top::range::gpu {
using Four=std::array<float,4>;
using Format=vk::Format;
using Layout=vk::ImageLayout;
using Usage=vk::ImageUsageFlagBits;
using Aspect=vk::ImageAspectFlagBits;
using Stage=vk::PipelineStageFlagBits;
constexpr auto rgba=Format::eR8G8B8A8Unorm,depth=Format::eD32Sfloat,hdr=Format::eR16G16B16A16Sfloat;
constexpr auto read=Layout::eShaderReadOnlyOptimal,src=Layout::eTransferSrcOptimal,dst=Layout::eTransferDstOptimal;
constexpr auto colourTarget=Layout::eColorAttachmentOptimal,depthTarget=Layout::eDepthStencilAttachmentOptimal;

struct Buffer {
    vk::UniqueDeviceMemory memory;
    vk::UniqueBuffer handle;
    vk::DeviceSize capacity{};
    void* mapped{};
    bool onDevice{};
    void write(const void* data,size_t bytes,size_t offset=0) {
        workStats.bytes+=bytes;
        (onDevice ? workStats.mappedLocal : workStats.mappedHost)+=bytes;
        std::memcpy(static_cast<Byte*>(mapped)+offset,data,bytes);
    }
    void allocate(Device& host,vk::DeviceSize bytes,vk::BufferUsageFlags flags,bool local=false) {
        if(capacity>=bytes) return;
        if(!local) bytes=(bytes+4095)&~vk::DeviceSize(4095);
        handle.reset();
        auto d=host.device;
        ++workStats.allocations;
        handle=d.createBufferUnique({{},bytes,flags});
        auto req=d.getBufferMemoryRequirements(*handle);
        using M=vk::MemoryPropertyFlagBits;
        auto type=host.memory(req.memoryTypeBits,local ? vk::MemoryPropertyFlags(M::eDeviceLocal) : M::eHostVisible|M::eHostCoherent);
        onDevice=bool(host.physical.getMemoryProperties().memoryTypes[type].propertyFlags&M::eDeviceLocal);
        memory=d.allocateMemoryUnique({req.size,type});
        d.bindBufferMemory(*handle,*memory,0);
        if(!local) mapped=d.mapMemory(*memory,0,bytes);
        capacity=bytes;
    }
    void upload(Device& host,const void* data,std::size_t bytes,vk::BufferUsageFlags flags=vk::BufferUsageFlagBits::eVertexBuffer) {
        if(!bytes) return;
        ScopeTime timer{workStats.uploads};
        allocate(host,bytes,flags);
        write(data,bytes);
    }
};
inline void transition(vk::CommandBuffer cmd,vk::Image image,vk::ImageSubresourceRange range,Layout before,Layout after) {
    using A=vk::AccessFlagBits;
    // Texture uploads and mip copies have known consumers. Keep the
    // conservative dependency for attachment reuse and presentation.
    if(before==dst && (after==read || after==src)) {
        vk::ImageMemoryBarrier upload(A::eTransferWrite,after==read ? A::eShaderRead : A::eTransferRead,
            before,after,VK_QUEUE_FAMILY_IGNORED,VK_QUEUE_FAMILY_IGNORED,image,range);
        cmd.pipelineBarrier(Stage::eTransfer,after==read ? Stage::eFragmentShader|Stage::eVertexShader :
                            vk::PipelineStageFlags(Stage::eTransfer),{},nullptr,nullptr,upload);
        return;
    }
    auto access=A::eMemoryRead|A::eMemoryWrite;
    vk::ImageMemoryBarrier barrier(before==Layout::eUndefined ? vk::AccessFlags{} : access,access,before,after,
        VK_QUEUE_FAMILY_IGNORED,VK_QUEUE_FAMILY_IGNORED,image,range);
    cmd.pipelineBarrier(Stage::eAllCommands,Stage::eAllCommands,{},nullptr,nullptr,barrier);
}
struct Image {
    // Vulkan may recycle a handle after resizing an attachment.
    inline static thread_local uint64_t nextGeneration{};
    uint64_t generation{};
    vk::UniqueDeviceMemory memory;
    vk::UniqueImage handle;
    vk::UniqueImageView view;
    vk::Extent3D extent;
    vk::ImageSubresourceRange range;
    Format format{};
    Layout layout=Layout::eUndefined;
    void create(Device& host,Format fmt,uint32_t w,uint32_t h,vk::ImageUsageFlags flags={},
                uint32_t layers=1,uint32_t levels=1,uint32_t z=1) {
        generation=++nextGeneration;
        view.reset();
        handle.reset();
        auto d=host.device;
        extent=vk::Extent3D(w,h,z);
        format=fmt;
        layout=Layout::eUndefined;
        range=vk::ImageSubresourceRange(fmt==depth ? Aspect::eDepth : Aspect::eColor,0,levels,0,layers);
        handle=d.createImageUnique({{},z>1 ? vk::ImageType::e3D : vk::ImageType::e2D,fmt,extent,levels,layers,
            vk::SampleCountFlagBits::e1,vk::ImageTiling::eOptimal,flags|Usage::eTransferDst|Usage::eSampled});
        auto req=d.getImageMemoryRequirements(*handle);
        ++workStats.allocations;
        memory=d.allocateMemoryUnique({req.size,host.memory(req.memoryTypeBits,vk::MemoryPropertyFlagBits::eDeviceLocal)});
        d.bindImageMemory(*handle,*memory,0);
        auto type=z>1 ? vk::ImageViewType::e3D : layers>1 ? vk::ImageViewType::e2DArray : vk::ImageViewType::e2D;
        view=d.createImageViewUnique({{},*handle,type,fmt,{},range});
    }
    void change(vk::CommandBuffer cmd,Layout to) {
        transition(cmd,*handle,range,layout,to);
        layout=to;
    }
    void upload(vk::CommandBuffer cmd,vk::Buffer data,bool mipChain=false) {
        change(cmd,dst);
        uint32_t n=range.layerCount;
        if(mipChain) {
            vk::DeviceSize offset=0;
            for(uint32_t i=0;i<range.levelCount;++i) {
                vk::Extent3D size(std::max(1u,extent.width>>i),std::max(1u,extent.height>>i),1);
                cmd.copyBufferToImage(data,*handle,dst,vk::BufferImageCopy(offset,0,0,{Aspect::eColor,i,0,n},{},size));
                offset+=format==Format::eBc3UnormBlock ? ((size.width+3)/4)*((size.height+3)/4)*16*n :
                        size.width*size.height*n*4;
            }
            change(cmd,read);
            return;
        }
        cmd.copyBufferToImage(data,*handle,dst,vk::BufferImageCopy(0,0,0,{Aspect::eColor,0,0,n},{},extent));
        // Downsample every layer of the terrain array together.
        for(uint32_t i=1;i<range.levelCount;++i) {
            vk::ImageSubresourceRange previous(Aspect::eColor,i-1,1,0,n);
            transition(cmd,*handle,previous,dst,src);
            vk::Offset3D end(std::max(1,int(extent.width>>(i-1))),std::max(1,int(extent.height>>(i-1))),1);
            vk::ImageBlit blit({Aspect::eColor,i-1,0,n},{vk::Offset3D{},end},
                {Aspect::eColor,i,0,n},{vk::Offset3D{},vk::Offset3D(std::max(1,end.x/2),std::max(1,end.y/2),1)});
            cmd.blitImage(*handle,src,*handle,dst,blit,vk::Filter::eLinear);
            transition(cmd,*handle,previous,src,read);
        }
        transition(cmd,*handle,{Aspect::eColor,range.levelCount-1,1,0,n},dst,read);
        layout=read;
    }
};
inline std::vector<Byte> rgbaPixels(const std::vector<Byte>& rgb) {
    std::vector<Byte> result(rgb.size()/3*4,255);
    for(std::size_t i=0;i<rgb.size()/3;++i) std::memcpy(&result[4*i],&rgb[3*i],3);
    return result;
}
} // namespace top::range::gpu
#include "ridge_params.hpp"
