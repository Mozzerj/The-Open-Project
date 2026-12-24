#pragma once
#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#include <vulkan/vulkan.hpp>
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
        std::cout<<"Vulkan 1.3 device="<<physical.getProperties().deviceName.data()<<std::endl;
        float priority=1;
        vk::DeviceQueueCreateInfo qi({},family,1,&priority);
        vk::PhysicalDeviceVulkan13Features enabled;
        enabled.dynamicRendering=true;
        vk::DeviceCreateInfo create({},qi);
        const char* swap=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
        if(surface) create.setEnabledExtensionCount(1).setPpEnabledExtensionNames(&swap);
        create.pNext=&enabled;
        owner=physical.createDeviceUnique(create);
        device=*owner;
        queue=device.getQueue(family,0);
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
    bool resize(vk::Extent2D size) {
        auto caps=physical.getSurfaceCapabilitiesKHR(*surface);
        extent=caps.currentExtent.width==UINT32_MAX ? size : caps.currentExtent;
        if(!extent.width || !extent.height) return false;
        device.waitIdle();
        auto formats=physical.getSurfaceFormatsKHR(*surface);
        auto selected=std::find_if(formats.begin(),formats.end(),[&](auto f) {
            return (f.format==vk::Format::eB8G8R8A8Unorm || f.format==vk::Format::eR8G8B8A8Unorm)
                && f.colorSpace==vk::ColorSpaceKHR::eSrgbNonlinear
                && (physical.getFormatProperties(f.format).optimalTilingFeatures&vk::FormatFeatureFlagBits::eBlitDst);
        });
        if(selected==formats.end() || !(caps.supportedUsageFlags&vk::ImageUsageFlagBits::eTransferDst))
            throw std::runtime_error("Vulkan window requires a UNORM blit target");
        auto n=caps.minImageCount+1;
        if(caps.maxImageCount) n=std::min(n,caps.maxImageCount);
        vk::SwapchainCreateInfoKHR ci({},*surface,n,selected->format,selected->colorSpace,extent,1,
            vk::ImageUsageFlagBits::eTransferDst,vk::SharingMode::eExclusive,0,nullptr,caps.currentTransform,
            vk::CompositeAlphaFlagBitsKHR::eOpaque,vk::PresentModeKHR::eFifo,VK_TRUE,chain.get());
        chain=device.createSwapchainKHRUnique(ci);
        images=device.getSwapchainImagesKHR(*chain);
        ready.clear();
        for(std::size_t i=0;i<images.size();++i) ready.push_back(device.createSemaphoreUnique({}));
        return true;
    }
};
} // namespace top::range::gpu
