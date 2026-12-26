// Optional offline RmlUi 6.1 evaluation. Measures layout and retained geometry
// dispatch without a GPU. Pass an installed TrueType font as the only argument.
#include <RmlUi/Core.h>
#include <chrono>
#include <cstdio>
using namespace Rml;
struct Probe final : RenderInterface {
    int compiled{},calls{},textures{};
    CompiledGeometryHandle CompileGeometry(Span<const Vertex>,Span<const int>) override { return ++compiled; }
    void RenderGeometry(CompiledGeometryHandle,Vector2f,TextureHandle) override { ++calls; }
    void ReleaseGeometry(CompiledGeometryHandle) override {}
    TextureHandle LoadTexture(Vector2i&,const String&) override {return 0;}
    TextureHandle GenerateTexture(Span<const byte>,Vector2i) override {return ++textures;}
    void ReleaseTexture(TextureHandle) override {}
    void EnableScissorRegion(bool) override {}
    void SetScissorRegion(Rectanglei) override {}
};
int main(int argc,char** argv) {
    Probe backend;
    SetRenderInterface(&backend);
    if(argc!=2 || !Initialise() || !LoadFontFace(argv[1])) return 1;
    auto* view=CreateContext("home",{1920,1080});
    auto* page=view->LoadDocumentFromMemory(R"(<rml><head><style>
        body {font-family: DejaVu Sans; font-size:32px; width:400px;}
        div {height:64px;} div:hover {background-color:#ebac49; color:black;}
        </style></head><body><div>Play</div><div>Creator</div><div>Content</div>
        <div>Settings</div><div>Exit</div></body></rml>)");
    if(!page) return 2;
    page->Show();
    view->Update();
    view->Render();
    for(bool moving:{false,true}) {
        auto begin=std::chrono::steady_clock::now();
        int calls=backend.calls,compiled=backend.compiled;
        for(int i=0;i<1000;++i) {
            if(moving) view->ProcessMouseMove(20,32+64*(i%5),0);
            view->Update();
            view->Render();
        }
        std::printf("moving=%d us/update=%.3f draws=%d compiles=%d textures=%d\n",moving,
            std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count(),
            backend.calls-calls,backend.compiled-compiled,backend.textures);
    }
    Shutdown();
    return backend.textures && backend.calls ? 0:3;
}
