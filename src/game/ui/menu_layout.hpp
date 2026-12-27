// The desktop shell uses these native-pixel bounds for drawing and input.
// Keep the page model independent of Win32 so layout tests need no window.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace top::range::shell {
struct MenuSheet {
    std::wstring title,footer;
    std::vector<std::wstring> details;
};

struct MenuLayout {
    static constexpr int visible=7;
    int x,y,row,width,right,margin;
    MenuLayout(int w,int h,bool home,bool split) {
        row=std::max(2,std::min(h/15,w/19));
        x=w/20;
        y=home?h*39/100:h/4;
        margin=w-x;
        width=home?row*6:split?w/2-x-row/2:std::min(w-2*x,row*12);
        right=w/2+row/2;
    }
    int hit(int px,int py,int scroll,int count) const {
        if(px<x || px>=x+width || py<y || py>=y+visible*row || (py-y)%row>=row*9/10) return -1;
        int index=scroll+(py-y)/row;
        return index<count?index:-1;
    }
};
}
