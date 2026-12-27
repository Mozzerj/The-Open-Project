// A single cancellable preview owns its meshes and renderer. It borrows the
// application's device exclusively until retirement before mission startup.
#pragma once
#include "menu_scene.hpp"
#include "../../range/vulkan_renderer.hpp"
#include <thread>
#include <atomic>

namespace top::range::backdrop {
struct Playback {
    std::unique_ptr<Scene> scene;
    std::unique_ptr<gpu::Renderer> renderer;
    std::exception_ptr problem;
    std::atomic<bool> ready{};
    Clock clock;
    int width{},height{};
    bool reuse=true,moving=true;
    std::uint64_t cachedPose{};
    float cachedPower{};
    std::jthread loader; // join before destroying any state used by the worker
    Playback(gpu::Device& device,Definition spec,int w,int h) {
        loader=std::jthread([this,&device,input=std::move(spec),w,h](std::stop_token stop) mutable {
            struct Completion {
                std::atomic<bool>& flag;
                ~Completion(){flag.store(true);}
            } complete{ready};
            try {
                profiling=false;
                scene=std::make_unique<Scene>(std::move(input),stop);
                if(stop.stop_requested()) return;
                BindingScope bind(scene->pin);
                renderer=std::make_unique<gpu::Renderer>(&device,scene->ground,scene->forest);
                Mesh{}.swap(scene->ground);
                if(stop.stop_requested()) return;
                render(0,w,h,true);
                renderer->finishPreview(true);
            } catch(...) { problem=std::current_exception(); }

        });
    }
    bool loaded() {
        if(!ready.load() || loader.get_stop_token().stop_requested()) return false;
        if(problem) std::rethrow_exception(problem);
        return true;
    }
    void render(double elapsed,int w,int h,bool motion) {
        BindingScope bind(scene->pin);
        moving=motion;
        float t=clock.advance(elapsed,motion,scene->spec.duration);
        auto& seq=scene->sequence;
        auto frame=scene->frame(t,motion);
        float power=frame.lamps.count?frame.lamps.vectors[0][3]:0;
        bool fixed=reuse && scene->spec.mission->rate==0 && seq.camera.keys.size()==1 && seq.light.keys.size()<=1 && power==cachedPower && !scene->person &&
                   frame.fx.lights.empty() && (!cachedPose || cachedPose==frame.rigidRevision);
        renderer->draw(frame,w,h,fixed);
        cachedPose=frame.rigidRevision;
        cachedPower=power;
        width=w; height=h;
    }
};
}
