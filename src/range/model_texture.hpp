// Both renderers decode opaque UV0 base colour once during model upload.
// Platform codecs are already shipped for UI artwork. Never load a URI here.
#pragma once
#include "model_colour.hpp"
#include <algorithm>
#include <array>
#include <vector>
#include <cstring>
#include <stdexcept>
#ifdef _WIN32
#include <wincodec.h>
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"ole32.lib")
#else
extern "C" {
struct _cairo_surface;
_cairo_surface* cairo_image_surface_create_from_png_stream(int(*)(void*,unsigned char*,unsigned),void*);
void cairo_surface_destroy(_cairo_surface*);
int cairo_surface_status(_cairo_surface*);
unsigned char* cairo_image_surface_get_data(_cairo_surface*);
int cairo_image_surface_get_stride(_cairo_surface*);
int cairo_image_surface_get_format(_cairo_surface*);
}
#endif

namespace top::range {
struct ModelPixels {
    unsigned width{},height{};
    std::vector<unsigned char> rgba;
#ifdef _WIN32
    template<class T> struct Ref { T* p{}; ~Ref(){if(p)p->Release();} };
#endif
    explicit ModelPixels(const std::vector<unsigned char>& src) {
        auto fail=[](){throw std::runtime_error("Use an opaque PNG model texture up to 4096 by 4096");};
        if(src.size()<33 || std::memcmp(src.data(),"\x89PNG\r\n\x1a\n",8) ||
           std::memcmp(src.data()+12,"IHDR",4)) fail();
        auto dimension=[&](int i){
            if(src[i] || src[i+1]) fail();
            return unsigned(src[i+2])*256+src[i+3];
        };
        width=dimension(16);height=dimension(20);
        if(!width || !height || width>4096 || height>4096) fail();
        rgba.resize(width*height*4);
#ifdef _WIN32
        struct Scope {
            HRESULT result=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            ~Scope(){if(SUCCEEDED(result)) CoUninitialize();}
        } scope;
        Ref<IWICImagingFactory> f;
        Ref<IWICStream> stream;
        Ref<IWICBitmapDecoder> decoder;
        Ref<IWICBitmapFrameDecode> frame;
        Ref<IWICFormatConverter> converter;
        UINT w=0,h=0;
        if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,
                  IID_IWICImagingFactory,reinterpret_cast<void**>(&f.p))) ||
           FAILED(f.p->CreateStream(&stream.p)) ||
           FAILED(stream.p->InitializeFromMemory(const_cast<BYTE*>(src.data()),DWORD(src.size()))) ||
           FAILED(f.p->CreateDecoderFromStream(stream.p,nullptr,WICDecodeMetadataCacheOnDemand,&decoder.p)) ||
           FAILED(decoder.p->GetFrame(0,&frame.p)) || FAILED(frame.p->GetSize(&w,&h)) || w!=width || h!=height ||
           FAILED(f.p->CreateFormatConverter(&converter.p)) ||
           FAILED(converter.p->Initialize(frame.p,GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,
                                         nullptr,0,WICBitmapPaletteTypeCustom)) ||
           FAILED(converter.p->CopyPixels(nullptr,4*w,UINT(rgba.size()),rgba.data()))) fail();
#else
        struct Reader {const unsigned char* p;size_t left;} reader{src.data(),src.size()};
        auto read=[](void* closure,unsigned char* dest,unsigned n){
            auto& r=*static_cast<Reader*>(closure);
            if(n>r.left) return 10;
            std::memcpy(dest,r.p,n);r.left-=n;r.p+=n;return 0;
        };
        auto* image=cairo_image_surface_create_from_png_stream(read,&reader);
        struct Scope { _cairo_surface* s; ~Scope(){cairo_surface_destroy(s);} } scope{image};
        if(cairo_surface_status(image) || cairo_image_surface_get_format(image)>1) fail();
        for(unsigned y=0;y<height;y++) {
            auto* row=cairo_image_surface_get_data(image)+y*cairo_image_surface_get_stride(image);
            for(unsigned x=0;x<width;x++) {
                auto* p=&rgba[4*(width*y+x)];
                p[0]=row[4*x+2];p[1]=row[4*x+1];p[2]=row[4*x];p[3]=255;
            }
        }
#endif
    }
    // Fallback for devices without sRGB linear blits. Average in linear
    // light, covering the full previous image even on an odd last row.
    void buildLevels() {
        static const auto decode=[] {
            std::array<float,256> lut;
            for(unsigned i=0;i<lut.size();++i) lut[i]=modelLinear(i/255.f);
            return lut;
        }();
        size_t bytes=0;
        for(unsigned w=width,h=height;;w=std::max(1u,w/2),h=std::max(1u,h/2)) {
            bytes+=4*w*h;
            if(w==1 && h==1) break;
        }
        rgba.resize(bytes);
        unsigned w=width,h=height;
        auto* src=rgba.data();
        while(w>1 || h>1) {
            unsigned nx=std::max(1u,w/2),ny=std::max(1u,h/2);
            auto* dst=src+4*w*h;
            for(unsigned y=0;y<ny;++y) for(unsigned x=0;x<nx;++x) {
                // Compute overlaps in integer units of 1/nx and 1/ny.
                float sum[3]{};
                for(unsigned j=y*h/ny;j*ny<(y+1)*h;++j) {
                    auto dy=std::min((j+1)*ny,(y+1)*h)-std::max(j*ny,y*h);
                    for(unsigned i=x*w/nx;i*nx<(x+1)*w;++i) {
                        auto dx=std::min((i+1)*nx,(x+1)*w)-std::max(i*nx,x*w);
                        for(unsigned k=0;k<3;++k) sum[k]+=dx*dy*decode[src[4*(j*w+i)+k]];
                    }
                }
                for(unsigned k=0;k<3;++k)
                    dst[4*(y*nx+x)+k]=static_cast<unsigned char>(modelSrgb(sum[k]/(w*h))*255+.5f);
                dst[4*(y*nx+x)+3]=255;
            }
            src=dst; w=nx; h=ny;
        }
    }
};
}
