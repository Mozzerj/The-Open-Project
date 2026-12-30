// The Windows shell draws native text into a transparent sheet only on UI
// changes. Vulkan keeps the live world on the GPU. WIC decodes the optional
// fallback still independently so player controls work while scenery loads.
#pragma once
#include "../game/ui/menu_playback.hpp"
#include "audio_windows.hpp"
#include "../game/ui/menu_preferences.hpp"
#include <wincodec.h>
#include <optional>

namespace top::range::shell {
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

// One label sheet for the still, live and paused versions of every page.
template<class Owner>
void drawMenu(HDC dc,int w,int h,Owner& owner,bool preparing) {
    auto layout=owner.bounds(w,h);
    auto sheet=owner.sheet();
    if(preparing && owner.page==Owner::home) sheet.footer+=L"       Loading live scene...";
    int x=layout.x,y=layout.y,row=layout.row;
    constexpr auto white=RGB(246,246,241),amber=RGB(234,170,74),ink=RGB(20,25,27);
    SetBkMode(dc,TRANSPARENT);
    auto typeface=[](int size) {
        return CreateFontW(-size,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Bahnschrift Condensed");
    };
    auto textLine=[&](int left,int top,int end,int size,const std::wstring& text,COLORREF colour) {
        RECT box{left,top,end,top+size*5/4+2};
        constexpr UINT flags=DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX;
        if(colour!=ink) {
            auto shadow=box;
            OffsetRect(&shadow,1,2);
            SetTextColor(dc,ink);
            DrawTextW(dc,text.c_str(),-1,&shadow,flags);
        }
        SetTextColor(dc,colour);
        DrawTextW(dc,text.c_str(),-1,&box,flags);
    };
    auto label=[&](int left,int top,int end,int size,const std::wstring& text,COLORREF colour) {
        if(text.empty()) return;
        auto font=typeface(size);
        auto prev=SelectObject(dc,font);
        if(owner.page==Owner::play && size>layout.detailSize()) {
            SIZE extent{};
            if(GetTextExtentPoint32W(dc,text.c_str(),int(text.size()),&extent) && extent.cx>end-left && extent.cx>0) {
                size=std::max(layout.detailSize(),int(size*(end-left)/extent.cx));
                SelectObject(dc,prev); DeleteObject(font);
                font=typeface(size);
                SelectObject(dc,font);
            }
        }
        textLine(left,top,end,size,text,colour);
        SelectObject(dc,prev); DeleteObject(font);
    };
    if(owner.page==Owner::home) {
        label(x,y-row*4,layout.margin,row*3/2,L"THE OPEN",white);
        label(x,y-row*4+row*5/4,layout.margin,row*3/2,L"PROJECT",white);
    } else label(x,y-row*2,layout.margin,row,sheet.title,white);
    for(int i=owner.scroll;i<std::min(int(owner.rows.size()),owner.scroll+layout.visible);++i) {
        int top=y+row*(i-owner.scroll);
        bool active=i==owner.selected;
        if(active) {
            RECT rect{x,top,x+layout.width,top+row*9/10};
            auto brush=CreateSolidBrush(amber);
            FillRect(dc,&rect,brush); DeleteObject(brush);
        }
        label(x+row/3,top+row/9,x+layout.width-row/5,row*2/3,owner.rows[i],active?ink:white);
    }
    int footer=y+(owner.page==Owner::home?6:8)*row;
    if(owner.page==Owner::play) {
        footer=layout.playFooter();
        if(!sheet.details.empty()) {
            label(layout.right,y,layout.margin,row*3/5,sheet.details.front(),amber);
            int size=layout.detailSize(),step=layout.detailStep();
            auto font=typeface(size);
            auto prev=SelectObject(dc,font);
            // Use the real selected font, including the system fallback. Keep
            // launch shortcuts under the list, clear of scrolling package names.
            auto fit=[&](std::wstring_view text) {
                SIZE extent{};
                int n=0;
                if(!GetTextExtentExPointW(dc,text.data(),int(text.size()),layout.margin-layout.right,&n,nullptr,&extent))
                    return text.size();
                return size_t(n);
            };
            std::vector<std::wstring> body;
            body.reserve(sheet.details.size());
            for(size_t i=1;i<sheet.details.size();++i) wrapDetail(sheet.details[i],fit,body);
            auto& pages=owner.details;
            int first=pages.first(int(body.size()),layout.detailRows());
            int end=std::min(int(body.size()),first+layout.detailRows());
            for(int i=first;i<end;++i)
                textLine(layout.right,y+row+(i-first)*step,layout.margin,size,body[i],white);
            for(size_t i=0;i<sheet.actions.size();++i)
                textLine(x,y+layout.visible*row+int(i)*step,x+layout.width,size,sheet.actions[i],white);
            SelectObject(dc,prev); DeleteObject(font);
            if(pages.count>1) sheet.footer+=L"     PgUp / PgDn  Details  "+
                std::to_wstring(pages.page+1)+L" / "+std::to_wstring(pages.count);
        }
    } else {
        int detailX=owner.page==Owner::loading?x:layout.right;
        for(size_t i=0;i<sheet.details.size();++i)
            label(detailX,y+(i?row+int(i-1)*row*3/4:0),layout.margin,
                  i?row*2/5:row*3/4,sheet.details[i],i?white:amber);
    }
    label(x,footer,layout.margin,row/3,sheet.footer,white);
}

struct Background {
    HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    Preferences prefs;
    struct Choice {std::string id,name;};
    std::vector<Choice> choices;
    std::optional<backdrop::Definition> current;
    size_t selected{};
    std::string selectionError;
    const char* step="selecting the mission";
    std::string title() const {
        if(!selectionError.empty() || choices.empty()) return prefs.scene.empty()?"Live background":prefs.scene;
        return choices[selected].name;
    }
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
    void select(gpu::Device* device,const data::Library& library) {
        retire(device);
        disabled=false; selected=0;
        current.reset();
        selectionError.clear();
        still={};
        if(prefs.scene!="random") {
            if(prefs.scene.empty()) selectionError="Missing or empty assets/default-background.txt";
            else if(std::none_of(choices.begin(),choices.end(),[&](auto& c){return c.id==prefs.scene;}))
                selectionError="Mission "+prefs.scene+" was not found in the loaded packages.";
        } else if(choices.empty()) selectionError="No live backgrounds are installed.";
        if(!selectionError.empty()) return;
        if(prefs.scene=="random") selected=size_t(GetTickCount64()%choices.size());
        else for(size_t i=0;i<choices.size();++i) if(choices[i].id==prefs.scene) selected=i;
        auto& id=choices[selected].id;
        try {
            data::Library active(library.catalog,id,true,false);
            current.emplace(active,id);
            still.read(current->preview);
        } catch(const std::exception& e) {selectionError=id+" "+e.what();}
    }
    void discover(const data::Library& library,gpu::Device* device) {
        choices.clear();
        for(auto& [id,name]:library.previews) choices.push_back({id,name});
        select(device,library);
    }
    template<class Owner>
    void makeSheet(HDC dc,int w,int h,Owner& owner) {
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
        drawMenu(mem,w,h,owner,dc && prefs.live && !disabled && prefs.motion);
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
        bool browsing=m.page==Owner::play || m.page==Owner::contentPage;
        auto window=m.window;
        if(m.page==Owner::loading) {
            if(visible) hide(m.device.get());
            return INFINITE;
        }
        if(!prefs.live || disabled) return INFINITE;
        step="selecting the mission";
        if(!selectionError.empty()) throw std::runtime_error(selectionError);
        if(IsIconic(window) || GetForegroundWindow()!=window) {
            audio.reset(); last={}; return INFINITE;
        }
        RECT rect{}; GetClientRect(window,&rect);
        int w=rect.right,h=rect.bottom;
        if(w<2 || h<2) return INFINITE;
        int rw=std::max(2,int(w*prefs.scale/100)),rh=std::max(2,int(h*prefs.scale/100));
        if(!scene) {
            UpdateWindow(window);
            step="starting Vulkan and the mission loader";
            scene=std::make_unique<backdrop::Playback>(m.graphics(),current.value(),rw,rh);
        }
        step="loading the live background";
        if(!scene->loaded()) return 20;
        auto now=Time::now();
        bool resized=rw!=scene->width || rh!=scene->height;
        if(browsing) { audio.reset(); last={}; }
        bool advance=!browsing && prefs.motion && now>=due;
        bool motionChanged=prefs.motion!=scene->moving;
        if(motionChanged) { last={}; audio.reset(); }
        if(resized || advance || dirty || motionChanged) {
            if(motionChanged || resized || (advance && last!=Time::time_point{})) {
                double dt=last==Time::time_point{} ? 0 : std::chrono::duration<double>(now-last).count();
                step="updating the live mission";
                scene->render(std::min(dt,.05),rw,rh,prefs.motion);
            }
            if(advance || (resized && !browsing)) {
                last=now;
                due=now+std::chrono::microseconds(prefs.fps?1000000/prefs.fps:0);
            }
            step="displaying the menu";
            if(dirty || resized) makeSheet(nullptr,w,h,m);
            scene->renderer->menu(w,h,(dirty || resized)?labels.data():nullptr);
            visible=true; dirty=false;
        }
        if(browsing) return INFINITE;
        if(!m.options.mute && prefs.volume) {
            step="playing background audio";
            if(!audio) audio=std::make_unique<Audio>();
            auto& world=*scene->scene;
            BindingScope bind(world.pin);
            auto t=float(scene->clock.elapsed);
            world.events.play(audio->mixer,world.view,t,prefs.motion);
            auto ears=spatialise(world.view,world.spec.chassis?world.prop().body.pose.o:world.view.camera(),1.f);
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
