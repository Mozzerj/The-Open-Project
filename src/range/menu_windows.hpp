// The Windows shell draws native text into a transparent sheet only on UI
// changes. Vulkan keeps the live world on the GPU. WIC decodes the optional
// fallback still independently so player controls work while scenery loads.
#pragma once
#include "../game/ui/menu_playback.hpp"
#include "audio_windows.hpp"
#include <wincodec.h>
#include <optional>

namespace top::range::shell {
struct Preferences {
    std::string scene="random";
    unsigned scale=83,fps=30,volume=30;
    bool live=true,motion=true;
    static constexpr std::array scales{50u,67u,83u,100u};
    static constexpr std::array rates{15u,24u,30u,60u,0u};
    void load() {
        std::ifstream f("background.ini");
        Preferences saved;
        if(f>>saved.scene>>saved.scale>>saved.fps>>saved.volume>>saved.live>>saved.motion &&
           std::count(scales.begin(),scales.end(),saved.scale) &&
           std::count(rates.begin(),rates.end(),saved.fps) && saved.volume<=100) *this=saved;
    }
    void save() const {
        std::ofstream f("background.ini");
        f<<scene<<' '<<scale<<' '<<fps<<' '<<volume<<' '<<live<<' '<<motion<<'\n';
        if(!f.flush()) throw std::runtime_error("Cannot save background.ini");
    }
};

struct Still {
    UINT w{},h{};
    std::vector<Byte> pixels;
    template<class T> struct Com {
        T* p{};
        ~Com(){if(p) p->Release();}
    };
    void read(const std::string& file) {
        *this={};
        if(file.empty()) return;
        Com<IWICImagingFactory> factory;
        Com<IWICBitmapDecoder> decoder;
        Com<IWICBitmapFrameDecode> frame;
        Com<IWICFormatConverter> converter;
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                                  IID_IWICImagingFactory,reinterpret_cast<void**>(&factory.p))) ||
           FAILED(factory.p->CreateDecoderFromFilename(std::filesystem::path(file).c_str(),nullptr,GENERIC_READ,
                                                       WICDecodeMetadataCacheOnDemand,&decoder.p)) ||
           FAILED(decoder.p->GetFrame(0,&frame.p)) || FAILED(frame.p->GetSize(&w,&h)) ||
           !w || !h || w>4096 || h>4096 || FAILED(factory.p->CreateFormatConverter(&converter.p)) ||
           FAILED(converter.p->Initialize(frame.p,GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,
                                           nullptr,0,WICBitmapPaletteTypeCustom))) return;
        pixels.resize(w*h*4);
        if(FAILED(converter.p->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data()))) pixels.clear();
    }
    void draw(HDC dc,int width,int height) const {
        if(pixels.empty()) return;
        BITMAPINFO b{};
        b.bmiHeader={sizeof(BITMAPINFOHEADER),LONG(w),-LONG(h),1,32,BI_RGB};
        int sw=std::min(int(w),int(h)*width/height),sh=std::min(int(h),int(w)*height/width);
        SetStretchBltMode(dc,HALFTONE);
        SetBrushOrgEx(dc,0,0,nullptr);
        StretchDIBits(dc,0,0,width,height,(int(w)-sw)/2,(int(h)-sh)/2,sw,sh,pixels.data(),&b,DIB_RGB_COLORS,SRCCOPY);
    }
};

struct HomeLayout {
    int x,y,row,width;
    HomeLayout(int w,int h,bool settings) {
        row=std::max(1,std::min(h/15,w/19));
        x=w/20; y=settings?h/4:h*39/100;
        width=settings?std::min(w-2*x,row*11):row*6;
    }
    void draw(HDC dc,const std::vector<std::wstring>& rows,int scroll,int selected,bool settings) const {
        auto label=[&](int left,int top,int size,const wchar_t* text,COLORREF colour){
            auto font=CreateFontW(-size,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Bahnschrift Condensed");
            auto prev=SelectObject(dc,font);
            SetTextColor(dc,colour);
            TextOutW(dc,left,top,text,int(wcslen(text)));
            SelectObject(dc,prev); DeleteObject(font);
        };
        SetBkMode(dc,TRANSPARENT);
        auto white=RGB(246,246,241);
        if(settings) label(x,y-row*2,row,L"SETTINGS",white);
        else {
            label(x,y-row*4,row*3/2,L"THE OPEN",white);
            label(x,y-row*4+row*5/4,row*3/2,L"PROJECT",white);
        }
        for(int i=scroll;i<std::min(int(rows.size()),scroll+7);++i) {
            int top=y+row*(i-scroll);
            if(i==selected) {
                RECT rect{x,top,x+width,top+row*9/10};
                auto brush=CreateSolidBrush(RGB(234,170,74));
                FillRect(dc,&rect,brush); DeleteObject(brush);
            }
            label(x+row/3,top+row/9,row*2/3,rows[i].c_str(),i==selected?RGB(20,25,27):white);
        }
        label(x,y+(settings?8:6)*row,row/3,settings?L"Enter    Change       Esc    Back":L"Enter    Select       Esc    Exit",white);
    }
};

struct Background {
    HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Preferences prefs;
    std::vector<backdrop::Definition> choices;
    size_t selected{};
    Still still;
    std::unique_ptr<backdrop::Playback> scene;
    std::unique_ptr<Audio> audio;
    backdrop::Ambience bed;
    std::vector<Byte> labels;
    bool disabled{},visible{},dirty=true;
    using Time=std::chrono::steady_clock;
    Time::time_point last{},due{};
    Background(){prefs.load();}
    ~Background(){audio.reset(); scene.reset(); if(SUCCEEDED(com)) CoUninitialize();}
    void hide(gpu::Device* device) {
        audio.reset();
        if(visible && device) device->releaseImages();
        visible=false; dirty=true; last={}; due={};
    }
    void retire(gpu::Device* device) {
        hide(device);
        scene.reset();
        std::vector<Byte>().swap(labels);
    }
    void select(gpu::Device* device) {
        retire(device);
        disabled=false; selected=0;
        if(choices.empty()) {still={};return;}
        if(prefs.scene=="random") selected=size_t(GetTickCount64()%choices.size());
        else for(size_t i=0;i<choices.size();++i) if(choices[i].id==prefs.scene) selected=i;
        still.read(choices[selected].preview);
    }
    void discover(const content::Catalog& catalog,gpu::Device* device) {
        choices.clear();
        for(auto& [id,r]:catalog.records) if(r.get("kind")=="menu_scene") {
            try {choices.emplace_back(catalog,r);}
            catch(const std::exception& e){std::ofstream("build/menu.log",std::ios::app)<<id<<": "<<e.what()<<'\n';}
        }
        select(device);
    }
    void paint(HDC dc,int w,int h,const std::vector<std::wstring>& rows,int scroll,int index,bool settings) {
        if(w<=0 || h<=0) return;
        if(!visible) makeSheet(dc,w,h,rows,scroll,index,settings);
        dirty=true;
    }
    void makeSheet(HDC dc,int w,int h,const std::vector<std::wstring>& rows,int scroll,int index,bool settings) {
        // A destination DC requests a complete still frame. With no DC,
        // generate only the transparent overlay consumed by Vulkan.
        if(!dc) labels.resize(size_t(w)*h*4);
        BITMAPINFO b{};
        b.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
        void* pixels{};
        auto bmp=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&pixels,nullptr,0);
        auto mem=CreateCompatibleDC(dc);
        if(!bmp || !mem) {
            if(bmp) DeleteObject(bmp);
            if(mem) DeleteDC(mem);
            throw std::runtime_error("Menu surface allocation failed");
        }
        auto prev=SelectObject(mem,bmp);
        std::memset(pixels,0,size_t(w)*h*4);
        if(dc) still.draw(mem,w,h);
        HomeLayout(w,h,settings).draw(mem,rows,scroll,index,settings);
        if(dc) {
            BitBlt(dc,0,0,w,h,mem,0,0,SRCCOPY);
        } else {
            GdiFlush();
            auto src=static_cast<const Byte*>(pixels);
            for(size_t i=0;i<labels.size();i+=4) {
                labels[i]=src[i+2]; labels[i+1]=src[i+1]; labels[i+2]=src[i];
                labels[i+3]=(src[i]|src[i+1]|src[i+2]) ? 255 : 0;
            }
        }
        SelectObject(mem,prev); DeleteObject(bmp); DeleteDC(mem);
    }
    template<class Owner> DWORD pump(Owner& m) {
        bool settings=m.page==Owner::settings;
        auto window=m.window;
        if(m.page!=Owner::home && !settings) {
            if(visible) hide(m.device.get());
            return INFINITE;
        }
        if(!prefs.live || choices.empty() || disabled) return INFINITE;
        if(IsIconic(window) || GetForegroundWindow()!=window) {
            audio.reset(); last={}; return INFINITE;
        }
        RECT rect{}; GetClientRect(window,&rect);
        int w=rect.right,h=rect.bottom;
        if(w<2 || h<2) return INFINITE;
        int rw=std::max(2,int(w*prefs.scale/100)),rh=std::max(2,int(h*prefs.scale/100));
        if(!scene) {
            UpdateWindow(window);
            scene=std::make_unique<backdrop::Playback>(m.graphics(),choices.at(selected),rw,rh);
        }
        if(!scene->loaded()) return 20;
        auto now=Time::now();
        bool resized=rw!=scene->width || rh!=scene->height;
        bool advance=prefs.motion && now>=due;
        bool motionChanged=prefs.motion!=scene->moving;
        if(motionChanged) { last={}; audio.reset(); }
        if(resized || advance || dirty || motionChanged) {
            if(motionChanged || resized || (advance && last!=Time::time_point{})) {
                double dt=last==Time::time_point{} ? 0 : std::chrono::duration<double>(now-last).count();
                scene->render(dt,rw,rh,prefs.motion);
            }
            if(advance || resized) {
                last=now;
                due=now+std::chrono::microseconds(prefs.fps?1000000/prefs.fps:0);
            }
            if(dirty || resized) makeSheet(nullptr,w,h,m.rows,m.scroll,m.selected,settings);
            scene->renderer->menu(w,h,(dirty || resized)?labels.data():nullptr);
            visible=true; dirty=false;
        }
        if(!m.options.mute && prefs.volume) {
            if(!audio) audio=std::make_unique<Audio>();
            auto& world=*scene->scene;
            BindingScope bind(world.pin);
            auto t=prefs.motion?float(scene->clock.elapsed):world.spec.stillTime;
            world.events.play(audio->mixer,world.view,t,prefs.motion);
            auto ears=spatialise(world.view,world.model?world.prop.body.pose.o:world.view.camera(),1.f);
            audio->stream([&](auto& block){
                audio->mixer.mix(world.view,block);
                bed.mix(block,world.sequence.wind.value(t,world.spec.wind),
                        world.motor(t),prefs.volume*.01f,ears);
            });
        } else audio.reset();
        DWORD delay=audio?18:INFINITE;
        if(prefs.motion) {
            auto left=std::chrono::ceil<std::chrono::milliseconds>(due-Time::now()).count();
            delay=std::min(delay,DWORD(std::max<long long>(0,left)));
        }
        return delay;
    }
};
}
