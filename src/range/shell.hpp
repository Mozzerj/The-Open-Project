// windows.cpp uses this file to own one window across the menu, loading and gameplay.
// It uses Win32 for menu input and the content library for validated mission choices.
#pragma once
#include "content.hpp"
#include <shellapi.h>
#include <memory>

namespace top::range::shell {
inline std::wstring wide(const std::string& text) {
    int n=MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),nullptr,0);
    std::wstring out(n,L' ');
    if(n) MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),out.data(),n);
    return out;
}
struct Options {
    bool mods=false,full=true,scope=true,mute=false,stats=false;
    static constexpr std::array<int,6> distances{-1,5000,10000,15000,25000,0};
    unsigned landscape{};
    std::set<std::string> disabled;
    void read() {
        Options value;
        std::ifstream file("profile.ini");
        if(!(file>>value.mods>>value.full>>value.scope>>value.mute>>value.stats)) return;
        // Older profiles ended the first line immediately after the stats flag.
        std::string tail;
        std::getline(file,tail);
        std::istringstream extra(tail);
        if(!(extra>>value.landscape) || value.landscape>=distances.size()) value.landscape=0;
        for(std::string line;std::getline(file,line);) if(!line.empty()) value.disabled.insert(line);
        *this=value;
    }
    void save() const {
        std::ofstream file("profile.ini");
        file<<mods<<' '<<full<<' '<<scope<<' '<<mute<<' '<<stats<<' '<<landscape<<'\n';
        for(auto& path:disabled) file<<path<<'\n';
        if(!file.flush()) throw std::runtime_error("Cannot write profile.ini. Extract to a writable folder.");
    }
};
inline bool player=false,preview=false;
inline std::string endpoint;
inline int campaignSlot{};
inline bool duplicateSlot{};
inline std::wstring executable() {
    std::wstring file(32768,0);
    auto n=GetModuleFileNameW(nullptr,file.data(),DWORD(file.size()));
    if(!n || n>=file.size()) throw std::runtime_error("Cannot locate player");
    file.resize(n);
    return file;
}
struct Menu {
    bool entering=false;
    std::wstring address;
    enum Page {home,play,settings,contentPage,loading};
    Page page=home;
    Options options;
    std::unique_ptr<data::Library> library;
    std::vector<std::string> ids,files;
    std::vector<std::wstring> rows;
    int selected=0,scroll=0;
    HWND window{};
    WNDPROC sessionEvents{};
    void (*layout)(HWND,bool){};
    bool inGame=false,closing=false;
    bool cancelling=false;
    static constexpr int visible=7;
    void refresh() {
        auto next=std::make_unique<data::Library>("assets/package.json",options.mods?"Mods":"",true,options.disabled);
        library=std::move(next);
        ids.clear();
        for(auto& [id,m]:library->missions) ids.push_back(id);
    }
    void show(Page p,int index=0) {
        page=p; selected=index; scroll=std::max(0,selected-visible+1);
        auto state=[](bool value){return value?L"On":L"Off";};
        rows.clear();
        switch(p) {
        case home: rows={L"Play",L"Content",L"Creator",L"Settings",L"Exit"}; break;
        case play:
            for(auto& id:ids) rows.push_back(wide(library->missions.at(id).name));
            rows.push_back(L"Back"); break;
        case settings:
            rows={std::wstring(L"Fullscreen     /     ")+state(options.full),
                  std::wstring(L"Scope view     /     ")+state(options.scope),
                  std::wstring(L"Mute audio     /     ")+state(options.mute),
                  std::wstring(L"Performance     /     ")+state(options.stats),
                  std::wstring(L"Landscape     /     ")+(options.landscape==0 ? L"Map default" :
                    Options::distances[options.landscape]==0 ? L"Unlimited" :
                    std::to_wstring(Options::distances[options.landscape]/1000)+L" km"),L"Back"}; break;
        case contentPage:
            rows={options.mods?L"Profile     /     With mods":L"Profile     /     Base game",
                  L"Open Mods folder",L"Open Missions folder",L"Reload packages"};
            files.clear();
            for(std::string root:{"Mods","Missions"}) for(auto& file:top::content::manifests(root)) {
                auto path=file.lexically_relative(root).generic_string();
                if(root=="Missions") path=root+"/"+path;
                files.push_back(path);
                rows.push_back((options.disabled.contains(path)?L"[ ]  ":L"[+]  ")+wide(path));
            }
            rows.push_back(L"Back"); break;
        case loading: break;
        }
        InvalidateRect(window,nullptr,FALSE);
    }
    void open(const wchar_t* file) {
        auto path=std::filesystem::absolute(file);
        if(!std::filesystem::exists(path) ||
           INT_PTR(ShellExecuteW(window,L"open",path.c_str(),nullptr,nullptr,SW_SHOW))<=32)
            throw std::runtime_error("Cannot open "+path.string());
    }
    static bool enteringInput(Menu& menu,UINT msg,WPARAM key) {
        if(menu.entering) {
            if(msg==WM_CHAR) {
                if(key==8 && !menu.address.empty()) menu.address.pop_back();
                else if(((key>='0' && key<='9') || key=='.') && menu.address.size()<15)
                    menu.address+=wchar_t(key);
            } else if(msg==WM_KEYDOWN && key==VK_ESCAPE) menu.entering=false;
            else if(msg==WM_KEYDOWN && key==VK_RETURN && !menu.address.empty()) menu.start(false,menu.address);
            else if(msg!=WM_KEYDOWN && msg!=WM_MOUSEMOVE && msg!=WM_LBUTTONDOWN && msg!=WM_MOUSEWHEEL) return false;
        } else if(msg==WM_KEYDOWN && menu.page==play && menu.selected<int(menu.ids.size()) &&
                  !menu.library->catalog.lookup(menu.ids.at(menu.selected),"mission").get("network_slots").empty()) {
            if(key=='H') menu.start(false,L"host");
            else if(key=='J') { menu.entering=true; menu.address.clear(); }
            else return false;
        } else return false;
        InvalidateRect(menu.window,nullptr,FALSE);
        return true;
    }
    void start(bool editing=false,std::wstring target={}) {
        options.save();
        cancelling=false;
        preview=editing;
        endpoint.assign(target.begin(),target.end());
        entering=false;
        show(loading,selected);
    }
    // Pump between expensive loading stages. Never enter gameplay from a
    // window callback or dispatch a second session while one is loading.
    bool continueLoading() {
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if(msg.message==WM_QUIT) { closing=true; return false; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        return !cancelling && !closing;
    }
    void toggleDisplay() {
        options.full=!options.full;
        layout(window,options.full);
        options.save();
        show(page,selected);
    }
    void choose() {
        if(page==loading) return;
        if(page==home) {
            if(selected==0) show(play);
            else if(selected==1) show(contentPage);
            else if(selected==2) open(L"Creator.html");
            else if(selected==3) show(settings);
            else DestroyWindow(window);
        } else if(selected+1==int(rows.size())) show(home);
        else if(page==play) start();
        else if(page==settings) {
            if(!selected) return toggleDisplay();
            bool* fields[]{&options.full,&options.scope,&options.mute,&options.stats};
            if(selected==4) options.landscape=(options.landscape+1)%Options::distances.size();
            else *fields[selected]=!*fields[selected];
            options.save(); show(page,selected);
        } else if(selected==1) open(L"Mods");
        else if(selected==2) open(L"Missions");
        else {
            auto old=options;
            if(!selected) options.mods=!options.mods;
            if(selected>=4) {
                auto& key=files.at(selected-4);
                if(!options.disabled.erase(key)) options.disabled.insert(key);
            }
            try { refresh(); } catch(...) {options=old; throw;}
            options.save(); show(contentPage);
        }
    }
    // Preserve the original menu coordinates on every monitor. Apply the
    // inverse transform to mouse events so letterboxing is never clickable.
    struct Canvas {
        int x,y,w,h;
        explicit Canvas(RECT r) {
            w=std::max(1,std::min(int(r.right),int(r.bottom)*888/560));
            h=std::max(1,w*560/888);
            x=(r.right-w)/2; y=(r.bottom-h)/2;
        }
    };
    void paint() {
        PAINTSTRUCT ps{};
        auto dc=BeginPaint(window,&ps);
        RECT client{}; GetClientRect(window,&client);
        auto fill=[&](RECT r,COLORREF c) {
            auto brush=CreateSolidBrush(c); FillRect(dc,&r,brush); DeleteObject(brush);
        };
        auto label=[&](int x,int y,int right,int size,COLORREF colour,const std::wstring& text) {
            auto font=CreateFontW(-size,0,0,0,size>25?600:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
            auto before=SelectObject(dc,font);
            SetBkMode(dc,TRANSPARENT); SetTextColor(dc,colour);
            RECT box{x,y,right,y+size+14};
            DrawTextW(dc,text.c_str(),-1,&box,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
            SelectObject(dc,before); DeleteObject(font);
        };
        constexpr auto white=RGB(230,235,228),accent=RGB(192,207,146),soft=RGB(156,169,168);
        fill(client,RGB(20,26,29));
        Canvas canvas(client);
        int saved=SaveDC(dc);
        SetMapMode(dc,MM_ANISOTROPIC);
        SetWindowExtEx(dc,888,560,nullptr);
        SetViewportExtEx(dc,canvas.w,canvas.h,nullptr);
        SetViewportOrgEx(dc,canvas.x,canvas.y,nullptr);
        fill({375,0,888,560},RGB(27,35,37));
        label(38,28,360,14,accent,L"T H E   O P E N   P R O J E C T");
        const wchar_t* titles[]{L"Main menu",L"Missions",L"Settings",L"Content",L"Loading"};
        label(36,58,360,32,white,titles[page]);
        for(int i=scroll;i<std::min(scroll+visible,int(rows.size()));++i) {
            int y=132+(i-scroll)*50;
            if(i==selected) {
                fill({36,y,340,y+45},RGB(51,63,62));
                fill({36,y,39,y+45},accent);
            }
            label(54,y+9,330,19,i==selected?white:soft,rows[i]);
        }
        if(!library || (page==loading && selected>=int(ids.size()))) {
            label(410,175,848,26,white,L"Preparing content");
        } else if(page==loading || (page==play && selected<int(ids.size()))) {
            auto& m=library->missions.at(ids.at(selected));
            label(412,135,848,15,accent,wide(m.id));
            label(410,175,848,32,white,wide(m.name));
            label(412,237,848,19,soft,L"World    /    "+wide(m.world));
            int t=int(m.hour*60);
            label(412,273,848,19,soft,L"Local time    /    "+std::to_wstring(t/60)+L":"+(t%60<10?L"0":L"")+std::to_wstring(t%60));
            if(m.hasVehicle) label(412,309,848,19,soft,std::to_wstring(m.chassis.count)+(m.chassis.walkable?L" wheels     /     Walkable cabin":L" wheels     /     Direct entry"));
            if(page==play) label(412,355,848,16,soft,m.script ?
                L"P    Local preview    /    F2    Fly    /    F10    Reload scripts" :
                L"P    Local preview    /    F2    Fly");
#ifdef TOP_NETWORK
            if(page==play && !library->catalog.lookup(m.id,"mission").get("network_slots").empty())
                label(412,390,848,16,accent,entering ? L"IPv4    "+address+L"_" : L"H    Host LAN     /     J    Join by IP");
#endif
            if(page==play && !entering && m.campaignSlots) {
                auto status=campaignSlot ? L"Slot "+std::to_wstring(campaignSlot) : std::wstring(L"Standard session");
                label(412,425,848,16,white,L"C    "+status);
                if(campaignSlot) label(412,452,848,15,soft,duplicateSlot ?
                    L"B    Fork into next slot on launch" : L"B    Duplicate    /    F11    Save in game");
            }
            if(page==loading) {
                label(412,413,848,18,accent,cancelling?L"Returning to menu":L"Preparing session");
                if(!cancelling) label(36,507,360,15,soft,L"Esc    Cancel loading");
            }
        } else {
            label(412,140,848,16,accent,options.mods?L"LOCAL   /   WITH MODS":L"LOCAL   /   BASE GAME");
            label(410,180,848,32,white,std::to_wstring(ids.size())+L" missions");
            label(412,245,848,18,soft,std::to_wstring(library->catalog.packages.size())+L" packages loaded");
            label(412,294,848,17,soft,L"Use the Mods or Missions folder, then enable mods");
            label(412,320,848,17,soft,L"or reload the active profile.");
        }
        if(page!=loading) label(38,507,840,15,soft,std::to_wstring(selected+1)+L" / "+std::to_wstring(rows.size())+L"      Arrows   Select       Enter   Confirm       Esc   Back");
        RestoreDC(dc,saved);
        EndPaint(window,&ps);
    }
    static LRESULT CALLBACK events(HWND w,UINT msg,WPARAM key,LPARAM l) {
        if(msg==WM_NCCREATE) SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams));
        auto self=reinterpret_cast<Menu*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(!self) return DefWindowProcW(w,msg,key,l);
        auto& m=*self;
        if(m.inGame) {
            if(msg==WM_CLOSE) m.closing=true;
            return m.sessionEvents(w,msg,key,l);
        }
        try {
            if(msg==WM_PAINT) { m.paint(); return 0; }
            if(msg==WM_DESTROY) { PostQuitMessage(0); return 0; }
            if(msg==WM_ERASEBKGND) return TRUE;
            if(m.page==loading) {
                if(msg==WM_CLOSE) { m.closing=true; return 0; }
                if(msg==WM_KEYDOWN && key==VK_ESCAPE) { m.cancelling=true; return 0; }
                return DefWindowProcW(w,msg,key,l);
            }
            if(msg==WM_SYSKEYDOWN && key==VK_RETURN && (l&(1L<<29))) {
                if(!(l&(1L<<30))) m.toggleDisplay();
                return 0;
            }
            {
#ifdef TOP_NETWORK
                if(enteringInput(m,msg,key)) return 0;
#endif
                int next=m.selected;
                if(msg==WM_KEYDOWN || msg==WM_MOUSEWHEEL) {
                    if(msg==WM_MOUSEWHEEL) next+=GET_WHEEL_DELTA_WPARAM(key)>0?-1:1;
                    else if(key==VK_ESCAPE) {
                        if(m.page==home) DestroyWindow(w); else m.show(home);
                        return 0;
                    } else if(key==VK_RETURN) { if(!(l&(1L<<30))) m.choose(); return 0; }
                    else if((key=='C' || key=='B') && m.page==play && m.selected<int(m.ids.size()) &&
                            m.library->missions.at(m.ids[m.selected]).campaignSlots) {
                        if(!(l&(1L<<30))) {
                            if(key=='C') {campaignSlot=(campaignSlot+1)%10; duplicateSlot=false;}
                            else if(campaignSlot) duplicateSlot=!duplicateSlot;
                            InvalidateRect(w,nullptr,FALSE);
                        }
                        return 0;
                    }
                    else if(key=='P' && m.page==play && m.selected<int(m.ids.size())) { m.start(true); return 0; }
                    else if(key==VK_DOWN) ++next;
                    else if(key==VK_UP) --next;
                } else if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN) {
                    RECT client{}; GetClientRect(w,&client);
                    Canvas canvas(client);
                    int x=(short(LOWORD(l))-canvas.x)*888/canvas.w;
                    int y=(short(HIWORD(l))-canvas.y)*560/canvas.h-132;
                    if(x<36 || x>340 || y<0 || y>=visible*50 || m.scroll+y/50>=int(m.rows.size())) return 0;
                    next=m.scroll+y/50;
                    if(msg==WM_LBUTTONDOWN) {m.selected=next; m.choose(); return 0;}
                }
                if(next!=m.selected && !m.rows.empty()) {
                    m.selected=std::clamp(next,0,int(m.rows.size())-1);
                    m.scroll=std::clamp(m.scroll,m.selected-visible+1,m.selected);
                    InvalidateRect(w,nullptr,FALSE);
                }
            }
        } catch(const std::exception& e) {
            MessageBoxW(w,wide(e.what()).c_str(),L"Content error",MB_ICONERROR);
            return 0;
        }
        return DefWindowProcW(w,msg,key,l);
    }
    template<class Launch>
    int run(WNDPROC handler,void (*resize)(HWND,bool),Launch launch) {
        sessionEvents=handler;
        layout=resize;
        std::filesystem::create_directories("Mods");
        std::filesystem::create_directories("Missions");
        options.read();
        if(!std::filesystem::is_regular_file("assets/package.json")) options.mods=true;
        WNDCLASSW wc{}; wc.lpfnWndProc=events; wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=L"OpenProjectMenu"; wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
        wc.style=CS_HREDRAW|CS_VREDRAW;
        if(!RegisterClassW(&wc)) throw std::runtime_error("Cannot register menu");
        window=CreateWindowW(wc.lpszClassName,L"The Open Project",WS_POPUP,
            0,0,1,1,nullptr,nullptr,wc.hInstance,this);
        if(!window) throw std::runtime_error("Cannot open menu");
        layout(window,options.full);
        show(loading); ShowWindow(window,SW_SHOW); UpdateWindow(window);
        try {refresh();} catch(const std::exception& e) {
            if(!options.mods || !std::filesystem::is_regular_file("assets/package.json")) throw;
            options.mods=false; refresh(); options.save();
            show(home);
            MessageBoxW(window,wide(e.what()).c_str(),L"Mods disabled",MB_ICONWARNING);
        }
        show(home);
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if(page!=loading) continue;
            UpdateWindow(window);
            int slot=campaignSlot;
            if(preview || (!endpoint.empty() && endpoint!="host") ||
               !library->missions.at(ids.at(selected)).campaignSlots) campaignSlot=0;
            duplicateSlot=duplicateSlot && campaignSlot;
            try {
                if(continueLoading()) launch(*this);
            } catch(const std::exception& e) {
                inGame=false;
                MessageBoxW(window,wide(e.what()).c_str(),L"Unable to play",MB_ICONERROR);
            }
            inGame=false;
            campaignSlot=slot;
            duplicateSlot=false;
            endpoint.clear();
            preview=false;
            if(closing) { DestroyWindow(window); break; }
            SetWindowTextW(window,L"The Open Project");
            show(play,selected);
            UpdateWindow(window);
        }
        return 0;
    }
};
}
