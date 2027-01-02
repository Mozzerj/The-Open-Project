// kit_art.hpp uses this file to rasterise flat interface elements into the overlay.
// It uses pixel buffers for colour blending without backend-specific draw calls.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <stdexcept>
#include <vector>
#include <map>
#include <tuple>
#ifdef _WIN32
#include <windows.h>
#else
// Minimal Cairo runtime interface for the Linux Vulkan presentation test.
// Neither the simulation nor the Windows client links Cairo.
extern "C" {
struct _cairo_surface;
struct _cairo;
_cairo_surface* cairo_image_surface_create_for_data(unsigned char*,int,int,int,int);
_cairo* cairo_create(_cairo_surface*);
void cairo_select_font_face(_cairo*,const char*,int,int);
void cairo_set_font_size(_cairo*,double);
void cairo_set_source_rgb(_cairo*,double,double,double);
void cairo_move_to(_cairo*,double,double);
void cairo_show_text(_cairo*,const char*);
void cairo_surface_flush(_cairo_surface*);
void cairo_surface_mark_dirty(_cairo_surface*);
void cairo_surface_destroy(_cairo_surface*);
void cairo_destroy(_cairo*);
}
#endif

namespace top::range {
// Render white on black, then composite coverage into the transparent
// panel. Native fonts stay on the host. No bundled font assets.
class PanelText {
public:
    static constexpr int width=720,height=40;
private:
#ifdef _WIN32
    HDC dc{};
    HBITMAP image{};
    HGDIOBJ previous{};
    void* bits{};
#else
    std::vector<unsigned> pixels=std::vector<unsigned>(width*height);
    _cairo_surface* surface{};
    _cairo* context{};
#endif
public:
    PanelText(const PanelText&)=delete;
    PanelText& operator=(const PanelText&)=delete;
    PanelText() {
#ifdef _WIN32
        BITMAPINFO desc{};
        desc.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        desc.bmiHeader.biWidth=width;
        desc.bmiHeader.biHeight=-height;
        desc.bmiHeader.biPlanes=1;
        desc.bmiHeader.biBitCount=32;
        dc=CreateCompatibleDC(nullptr);
        image=CreateDIBSection(dc,&desc,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dc || !image) {
            if(image) DeleteObject(image);
            if(dc) DeleteDC(dc);
            throw std::runtime_error("Could not allocate inventory text surface");
        }
        previous=SelectObject(dc,image);
        SetTextColor(dc,RGB(255,255,255));
        SetBkMode(dc,TRANSPARENT);
        SetTextAlign(dc,TA_BASELINE|TA_LEFT);
#else
        surface=cairo_image_surface_create_for_data(reinterpret_cast<unsigned char*>(pixels.data()),0,width,height,width*4);
        context=cairo_create(surface);
        cairo_set_source_rgb(context,1,1,1);
#endif
    }
    ~PanelText() {
#ifdef _WIN32
        SelectObject(dc,previous);
        DeleteObject(image);
        DeleteDC(dc);
#else
        cairo_destroy(context);
        cairo_surface_destroy(surface);
#endif
    }
    const unsigned* mask(const std::string& s,int size,bool bold) {
#ifdef _WIN32
        auto font=CreateFontW(-size,0,0,0,bold ? FW_SEMIBOLD : FW_NORMAL,FALSE,FALSE,FALSE,
            DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,
            DEFAULT_PITCH,L"Segoe UI");
        if(!font) throw std::runtime_error("Could not create inventory font");
        auto prior=SelectObject(dc,font);
        PatBlt(dc,0,0,width,height,BLACKNESS);
        TextOutA(dc,0,30,s.data(),int(s.size()));
        GdiFlush();
        SelectObject(dc,prior);
        DeleteObject(font);
        return static_cast<const unsigned*>(bits);
#else
        cairo_surface_flush(surface);
        std::fill(pixels.begin(),pixels.end(),0);
        cairo_surface_mark_dirty(surface);
        cairo_select_font_face(context,"Open Sans",0,bold ? 1 : 0);
        cairo_set_font_size(context,size);
        cairo_move_to(context,0,30);
        cairo_show_text(context,s.c_str());
        cairo_surface_flush(surface);
        return pixels.data();
#endif
    }
};

class PanelCanvas {
    static constexpr int w=1280,h=900;
    PanelText font;
    static unsigned rgba(unsigned c,unsigned a=255) {
        return (a<<24)|((c&255)<<16)|(c&0xff00)|(c>>16);
    }
protected:
    int margin{};
    void blend(int x,int y,unsigned c,float opacity) {
        x+=margin;
        if(unsigned(x)>=unsigned(w+margin) || unsigned(y)>=h || opacity<=0) return;
        auto& dst=pixels[y*(w+margin)+x];
        if(opacity>=1) { dst=rgba(c); return; }
        unsigned src=rgba(c),a=unsigned(opacity*255+.5f),b=255-a;
        dst=((((src&0xff00ff)*a+(dst&0xff00ff)*b+0x800080)>>8)&0xff00ff) |
            ((((src&0xff00)*a+(dst&0xff00)*b+0x8000)>>8)&0xff00) |
            ((a+((dst>>24)*b)/255)<<24);
    }
private:
    struct Coverage { std::uint16_t x; std::uint8_t y,alpha; };
    std::map<std::tuple<std::string,int,bool>,std::vector<Coverage>> labels;
protected:
    void text(int x,int baseline,const std::string& s,int size,unsigned tint,bool bold=false) {
        // Cache coverage only so selections can change ink without another
        // font rasterisation. Bound changing capacity and countdown strings.
        if(labels.size()>=192) labels.clear();
        auto [it,inserted]=labels.try_emplace(std::make_tuple(s,size,bold));
        if(inserted) {
            const auto* raster=font.mask(s,size,bold);
            for(int j=0;j<PanelText::height;++j) for(int i=0;i<PanelText::width;++i) {
                auto a=std::uint8_t(raster[j*PanelText::width+i]&255);
                if(a) it->second.push_back({std::uint16_t(i),std::uint8_t(j),a});
            }
        }
        for(auto p:it->second) blend(x+p.x,baseline+p.y-30,tint,float(p.alpha)/255);
    }
    void box(int x,int y,int width,int height,unsigned c,unsigned a=255) {
        int lo=std::max(-margin,x),hi=std::min(w,x+width);
        if(hi<=lo) return;
        for(int j=std::max(0,y);j<std::min(h,y+height);++j)
            std::fill_n(pixels.data()+j*(w+margin)+margin+lo,hi-lo,rgba(c,a));
    }
    void line(int x,int y,int x2,int y2,float thickness,unsigned c) {
        int p=int(thickness*.5f)+1;
        float dx=float(x2-x),dy=float(y2-y),k=1/std::max(1.f,dx*dx+dy*dy);
        for(int j=std::min(y,y2)-p;j<=std::max(y,y2)+p;++j)
            for(int i=std::min(x,x2)-p;i<=std::max(x,x2)+p;++i) {
                float a=std::clamp(((i-x)*dx+(j-y)*dy)*k,0.f,1.f);
                float u=i-x-a*dx,v=j-y-a*dy;
                blend(i,j,c,thickness*.5f+.5f-std::sqrt(u*u+v*v));
            }
    }
public:
    std::vector<std::uint32_t> pixels;
};
struct Meter : PanelCanvas {
    static constexpr int width=448,height=148;
    unsigned revision{};
    void update(const std::vector<std::string>& lines) {
        margin=width-1280;
        pixels.assign(width*900,0);
        box(-margin,0,width,std::min(height,int(lines.size())*22+16),0x10191e,215);
        int y=22;
        for(auto& line:lines) {
            text(12-margin,y,line,16,y==22 ? 0x97e5c3 : 0xf0f4f6);
            y+=22;
        }
        ++revision;
    }
};
} // namespace top::range
