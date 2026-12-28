// Controls opens this local draft editor. The parent owns Apply, Cancel,
// import and export. Poll devices only while the preview is visible.
#pragma once
#include "flight_devices.hpp"
#ifdef TOP_SDL
namespace top::range::bind {
inline void flightEditor(HWND parent){
    RECT area{};GetWindowRect(parent,&area);
    auto box=CreateWindowExW(WS_EX_DLGMODALFRAME,L"STATIC",L"Flight controls",WS_POPUP|WS_CAPTION|WS_VISIBLE,
        (area.left+area.right)/2-410,(area.top+area.bottom)/2-300,820,600,parent,nullptr,nullptr,nullptr);
    if(!box)return;
    EnableWindow(parent,FALSE);
    auto child=[&](LPCWSTR type,LPCWSTR title,int x,int y,int w,int h,DWORD style=0){
        auto control=CreateWindowExW(0,type,title,WS_CHILD|WS_VISIBLE|style,x,y,w,h,box,nullptr,nullptr,nullptr);
        SendMessageW(control,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
        return control;
    };
    auto label=[&](LPCWSTR s,int x,int y,int w){return child(L"STATIC",s,x,y,w,20);};
    auto edit=[&](int x,int y){return child(L"EDIT",L"",x,y,74,23,WS_BORDER|ES_AUTOHSCROLL);};
    auto button=[&](LPCWSTR s,int x,int y,int w,DWORD style=0){return child(L"BUTTON",s,x,y,w,26,style);};
    auto combo=[&](int x,int y,int w){return child(L"COMBOBOX",L"",x,y,w,250,CBS_DROPDOWNLIST|WS_VSCROLL);};
    auto add=[](HWND c,const std::wstring& s){SendMessageW(c,CB_ADDSTRING,0,(LPARAM)s.c_str());};
    auto select=[](HWND c,int i){SendMessageW(c,CB_SETCURSEL,i,0);};
    auto selected=[](HWND c){return int(SendMessageW(c,CB_GETCURSEL,0,0));};
    auto set=[](HWND c,float n){SetWindowTextW(c,std::to_wstring(n).c_str());};
    auto get=[](HWND c){
        wchar_t str[64]{},*end=nullptr;GetWindowTextW(c,str,64);
        float n=std::wcstof(str,&end);
        return end!=str && !*end?n:std::numeric_limits<float>::quiet_NaN();
    };
    auto check=[](HWND c,bool on){SendMessageW(c,BM_SETCHECK,on?BST_CHECKED:BST_UNCHECKED,0);};
    auto checked=[](HWND c){return SendMessageW(c,BM_GETCHECK,0,0)==BST_CHECKED;};
    auto wide=[](const std::string& text){return std::wstring(text.begin(),text.end());};
    auto draft=profile.pilot;
    auto& m=draft.mouse;
    label(L"Mouse flight",14,10,150);
    auto mode=combo(14,32,156);
    for(auto s:{L"Relative",L"Virtual stick",L"Camera only"})add(mode,s);
    select(mode,m.mode);
    label(L"Horizontal",184,10,84);label(L"Vertical",282,10,84);label(L"Return / s",380,10,90);
    auto x=edit(184,32),y=edit(282,32),rate=edit(380,32);
    set(x,m.horizontal);set(y,m.vertical);set(rate,m.returnRate);
    auto ix=button(L"Invert X",478,31,90,BS_AUTOCHECKBOX),iy=button(L"Invert Y",574,31,90,BS_AUTOCHECKBOX);
    check(ix,m.invertX);check(iy,m.invertY);
    label(L"Device",14,74,180);label(L"Flight action",390,74,180);
    auto device=combo(14,94,358),action=combo(390,94,400);
    std::vector<std::string> ids;
    for(auto& c:profile.channelsById)ids.push_back(c.id);
    for(auto& r:profile.rows)if(r.contexts&32)ids.push_back(r.id);
    for(auto& id:ids)add(action,wide(id));
    select(action,0);
    label(L"Input   /   move a control to identify it",14,129,340);
    auto source=child(L"LISTBOX",L"",14,151,358,265,LBS_NOINTEGRALHEIGHT|WS_BORDER|WS_VSCROLL);
    SendMessageW(source,WM_SETFONT,(WPARAM)GetStockObject(ANSI_FIXED_FONT),TRUE);
    const wchar_t* fields[]={L"Minimum",L"Centre",L"Maximum",L"Dead zone",L"Curve",L"Saturation",L"Gain",L"Filter (s)"};
    HWND values[8]{};
    for(int i=0;i<8;++i){
        int left=390+100*(i%4),top=132+52*(i/4);
        label(fields[i],left,top,96);values[i]=edit(left,top+18);
    }
    auto invert=button(L"Invert axis",390,236,105,BS_AUTOCHECKBOX);
    auto reset=button(L"Reset curve",510,236,110);
    auto live=label(L"",390,267,400);
    auto assign=button(L"Set binding",14,428,112),clear=button(L"Clear binding",135,428,112);
    auto current=label(L"",14,462,775);
    auto status=label(L"Set each binding, then Done and Apply. Curve and dead zone use fractions.",14,493,775);
    auto done=button(L"Done",566,522,108),cancel=button(L"Cancel",682,522,108);
    auto load=[&](Calibration t){
        float v[]={t.low,t.centre,t.high,t.dead,t.curve,t.saturation,t.gain,t.filter};
        for(int i=0;i<8;++i)set(values[i],v[i]);
        check(invert,t.invert);
    };
    auto read=[&](){return Calibration{get(values[0]),get(values[1]),get(values[2]),get(values[3]),
        get(values[4]),get(values[5]),get(values[6]),get(values[7]),checked(invert)};};
    int lastDevice=-2,lastAction=-2;
    unsigned seen=~0u;
    std::vector<std::string> devices;
    auto refresh=[&](){
        hardware.update();
        if(seen!=hardware.version){
            seen=hardware.version;lastDevice=-2;
            SendMessageW(device,CB_RESETCONTENT,0,0);devices.clear();
            for(auto& d:hardware.list){
                devices.push_back(d.key);add(device,std::to_wstring(devices.size())+L"   "+wide(d.name));
            }
            for(auto& a:draft.assignments)if(std::find(devices.begin(),devices.end(),a.device)==devices.end()){
                devices.push_back(a.device);add(device,L"Disconnected   "+wide(a.device));
            }
            select(device,0);
            if(devices.empty())SetWindowTextW(status,hardware.error.empty()?L"No controller detected. Mouse settings are available.":wide(hardware.error).c_str());
        }
        int di=selected(device),ai=selected(action);
        bool axis=ai>=0 && ai<int(profile.channelsById.size());
        auto* d=di>=0 && di<int(hardware.list.size())?&hardware.list[di]:nullptr;
        int n=d?(axis?d->axes:d->buttons+4*d->hats):0;
        if(di!=lastDevice || ai!=lastAction){
            lastDevice=di;lastAction=ai;
            SendMessageW(source,LB_RESETCONTENT,0,0);
            for(int i=0;i<n;++i)SendMessageW(source,LB_ADDSTRING,0,(LPARAM)L"");
            SendMessageW(source,LB_SETCURSEL,0,0);
            SetWindowTextW(current,L"Unassigned on this device");
            Calibration defaults;
            if(axis && profile.channelsById[ai].axis==collectiveAxis)defaults.dead=defaults.curve=0;
            load(defaults);
            if(ai>=0 && di>=0)for(auto& a:draft.assignments)if(a.device==devices[di] && a.action==ids[ai]){
                load(a.tune);
                int pos=a.index;
                if(a.hat && d){pos=d->buttons+4*a.index;for(int k=a.hat;k>1;k>>=1)++pos;}
                SendMessageW(source,LB_SETCURSEL,pos,0);
                auto desc=L"Bound to input "+std::to_wstring(pos+1)+L" on this device";
                SetWindowTextW(current,desc.c_str());
            }
        }
        int pos=int(SendMessageW(source,LB_GETCURSEL,0,0));
        if(!d || !n || ai<0)return;
        int top=int(SendMessageW(source,LB_GETTOPINDEX,0,0));
        SendMessageW(source,WM_SETREDRAW,FALSE,0);
        for(int i=0;i<n;++i){
            bool hat=!axis && i>=d->buttons;
            int off=i-d->buttons;
            std::wstring line=std::to_wstring(i+1)+L"    ";
            if(axis)line+=L"Axis    "+std::to_wstring(d->raw(i));
            else{
                const wchar_t* direction[]={L"up",L"right",L"down",L"left"};
                line+=hat?L"Hat "+std::to_wstring(off/4+1)+L" "+direction[off%4]:L"Button";
                if(d->held(hat?off/4:i,hat?1<<(off%4):0))line+=L"    ACTIVE";
            }
            SendMessageW(source,LB_DELETESTRING,i,0);
            SendMessageW(source,LB_INSERTSTRING,i,(LPARAM)line.c_str());
        }
        SendMessageW(source,LB_SETCURSEL,pos,0);SendMessageW(source,LB_SETTOPINDEX,top,0);
        SendMessageW(source,WM_SETREDRAW,TRUE,0);InvalidateRect(source,nullptr,TRUE);
        RECT plot{390,292,790,416};
        auto dc=GetDC(box);FillRect(dc,&plot,(HBRUSH)GetStockObject(BLACK_BRUSH));
        auto t=read();
        if(axis && t.valid() && pos>=0 && pos<n){
            bool lever=profile.channelsById[ai].axis==collectiveAxis;
            float raw=d->raw(pos);
            SetWindowTextW(live,(L"Raw "+std::to_wstring(raw)+L"   Output "+std::to_wstring(t.apply(raw,lever))).c_str());
            auto height=[&](float u){return 411-int(114*(lever?t.apply(u,true):.5f+.5f*t.apply(u,false)));};
            for(int i=0;i<396;++i)SetPixelV(dc,392+i,height(i/197.5f-1),RGB(154,200,204));
            int px=392+int((raw+1)*197.5f),py=height(raw);
            RECT dot{px-3,py-3,px+4,py+4};FillRect(dc,&dot,(HBRUSH)GetStockObject(WHITE_BRUSH));
        }else SetWindowTextW(live,axis?L"Check calibration limits":L"Select a button or hat direction");
        ReleaseDC(box,dc);
    };
    refresh();SetTimer(box,1,50,nullptr);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if((msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE) || (msg.message==WM_SYSKEYDOWN && msg.wParam==VK_F4))break;
        TranslateMessage(&msg);DispatchMessageW(&msg);
        if(!IsWindow(box))break;
        if(msg.message==WM_TIMER && msg.hwnd==box){refresh();continue;}
        if(msg.message!=WM_LBUTTONUP)continue;
        if(msg.hwnd==cancel)break;
        if(msg.hwnd==reset){
            Calibration defaults;
            int ai=selected(action);
            if(ai>=0 && ai<int(profile.channelsById.size()) && profile.channelsById[ai].axis==collectiveAxis)
                defaults.dead=defaults.curve=0;
            load(defaults);continue;
        }
        if(msg.hwnd==done){
            m={selected(mode),get(x),get(y),get(rate),checked(ix),checked(iy)};
            if(!m.valid()){SetWindowTextW(status,L"Mouse sensitivity must be above 0 up to 0.1 and return speed 0.1 to 50.");continue;}
            profile.pilot=std::move(draft);++profile.revision;break;
        }
        if(msg.hwnd!=assign && msg.hwnd!=clear)continue;
        refresh();
        int di=selected(device),ai=selected(action);
        if(di<0 || ai<0)continue;
        bool axis=ai<int(profile.channelsById.size());
        auto& rows=draft.assignments;
        auto same=[&](const Assignment& a){return a.action==ids[ai] && a.device==devices[di];};
        if(msg.hwnd==clear){std::erase_if(rows,same);lastAction=-2;continue;}
        int pos=int(SendMessageW(source,LB_GETCURSEL,0,0));
        if(pos<0 || di>=int(hardware.list.size()))continue;
        auto& d=hardware.list[di];
        Assignment a{d.key,ids[ai],pos,0};
        if(axis){
            a.tune=read();
            if(!a.tune.valid()){SetWindowTextW(status,L"Check minimum, centre, maximum, dead zone, saturation, gain, curve and filter.");continue;}
        }else if(pos>=d.buttons){a.index=(pos-d.buttons)/4;a.hat=1<<((pos-d.buttons)%4);}
        bool clash=false;
        for(auto& b:rows)if(!same(b)){
            if(axis && profile.channelsById[ai].axis==collectiveAxis)
                for(auto& c:profile.channelsById)if(c.id==b.action && c.axis==collectiveAxis)clash=true;
            if(a.device==b.device && a.index==b.index && a.hat==b.hat &&
               axis==std::any_of(profile.channelsById.begin(),profile.channelsById.end(),[&](auto& c){return c.id==b.action;}))clash=true;
        }
        if(clash){SetWindowTextW(status,L"Input already assigned or second collective. Clear the previous binding first.");continue;}
        std::erase_if(rows,same);rows.push_back(a);lastAction=-2;
        SetWindowTextW(status,L"Binding staged. Click Done then Apply to save.");
    }
    KillTimer(box,1);DestroyWindow(box);EnableWindow(parent,TRUE);SetActiveWindow(parent);
}
}
#endif
