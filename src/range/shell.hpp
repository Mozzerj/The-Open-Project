// windows.cpp uses this file to own one window across the menu, loading and gameplay.
// It uses Win32 for menu input and the content library for validated mission choices.
#pragma once
#include "content.hpp"
#include "../creator/world_preview.hpp"
#include "control_editor.hpp"
#include "../game/ui/menu_layout.hpp"
#include "../game/ui/menu_preferences.hpp"
#include "../game/ui/mission_browser.hpp"
#include <shellapi.h>
#include <memory>
#include <optional>
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
#include "menu_windows.hpp"
#endif

namespace top::range::shell {
inline std::wstring wide(const std::string& text) {
    int n=MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),nullptr,0);
    std::wstring out(n,L' ');
    if(n) MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),out.data(),n);
    return out;
}
inline bool player=false,preview=false;
inline std::optional<creator::WorldPreview> worldPreview;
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
    MissionBrowser browser;
    DetailPages details;
    std::vector<std::string> files;
    std::vector<std::wstring> rows;
    int selected=0,scroll=0;
    HWND window{};
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
    // Window lifetime, independent of mission and backdrop lifetimes.
    std::unique_ptr<gpu::Device> device;
    Background background;
    gpu::Device& graphics() {
        if(!device) device=std::make_unique<gpu::Device>(window);
        return *device;
    }
    gpu::Device::Mode playMode() const {
        using Mode=gpu::Device::Mode;
        if(options.sync==Options::VSync::off) return Mode::eImmediate;
        if(options.sync==Options::VSync::on) return Mode::eFifo;
        return Mode::eMailbox;
    }
#endif
    WNDPROC sessionEvents{};
    void (*layout)(HWND,bool){};
    bool inGame=false,closing=false;
    bool cancelling=false;
    static constexpr int visible=MenuLayout::visible;
    void refresh() {
        auto next=std::make_unique<data::Library>("assets/package.json",options.mods?"Mods":"",true,options.disabled,std::string{},true);
        MissionBrowser choices;
        choices.build(*next);
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
        background.discover(*next,device.get());
#endif
        bind::profile.load(next->catalog,&next->issues); bind::profile.read();
        library=std::move(next);
        browser=std::move(choices);
        campaignSlot=0; duplicateSlot=false;
        entering=false; address.clear();
        if(page==play) show(play);
    }
    const PlayChoice* choice() const {
        if(!library || (page!=play && page!=loading)) return nullptr;
        auto& entries=browser.entries();
        return size_t(selected)<entries.size()?&entries[selected]:nullptr;
    }
    const data::Listing* selectedMission() const {
        auto item=choice();
        return item && !item->mission.empty()?&library->listings.at(item->mission):nullptr;
    }
    bool networkAvailable() const {
        auto mission=selectedMission();
        return mission && !library->catalog.lookup(mission->id,"mission").get("network_slots").empty();
    }
    void show(Page p,int index=0) {
        page=p; selected=index; scroll=std::max(0,selected-visible+1);
        details={};
        auto state=[](bool value){return value?L"On":L"Off";};
        rows.clear();
        switch(p) {
        case home: rows={L"Play",L"Creator",L"Content",L"Settings",L"Exit"}; break;
        case play:
            for(auto& item:browser.entries()) rows.push_back(wide(item.name));
            rows.push_back(L"Back"); break;
        case settings:
            rows={std::wstring(L"Fullscreen     /     ")+state(options.full),
                  std::wstring(L"Scope view     /     ")+state(options.scope),
                  std::wstring(L"Mute audio     /     ")+state(options.mute),
                  std::wstring(L"Performance     /     ")+state(options.stats),
                  std::wstring(L"Landscape     /     ")+(options.landscape==0 ? L"Map default" :
                    Options::distances[options.landscape]==0 ? L"Unlimited" :
                    std::to_wstring(Options::distances[options.landscape]/1000)+L" km")};
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
            {
                auto rate=[](unsigned fps){return fps?std::to_wstring(fps):std::wstring(L"Unlimited");};
                rows.push_back(L"Game FPS    /    "+rate(options.fps));
                const wchar_t* sync=options.sync==Options::VSync::automatic?L"Auto":state(options.sync==Options::VSync::on);
                if(device && !device->supports(playMode()))
                    sync=options.sync==Options::VSync::off?L"On (Off unavailable)":L"Auto (FIFO)";
                rows.push_back(std::wstring(L"VSync    /    ")+sync);
                auto& b=background.prefs;
                rows.push_back(std::wstring(L"Live scene    /    ")+state(b.live));
                rows.push_back(L"Scene    /    "+(b.scene=="random"?std::wstring(L"Random"):wide(background.title())));
                rows.push_back(L"Background    /    "+std::to_wstring(b.scale)+L"%");
                rows.push_back(L"Menu FPS    /    "+rate(b.fps));
                rows.push_back(L"Ambience    /    "+std::to_wstring(b.volume)+L"%");
                rows.push_back(std::wstring(L"Motion    /    ")+state(b.motion));
            }
#endif
            rows.push_back(L"Controls");rows.push_back(L"Back"); break;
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
        case loading:
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
            background.hide(device.get());
#endif
            break;
        }
        repaint();
    }
    void back() {
        if(page==play) {
            campaignSlot=0; duplicateSlot=false;
            int previous=browser.back();
            if(previous>=0) return show(play,previous);
        }
        show(home);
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
        } else if(msg==WM_KEYDOWN && menu.page==play && (key=='H' || key=='J') && menu.networkAvailable()) {
            if(key=='H') menu.start(false,L"host");
            else { menu.entering=true; menu.address.clear(); }
        } else return false;
        menu.repaint();
        return true;
    }
    void start(bool editing=false,std::wstring target={}) {
        if(page!=play || !selectedMission()) return;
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
            if(selected==0) {browser.reset(); show(play);}
            else if(selected==2) show(contentPage);
            else if(selected==1) open(std::filesystem::exists(L"Creator.bat") ? L"Creator.bat" : L"Creator.html");
            else if(selected==3) show(settings);
            else DestroyWindow(window);
        } else if(selected+1==int(rows.size())) back();
        else if(page==play) {
            if(selectedMission()) start();
            else if(browser.enter(selected)) show(play);
        }
        else if(page==settings) {
            if(selected+2==int(rows.size())){bind::editor(window);repaint();return;}
            if(!selected) return toggleDisplay();
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
            auto cycle=[](auto& value,const auto& set){
                auto i=std::find(set.begin(),set.end(),value);
                value=(i==set.end() || ++i==set.end())?set.front():*i;
            };
            if(selected==5 || selected==6) {
                if(selected==5) cycle(options.fps,Options::rates);
                else cycle(options.sync,Options::syncModes);
                options.save(); show(page,selected); return;
            }
            if(selected>=7) {
                auto& b=background.prefs;
                switch(selected) {
                case 7: b.live=!b.live; background.disabled=false; background.retire(device.get()); break;
                case 8: {
                    size_t next=b.scene=="random" || !background.selectionError.empty()?0:background.selected+1;
                    b.scene=next<background.choices.size()?background.choices[next].id:"random";
                    background.select(device.get(),*library); break;
                }
                case 9: cycle(b.scale,b.scales); break;
                case 10: cycle(b.fps,b.rates); break;
                case 11: b.volume=b.volume>=100?0:b.volume+10; break;
                case 12: b.motion=!b.motion; break;
                }
                b.save(); show(page,selected); return;
            }
#endif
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
    static void missionInfo(std::vector<std::wstring>& lines,const data::Listing& m) {
        int t=int(m.hour*60);
        lines.push_back(L"World    /    "+wide(m.world));
        lines.push_back(L"Local time    /    "+std::to_wstring(t/60)+(t%60<10?L":0":L":")+std::to_wstring(t%60));
        if(!m.vehicle.empty()) lines.push_back(wide(m.vehicle));
    }
    MenuSheet sheet() const {
        MenuSheet s;
        auto& lines=s.details;
        if(page==home) {
            s.footer=L"Enter    Select       Esc    Exit";
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
            if(!background.prefs.live) s.footer+=L"       Live scene is off in Settings";
            else if(background.disabled) s.footer+=L"       Live scene failed. Toggle Live scene in Settings to retry.";
            else if(!background.prefs.motion) s.footer+=L"       Motion is off in Settings";
#endif
            return s;
        }
        auto mission=selectedMission();
        if(page==loading) {
            s.title=cancelling?L"RETURNING":L"LOADING";
            if(!library) s.footer=L"Preparing content";
            else if(!cancelling) s.footer=L"Esc    Cancel loading";
        } else {
            if(page==play) {
                constexpr const wchar_t* levels[]{L"PLAY    /    GAME MODE",L"PLAY    /    MAP",L"PLAY    /    MISSION"};
                s.title=levels[browser.depth()];
            } else s.title=page==settings?L"SETTINGS":L"CONTENT";
            s.footer=page==settings?L"Enter    Change":L"Enter    Select";
            if(page==play && mission) s.footer=L"Enter    Play";
            if(entering) s.footer=L"Enter    Join       Esc    Cancel";
            else s.footer+=L"       Esc    Back";
            if(rows.size()>visible)
                s.footer+=L"       "+std::to_wstring(selected+1)+L" / "+std::to_wstring(rows.size());
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
            if(page==settings && selected==6) {
                if(options.sync==Options::VSync::automatic) s.footer+=L"       Auto prefers Mailbox and falls back to FIFO.";
                else if(options.sync==Options::VSync::off)
                    s.footer+=L"       Off can cause tearing. Unsupported displays use VSync.";
                else s.footer+=L"       Synchronise gameplay to the display.";
            }
#endif
        }
        if(page==contentPage) {
            lines={options.mods?L"With mods":L"Base game",
                   std::to_wstring(library->listings.size())+L" missions",
                   std::to_wstring(library->catalog.packages.size())+L" packages discovered",
                   L"Add packages to Mods or Missions.",L"Reload packages to refresh the list."};
            for(auto& issue:library->issues) lines.push_back(wide(issue));
            if(selected>=4 && selected-4<int(files.size())) lines.push_back(wide(files[selected-4]));
        } else if(page==loading && mission) {
            lines={wide(mission->name),wide(mission->id)};
            missionInfo(lines,*mission);
        } else if(page==play) {
            auto item=choice();
            if(!item) {
                if(browser.entries().empty()) lines={L"No missions loaded",L"Check your packages in Content."};
                return s;
            }
            lines.push_back(wide(item->name));
            for(auto& line:item->details) lines.push_back(wide(line));
            if(!mission) return s;
            lines.push_back(L"MISSION");
            missionInfo(lines,*mission);
            auto& actions=s.actions;
            actions.push_back(mission->script?L"P  Preview     F2  Fly     F10  Reload scripts":L"P  Preview     F2  Fly");
#ifdef TOP_NETWORK
            if(networkAvailable())
                actions.push_back(entering?L"IPv4    "+address+L"_":L"H    Host LAN      J    Join by IP");
#endif
            if(!entering && mission->campaignSlots) {
                actions.push_back(campaignSlot?L"C    Slot "+std::to_wstring(campaignSlot):L"C    Standard session");
                if(campaignSlot) actions.push_back(duplicateSlot?L"B  Fork into next slot on launch":L"B  Duplicate     F11  Save in game");
            }
        }
        return s;
    }
    MenuLayout bounds(int w,int h) const {
        return {w,h,page==home,page==play || page==contentPage};
    }
    void repaint() {
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
        if(background.visible) { background.dirty=true; return; }
#endif
        InvalidateRect(window,nullptr,FALSE);
    }
    void paint() {
        PAINTSTRUCT ps{};
        auto dc=BeginPaint(window,&ps);
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
        RECT client{}; GetClientRect(window,&client);
        if(!background.visible && client.right>0 && client.bottom>0)
            background.makeSheet(dc,client.right,client.bottom,*this);
        background.dirty=true;
#else
        (void)dc;
#endif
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
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
            if(msg==WM_ACTIVATE || msg==WM_SIZE) InvalidateRect(w,nullptr,FALSE);
#endif
            if(msg==WM_PAINT) { m.paint(); return 0; }
            if(msg==WM_DESTROY) { PostQuitMessage(0); return 0; }
            if(msg==WM_ERASEBKGND) return TRUE;
            if(m.page==loading) {
                if(msg==WM_CLOSE) { m.closing=true; return 0; }
                if(msg==WM_KEYDOWN && key==VK_ESCAPE) { m.cancelling=true; m.repaint(); return 0; }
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
                    if(msg==WM_MOUSEWHEEL) {
                        int step=GET_WHEEL_DELTA_WPARAM(key)>0?-1:1;
                        if(m.page==play && m.details.count>1) {
                            POINT mouse{short(LOWORD(l)),short(HIWORD(l))};
                            RECT client{}; GetClientRect(w,&client);
                            if(ScreenToClient(w,&mouse) && mouse.x>=m.bounds(client.right,client.bottom).right) {
                                if(m.details.move(step)) m.repaint();
                                return 0;
                            }
                        }
                        next+=step;
                    }
                    else if(m.page==play && (key==VK_PRIOR || key==VK_NEXT)) {
                        if(m.details.move(key==VK_PRIOR?-1:1)) m.repaint();
                        return 0;
                    }
                    else if(key==VK_ESCAPE) {
                        if(l&(1L<<30)) return 0;
                        if(m.page==home) DestroyWindow(w); else m.back();
                        return 0;
                    } else if(key==VK_RETURN) { if(!(l&(1L<<30))) m.choose(); return 0; }
                    else if((key=='C' || key=='B') && m.page==play && m.selectedMission() &&
                            m.selectedMission()->campaignSlots) {
                        if(!(l&(1L<<30))) {
                            if(key=='C') {campaignSlot=(campaignSlot+1)%10; duplicateSlot=false;}
                            else if(campaignSlot) duplicateSlot=!duplicateSlot;
                            m.repaint();
                        }
                        return 0;
                    }
                    else if(key=='P' && m.page==play) { m.start(true); return 0; }
                    else if(key==VK_DOWN) ++next;
                    else if(key==VK_UP) --next;
                } else if(msg==WM_MOUSEMOVE || msg==WM_LBUTTONDOWN) {
                    RECT client{}; GetClientRect(w,&client);
                    next=m.bounds(client.right,client.bottom).hit(short(LOWORD(l)),short(HIWORD(l)),m.scroll,int(m.rows.size()));
                    if(next<0) return 0;
                }
                if(!m.rows.empty()) next=std::clamp(next,0,int(m.rows.size())-1);
                if(next!=m.selected && !m.rows.empty()) {
                    m.selected=next;
                    m.details={};
                    if(m.page==play) {campaignSlot=0; duplicateSlot=false;}
                    m.scroll=std::clamp(m.scroll,m.selected-visible+1,m.selected);
                    m.repaint();
                }
                if(msg==WM_LBUTTONDOWN) {m.choose(); return 0;}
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
        if(!worldPreview) {
            std::filesystem::create_directories("Mods");
            std::filesystem::create_directories("Missions");
        }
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
        if(worldPreview) {
            // A one-shot player uses this window and Vulkan device, but never
            // discovers installed mods, starts the backdrop or enters the lobby.
            preview=true;
            endpoint.clear();
            library=worldPreview->open();
            if(continueLoading()) launch(*this);
            DestroyWindow(window);
            return 0;
        }
        try {refresh();} catch(const std::exception& e) {
            if(!options.mods || !std::filesystem::is_regular_file("assets/package.json")) throw;
            options.mods=false; refresh(); options.save();
            show(home);
            MessageBoxW(window,wide(e.what()).c_str(),L"Mods disabled",MB_ICONWARNING);
        }
        show(home);
        MSG msg{};
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
        for(;;) {
            DWORD timeout=INFINITE;
            try { timeout=background.pump(*this); }
            catch(const std::exception& e) {
                auto reason=background.title()+" failed while "+background.step+".\n\n"+e.what();
                std::ofstream log("build/menu.log",std::ios::app);
                log<<reason<<std::endl;
                if(log) reason+="\n\nDetails saved in build/menu.log.";
                reason+="\nToggle Live scene in Settings to retry or choose another scene.";
                background.disabled=true;
                background.retire(device.get());
                InvalidateRect(window,nullptr,FALSE);
                MessageBoxW(window,wide(reason).c_str(),L"Live background unavailable",MB_OK|MB_ICONWARNING);
            }
            if(MsgWaitForMultipleObjectsEx(0,nullptr,timeout,QS_ALLINPUT,MWMO_INPUTAVAILABLE)==WAIT_FAILED)
                throw std::runtime_error("Menu input wait failed");
            if(!PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) continue;
            if(msg.message==WM_QUIT) break;
#else
        while(GetMessageW(&msg,nullptr,0,0)>0) {
#endif
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if(!IsWindow(window)) break;
            if(page!=loading) continue;
#if defined(TOP_VULKAN) && defined(TOP_PLAYER)
            UpdateWindow(window);
            if(auto& live=background.scene) {
                live->loader.request_stop();
                // A driver call already in progress may take time to finish.
                // Keep processing Escape and close while it owns the device.
                while(!live->ready.load() && !closing) {
                    continueLoading();
                    MsgWaitForMultipleObjectsEx(0,nullptr,16,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                }
            }
            background.retire(device.get());
#endif
            UpdateWindow(window);
            int slot=campaignSlot;
            if(preview || (!endpoint.empty() && endpoint!="host") ||
               !selectedMission()->campaignSlots) campaignSlot=0;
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
