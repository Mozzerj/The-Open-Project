// Settings and the pause prompt use this Win32 binding editor. Only the input
// adapter sees virtual keys. Preserve unmounted package overrides in the profile.
#pragma once
#include "flight_editor.hpp"
namespace top::range::bind {
inline int button(UINT msg,WPARAM key,LPARAM data) {
    switch(msg) {
    case WM_KEYDOWN:case WM_KEYUP:case WM_SYSKEYDOWN:case WM_SYSKEYUP:return key==VK_RETURN && (data&(1L<<24)) ? numEnter : int(key);
    case WM_LBUTTONDOWN:case WM_LBUTTONUP:return 1;
    case WM_RBUTTONDOWN:case WM_RBUTTONUP:return 2;
    case WM_MBUTTONDOWN:case WM_MBUTTONUP:return 4;
    case WM_XBUTTONDOWN:case WM_XBUTTONUP:return HIWORD(key)==1?5:6;
    case WM_MOUSEWHEEL:return short(HIWORD(key))>0?wheelUp:wheelDown;
    default:return 0;
    }
}
inline bool released(UINT m) {
    return m==WM_KEYUP||m==WM_SYSKEYUP||m==WM_LBUTTONUP||m==WM_RBUTTONUP||m==WM_MBUTTONUP||m==WM_XBUTTONUP;
}
inline void editor(HWND parent) {
    auto original=profile;
    RECT area{};GetWindowRect(parent,&area);
    auto box=CreateWindowExW(WS_EX_DLGMODALFRAME,L"STATIC",L"Controls",WS_POPUP|WS_CAPTION|WS_VISIBLE,
        (area.left+area.right)/2-370,(area.top+area.bottom)/2-275,740,550,parent,nullptr,nullptr,nullptr);
    if(!box)return;
    auto child=[&](LPCWSTR type,LPCWSTR title,int x,int y,int width,int height,DWORD style=0){
        return CreateWindowExW(0,type,title,WS_CHILD|WS_VISIBLE|style,x,y,width,height,box,nullptr,nullptr,nullptr);
    };
    auto search=child(L"EDIT",L"",12,12,230,26,WS_BORDER|ES_AUTOHSCROLL);
    auto status=child(L"STATIC",L"Search at left. Click a row to change its binding.",254,15,462,22);
    auto list=child(L"LISTBOX",L"",12,48,706,355,WS_BORDER|WS_VSCROLL|LBS_NOINTEGRALHEIGHT);
    SendMessageW(list,WM_SETFONT,(WPARAM)GetStockObject(ANSI_FIXED_FONT),TRUE);
    auto btn=[&](const wchar_t* name,int x,int y,int w){return child(L"BUTTON",name,x,y,w,30);};
    auto primary=btn(L"Primary",12,412,100),secondary=btn(L"Alternate",116,412,100);
    auto gesture=btn(L"Trigger",220,412,90),del=btn(L"Clear",314,412,80);
    auto reset=btn(L"Default",398,412,86),all=btn(L"Reset all",488,412,100),delay=btn(L"",592,412,126);
    auto load=btn(L"Import",12,460,92),write=btn(L"Export",108,460,92);
#ifdef TOP_SDL
    auto devices=btn(L"Flight / HOTAS",216,460,142);
#endif
    auto category=btn(L"All actions",362,460,136);
    constexpr int masks[]={0,1,2,4,32,8,16};
    constexpr const wchar_t* groups[]={L"All actions",L"Infantry",L"Inventory",L"Ground vehicles",L"Helicopters",L"Camera",L"Interaction"};
    unsigned group=0;
    auto apply=btn(L"Apply",506,460,100),cancel=btn(L"Cancel",610,460,108);
    EnableWindow(parent,FALSE);
    int index=0,slot=0,modifier=0;
    bool listening=false;
    std::wstring filter;
    auto refresh=[&] {
        SendMessageW(list,LB_RESETCONTENT,0,0);
        auto& rows=profile.rows;
        int selected=-1;
        for(int i=0;i<int(rows.size());i++) {
            auto& row=rows[i];
            if(group && !(row.contexts&masks[group]))continue;
            std::string line=row.id;
            line.resize(std::max<size_t>(32,line.size()),' ');
            for(auto k:row.keys) {
                auto value=k.text()+(k.vk?" "+std::string(gestures[k.how]):"");
                if(profile.conflicts(row,k))value+=" !";
                value.resize(std::max<size_t>(22,value.size()),' ');
                line+=value;
            }
            std::wstring wide(line.begin(),line.end());
            if(!filter.empty() && std::search(wide.begin(),wide.end(),filter.begin(),filter.end(),
                [](wchar_t a,wchar_t b){return towlower(a)==towlower(b);})==wide.end()) continue;
            auto pos=SendMessageW(list,LB_ADDSTRING,0,(LPARAM)wide.c_str());
            SendMessageW(list,LB_SETITEMDATA,pos,i);
            if(i==index)selected=int(pos);
        }
        SendMessageW(list,LB_SETCURSEL,selected,0);
        SetWindowTextW(delay,(std::to_wstring(profile.delay)+L" ms taps").c_str());
    };
    refresh();SetFocus(search);
    MSG msg{};
    bool accepted=false;
    while(GetMessageW(&msg,nullptr,0,0)>0) {
        if(msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE) {
            if(!listening)break;
            listening=false;modifier=0;SetWindowTextW(status,L"Cancelled");continue;
        }
        if(msg.message==WM_SYSKEYDOWN && msg.wParam==VK_F4)break;
        auto target=msg.hwnd;
        int vk=button(msg.message,msg.wParam,msg.lParam);
        if(listening && vk) {
            if(!released(msg.message) && vk>=16 && vk<=18){modifier=vk;continue;}
            if(released(msg.message) && modifier!=vk) continue;
            auto& row=profile.rows[index];auto& k=row.keys[slot];
            Key proposed{vk,modifier==vk?0:modifier,k.vk?k.how:row.original.how};
            if(proposed.valid())k=proposed;
            listening=false;modifier=0;
            SetWindowTextW(status,profile.conflicts(row,k)?L"Conflict (!)  Clear one binding before applying.":L"Binding changed");
            refresh();continue;
        }
        TranslateMessage(&msg);DispatchMessageW(&msg);
        if(!IsWindow(box))break;
        wchar_t buffer[100]{};GetWindowTextW(search,buffer,100);
        if(filter!=buffer){filter=buffer;refresh();}
        if(msg.message!=WM_LBUTTONUP)continue;
        if(target==cancel)break;
        if(target==category){group=(group+1)%std::size(groups);SetWindowTextW(category,groups[group]);refresh();continue;}
#ifdef TOP_SDL
        if(target==devices){flightEditor(box);refresh();continue;}
#endif
        if(target==apply) {
            bool clash=false;
            for(auto& a:profile.rows) for(auto k:a.keys) clash|=profile.conflicts(a,k);
            if(clash){SetWindowTextW(status,L"Resolve conflicts marked !");continue;}
            try {profile.save();accepted=true;break;}catch(...){SetWindowTextW(status,L"Cannot write controls.ini");continue;}
        }
        if(target==delay)profile.delay=profile.delay>=500?150:std::min(500,profile.delay+20);
        if(target==all){
            for(auto& a:profile.rows){a.keys[0]=a.original;a.keys[1]={};}
            profile.pilot={};++profile.revision;
        }
        if(target==load || target==write) {
            try {if(target==load)profile.read("controls-export.ini");else profile.save("controls-export.ini");
                 SetWindowTextW(status,L"Profile file: controls-export.ini");}
            catch(...){SetWindowTextW(status,L"Profile error");}
        }
        auto pos=SendMessageW(list,LB_GETCURSEL,0,0);
        if(pos!=LB_ERR) {
            index=int(SendMessageW(list,LB_GETITEMDATA,pos,0));
            auto& row=profile.rows.at(index);
            if(target==primary || target==secondary || target==list) {
                slot=target==secondary || (target==list && short(LOWORD(msg.lParam))>430);
                listening=true;modifier=0;
                SetWindowTextW(status,L"Press key, chord, mouse or wheel. Esc cancels.");continue;
            }
            auto& k=row.keys[slot];
            if(target==del) k={};
            if(target==reset){row.keys[0]=row.original;row.keys[1]={};}
            if(target==gesture && k.vk) {
                // Stateful movement requires a release. Edge actions support taps.
                if(row.original.how==hold || row.original.how==toggle)
                    k.how=k.how==hold?toggle:hold;
                else if(row.op==Op::focus)k.how=k.how==delayed?hold:delayed;
                else k.how=k.how==press?tap:k.how==tap?twice:press;
            }
        }
        refresh();
    }
    if(!accepted)profile=std::move(original);
    profile.clear();DestroyWindow(box);EnableWindow(parent,TRUE);SetActiveWindow(parent);
}
}
