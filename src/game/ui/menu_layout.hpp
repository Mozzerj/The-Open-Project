// The desktop shell uses these native-pixel bounds for drawing and input.
// Keep the page model independent of Win32 so layout tests need no window.
#pragma once
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace top::range::shell {
struct MenuSheet {
    std::wstring title,footer;
    std::vector<std::wstring> details,actions;
};

// Details scroll independently. Reflowing a resized panel can reduce the
// number of pages while the same entry remains selected.
struct DetailPages {
    int page{},count=1;
    int first(int lines,int capacity) {
        count=std::max(1,(lines+capacity-1)/capacity);
        page=std::min(page,count-1);
        return page*capacity;
    }
    bool move(int direction) {
        int next=std::clamp(page+direction,0,count-1);
        if(next==page) return false;
        page=next;
        return true;
    }
};

// The renderer supplies the measured width in characters for its current
// font. Break on a word where possible, but keep long package IDs readable.
template<class Measure>
void wrapDetail(std::wstring_view text,Measure fit,std::vector<std::wstring>& lines) {
    while(!text.empty()) {
        size_t n=std::clamp<size_t>(fit(text),1,text.size());
        if(n<text.size()) {
            auto space=text.rfind(L' ',n);
            if(space!=text.npos && space>0) n=space;
            if(text[n-1]>=0xd800 && text[n-1]<=0xdbff) ++n;
        }
        lines.emplace_back(text.substr(0,n));
        text.remove_prefix(n);
        while(!text.empty() && text.front()==L' ') text.remove_prefix(1);
    }
}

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
    int detailSize() const {return std::max(1,std::min(row/3,(margin-right)/26));}
    int detailStep() const {return detailSize()*5/4+2;}
    int detailRows() const {return (playFooter()-y-row-row/8)/detailStep();}
    int playFooter() const {return y+19*row/2;}
};
}
