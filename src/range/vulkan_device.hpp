// vulkan_resources.hpp uses this file to select a Vulkan device and manage queues and presentation.
// It uses Vulkan handles and platform surface APIs to negotiate device support.
#pragma once
#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#include <vulkan/vulkan.hpp>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <cstring>
#include <stdexcept>

namespace top::range::gpu {
// Graphics and presentation share a queue. Offscreen tests need no surface.
struct Device {
    vk::UniqueInstance instance;
    vk::UniqueSurfaceKHR surface;
    vk::PhysicalDevice physical;
    uint32_t family{};
    vk::UniqueDevice owner;
    vk::Device device;
    vk::Queue queue;
    vk::UniqueSwapchainKHR chain;
    vk::Extent2D extent{};
    std::vector<vk::Image> images;
    std::vector<vk::UniqueSemaphore> ready;
    vk::UniquePipelineCache cache;
    using Mode=vk::PresentModeKHR;
    std::vector<Mode> modes;
    Mode mode=Mode::eFifo;
    bool offscreen{},measureWorld{},discrete{},indirect{};
    PFN_vkGetPastPresentationTimingGOOGLE past{};
    uint64_t previousDisplay{};
    bool supports(Mode candidate) const {
        return std::find(modes.begin(),modes.end(),candidate)!=modes.end();
    }
    const char* modeName() const {
        if(offscreen) return "offscreen";
        if(mode==Mode::eImmediate) return "immediate";
        if(mode==Mode::eMailbox) return "mailbox";
        return "fifo";
    }
    void select(Mode next) {
        if(!supports(next)) next=Mode::eFifo;
        if(mode!=next) extent=vk::Extent2D{};
        mode=next;
    }
    // Feedback can arrive in bursts. Preserve source IDs in the existing log.
    void feedback() {
        if(!measureWorld || !past || !chain) return;
        VkPastPresentationTimingGOOGLE samples[16]{};
        uint32_t count=16;
        auto result=past(device,*chain,&count,samples);
        if(result!=VK_SUCCESS && result!=VK_INCOMPLETE) return;
        for(uint32_t i=0;i<count;++i) {
            auto& sample=samples[i];
            auto t=sample.actualPresentTime;
            if(!t || t<=previousDisplay) continue;
            auto earliest=sample.earliestPresentTime;
            std::cout<<"Display frame="<<sample.presentID<<" actual_ns="<<t
                     <<" interval_ns="<<(previousDisplay ? t-previousDisplay : 0)
                     <<" delayed_ns="<<(earliest && t>=earliest ? t-earliest : 0)
                     <<" margin_ns="<<sample.presentMargin<<'\n';
            previousDisplay=t;
        }
    }

    explicit Device(
#ifdef _WIN32
        HWND window=nullptr
#else
        bool headless=false
#endif
    ) {
        vk::ApplicationInfo app("Ridge",1,"The Open Project",1,VK_API_VERSION_1_3);
        vk::InstanceCreateInfo info({},&app);
#ifdef _WIN32
        const char* extensions[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
        if(window) info.setPEnabledExtensionNames(extensions);
#else
        const char* extensions[]={VK_KHR_SURFACE_EXTENSION_NAME,VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME};
        if(headless) info.setPEnabledExtensionNames(extensions);
#endif
        instance=vk::createInstanceUnique(info);
#ifdef _WIN32
        if(window) surface=instance->createWin32SurfaceKHRUnique({{},GetModuleHandleW(nullptr),window});
#else
        if(headless) {
            auto make=reinterpret_cast<PFN_vkCreateHeadlessSurfaceEXT>(instance->getProcAddr("vkCreateHeadlessSurfaceEXT"));
            VkHeadlessSurfaceCreateInfoEXT ci{VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT,nullptr,0};
            VkSurfaceKHR handle{};
            if(!make || make(*instance,&ci,nullptr,&handle)!=VK_SUCCESS)
                throw std::runtime_error("Vulkan headless surface failed");
            surface=vk::UniqueSurfaceKHR(handle,*instance);
        }
#endif
        int best=-1;
        for(auto adapter:instance->enumeratePhysicalDevices()) {
            auto properties=adapter.getProperties();
            if(properties.apiVersion<VK_API_VERSION_1_3) continue;
            auto features=adapter.getFeatures2<vk::PhysicalDeviceFeatures2,vk::PhysicalDeviceVulkan13Features>();
            if(!features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering) continue;
            if(surface) {
                bool swap=false;
                for(auto& ext:adapter.enumerateDeviceExtensionProperties())
                    swap|=std::string_view(ext.extensionName.data())==VK_KHR_SWAPCHAIN_EXTENSION_NAME;
                if(!swap) continue;
            }
            auto queues=adapter.getQueueFamilyProperties();
            for(uint32_t i=0;i<queues.size();++i) {
                if(!(queues[i].queueFlags & vk::QueueFlagBits::eGraphics)) continue;
                if(surface && !adapter.getSurfaceSupportKHR(i,*surface)) continue;
                int rank=properties.deviceType==vk::PhysicalDeviceType::eDiscreteGpu ? 2 :
                         properties.deviceType==vk::PhysicalDeviceType::eIntegratedGpu ? 1 : 0;
                if(rank>best) { best=rank; physical=adapter; family=i; }
            }
        }
        if(!physical) throw std::runtime_error("No Vulkan 1.3 graphics device with dynamic rendering");
        std::cout<<"Vulkan 1.3 device="<<physical.getProperties().deviceName.data()
                 <<" driver="<<physical.getProperties().driverVersion<<std::endl;
        discrete=physical.getProperties().deviceType==vk::PhysicalDeviceType::eDiscreteGpu;
        auto mem=physical.getMemoryProperties();
        for(unsigned i=0;i<mem.memoryTypeCount;++i)
            std::cout<<"Vulkan memory type="<<i<<" heap="<<mem.memoryTypes[i].heapIndex
                     <<" flags="<<uint32_t(mem.memoryTypes[i].propertyFlags)<<'\n';
        float priority=1;
        vk::DeviceQueueCreateInfo qi({},family,1,&priority);
        vk::PhysicalDeviceVulkan13Features enabled;
        enabled.dynamicRendering=true;
        vk::DeviceCreateInfo create({},qi);
        bool timing=false;
        std::vector<const char*> required;
        if(surface) {
            required.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
            for(auto& ext:physical.enumerateDeviceExtensionProperties())
                timing|=std::string_view(ext.extensionName.data())==VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME;
            if(timing) required.push_back(VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME);
            create.setPEnabledExtensionNames(required);
            modes=physical.getSurfacePresentModesKHR(*surface);
            select(Mode::eMailbox);
            std::cout<<"Vulkan FIFO="<<supports(Mode::eFifo)<<" mailbox="<<supports(Mode::eMailbox)
                     <<" immediate="<<supports(Mode::eImmediate)<<'\n';
        }
        vk::PhysicalDeviceFeatures diagnostics;
        diagnostics.pipelineStatisticsQuery=physical.getFeatures().pipelineStatisticsQuery;
        auto support=physical.getFeatures();
        diagnostics.textureCompressionBC=support.textureCompressionBC;
        indirect=support.multiDrawIndirect && support.drawIndirectFirstInstance &&
                 bool(physical.getQueueFamilyProperties()[family].queueFlags & vk::QueueFlagBits::eCompute);
        diagnostics.multiDrawIndirect=diagnostics.drawIndirectFirstInstance=indirect;
        create.pEnabledFeatures=&diagnostics;
        create.pNext=&enabled;
        owner=physical.createDeviceUnique(create);
        device=*owner;
        queue=device.getQueue(family,0);
        if(timing) {
            auto proc=device.getProcAddr("vkGetPastPresentationTimingGOOGLE");
            static_assert(sizeof(proc)==sizeof(past));
            std::memcpy(&past,&proc,sizeof(proc));
        }
        if(surface) std::cout<<"Vulkan display timing="<<(past ? "available" : "unavailable")<<'\n';
        auto bytes=loadCache();
        try { cache=device.createPipelineCacheUnique({{},bytes.size(),bytes.data()}); }
        catch(const vk::SystemError&) { cache=device.createPipelineCacheUnique({}); }
    }
    static constexpr auto cachePath="build/ridge.cache";
    std::vector<uint8_t> loadCache() const {
        std::ifstream in(cachePath,std::ios::binary|std::ios::ate);
        auto size=std::streamoff(in.tellg());
        VkPipelineCacheHeaderVersionOne header{};
        if(size<std::streamoff(sizeof(header)) || size>64*1024*1024) return {};
        std::vector<uint8_t> bytes(static_cast<size_t>(size));
        if(!in.seekg(0).read(reinterpret_cast<char*>(bytes.data()),size)) return {};
        std::memcpy(&header,bytes.data(),sizeof(header));
        auto p=physical.getProperties();
        if(header.headerSize!=sizeof(header) || header.headerVersion!=VK_PIPELINE_CACHE_HEADER_VERSION_ONE ||
           header.vendorID!=p.vendorID || header.deviceID!=p.deviceID ||
           std::memcmp(header.pipelineCacheUUID,p.pipelineCacheUUID.data(),VK_UUID_SIZE)) return {};
        return bytes;
    }
    ~Device() {
        if(device) (void)vkDeviceWaitIdle(device);
        try {
            auto data=device.getPipelineCacheData(*cache);
            std::ofstream out(cachePath,std::ios::binary);
            out.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
        } catch(...) { /* The driver cache is optional. */ }
    }

    uint32_t memory(uint32_t mask,vk::MemoryPropertyFlags flags) const {
        auto types=physical.getMemoryProperties();
        for(uint32_t i=0;i<types.memoryTypeCount;++i)
            if((mask&(1u<<i)) && (types.memoryTypes[i].propertyFlags&flags)==flags) return i;
        throw std::runtime_error("No compatible Vulkan memory type");
    }
    // Give the window back to native painting without losing the device,
    // surface, queues or cached pipeline data. Only called at UI boundaries.
    void releaseImages() {
        if(!chain) return;
        (void)vkDeviceWaitIdle(device);
        ready.clear();
        images.clear();
        chain.reset();
        extent=vk::Extent2D{};
        previousDisplay=0;
    }
    bool resize(vk::Extent2D size) {
        auto caps=physical.getSurfaceCapabilitiesKHR(*surface);
        extent=caps.currentExtent.width==UINT32_MAX ? size : caps.currentExtent;
        if(!extent.width || !extent.height) return false;
        device.waitIdle();
        feedback();
        previousDisplay=0;
        auto formats=physical.getSurfaceFormatsKHR(*surface);
        auto selected=std::find_if(formats.begin(),formats.end(),[&](auto f) {
            return (f.format==vk::Format::eB8G8R8A8Unorm || f.format==vk::Format::eR8G8B8A8Unorm)
                && f.colorSpace==vk::ColorSpaceKHR::eSrgbNonlinear
                && (physical.getFormatProperties(f.format).optimalTilingFeatures&vk::FormatFeatureFlagBits::eBlitDst);
        });
        if(selected==formats.end() || !(caps.supportedUsageFlags&vk::ImageUsageFlagBits::eTransferDst))
            throw std::runtime_error("Vulkan window requires a UNORM blit target");
        auto n=std::max(3u,caps.minImageCount+1);
        if(caps.maxImageCount) n=std::min(n,caps.maxImageCount);
        vk::SwapchainCreateInfoKHR ci({},*surface,n,selected->format,selected->colorSpace,extent,1,
            vk::ImageUsageFlagBits::eTransferDst,vk::SharingMode::eExclusive,0,nullptr,caps.currentTransform,
            vk::CompositeAlphaFlagBitsKHR::eOpaque,mode,VK_TRUE,chain.get());
        chain=device.createSwapchainKHRUnique(ci);
        images=device.getSwapchainImagesKHR(*chain);
        std::cout<<"Vulkan mode="<<modeName()<<" images="<<images.size()<<'\n';
        ready.clear();
        for(std::size_t i=0;i<images.size();++i) ready.push_back(device.createSemaphoreUnique({}));
        return true;
    }
};
} // namespace top::range::gpu
