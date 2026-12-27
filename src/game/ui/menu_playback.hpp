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
    // Read only after ready publishes the worker's result.
    const char* loadStep="preparing the map, vehicles and mission script";
    std::atomic<bool> ready{};
    Clock clock;
    int width{},height{};
    bool moving=true;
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
                if(scene->landscape) {
                    loadStep="streaming terrain";
                    scene->advance(0);
                    // Warm visible pages on the loader, with a deadline for slow disks.
                    auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3);
                    do {
                        if(stop.stop_requested()) return;
                        scene->stream(w,h);
                        if(!scene->landscape->waiting()) break;
                        std::this_thread::sleep_for(std::chrono::milliseconds(2));
                    } while(std::chrono::steady_clock::now()<until);
                }
                loadStep="creating the Vulkan renderer";
                renderer=std::make_unique<gpu::Renderer>(&device,scene->ground,scene->forest);
                Mesh{}.swap(scene->ground);
                if(stop.stop_requested()) return;
                loadStep="rendering the first frame";
                render(0,w,h,true);
                renderer->finishPreview(true);
            } catch(...) { problem=std::current_exception(); }

        });
    }
    bool loaded() {
        if(!ready.load() || loader.get_stop_token().stop_requested()) return false;
        if(problem) {
            try { std::rethrow_exception(problem); }
            catch(const std::exception& e) { throw std::runtime_error(std::string(loadStep)+" - "+e.what()); }
            catch(...) { throw std::runtime_error(std::string(loadStep)+" - unknown loader exception"); }
        }
        return true;
    }
    void render(double elapsed,int w,int h,bool motion) {
        BindingScope bind(scene->pin);
        moving=motion;
        float t=clock.advance(elapsed,motion,scene->spec.duration);
        auto frame=scene->frame(t,motion,w,h);
        renderer->draw(frame,w,h);
        width=w; height=h;
    }
};
}
