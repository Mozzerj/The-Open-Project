#pragma once
#include "score.hpp"
#include "soldier.hpp"
#include <cstdint>
#include <string>

namespace top::range {
// Rasterise the review sheet only when the recorded group changes.
class Card {
    static constexpr unsigned paper=0xede9d6, ink=0x141e22, muted=0xa0b3b1, gold=0xffbc55;
    void pixel(int x,int y,unsigned colour) {
        if (x<0 || y<0 || x>=width || y>=height) return;
        int i=(y*width+x)*3;
        for (int k=0;k<3;++k) pixels[i+k]=std::uint8_t(colour>>(16-k*8));
    }
    void rect(int x,int y,int w,int h,unsigned colour) {
        for (int j=0;j<h;++j) for (int i=0;i<w;++i) pixel(x+i,y+j,colour);
    }
    void circle(int x,int y,int r,unsigned colour) {
        for(int j=-r;j<=r;++j) for(int i=-r;i<=r;++i)
            if(i*i+j*j<=r*r) pixel(x+i,y+j,colour);
    }
    void label(int x,int y,const std::string& line,int size,unsigned colour) {
        // Seven rows per column. Digits, uppercase letters, percent, slash.
        static constexpr unsigned char font[][5]={
            {62,81,73,69,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},
            {24,20,18,127,16},{39,69,69,69,57},{60,74,73,73,48},{1,113,9,5,3},
            {54,73,73,73,54},{6,73,73,41,30},
            {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
            {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
            {0,65,127,65,0},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
            {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
            {62,65,81,33,94},{127,9,25,41,70},{38,73,73,73,50},{1,1,127,1,1},
            {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
            {7,8,112,8,7},{97,81,73,69,67},{99,19,8,100,99},{32,16,8,4,2}
        };
        for(char c:line) {
            int id=c>='0' && c<='9' ? c-'0' : c>='A' && c<='Z' ? c-'A'+10 :
                   c=='%' ? 36 : c=='/' ? 37 : -1;
            if(id>=0) for(int i=0;i<5;++i) for(int j=0;j<7;++j)
                if(font[id][i]&(1<<j)) rect(x+i*size,y+j*size,size,size,colour);
            x+=6*size;
        }
    }
    void panel(int id,const Score& s) {
        int x=152+id*240,y=282;
        const char* names[]{"NEAR LEFT","NEAR RIGHT","FAR LEFT","FAR RIGHT"};
        label(x-104,147,names[id],2,muted);
        rect(x-105,y-105,210,210,paper);
        for(int i=-100;i<=100;i+=25) {
            rect(x+i,y-104,1,209,0xd7d5c6);
            rect(x-104,y+i,209,1,0xd7d5c6);
        }
        circle(x,y,90,ink);
        circle(x,y,int(250*Score::outer),paper);
        circle(x,y,int(250*Score::middle),ink);
        circle(x,y,int(250*Score::inner),0xc34f28);
        rect(x-5,y,11,1,paper);
        rect(x,y-5,1,11,paper);
        for(int i=0;i<s.count;++i) {
            if(Score::panelAt(s.hits[i])!=id) continue;
            Vec d=s.hits[i]-Score::centre(id);
            int px=x+int(std::round(d.x*250)),py=y-int(std::round(d.y*250));
            circle(px,py,6,ink);
            circle(px,py,4,i==s.count-1 ? gold : 0x66e4dd);
        }
        label(x-104,408,std::to_string(s.counts[id])+(s.counts[id]==1 ? " HIT" : " HITS"),2,paper);
        label(x,408,std::to_string(s.scores[id])+" PTS",2,gold);
    }
public:
    static constexpr int width=1024,height=512;
    std::vector<std::uint8_t> pixels;
    struct Inspection {
        int id{},contacts{};
        infantry::Kit kit{};
        infantry::Region last{};
        bool frozen{},waiting{};
        bool operator==(const Inspection&) const = default;
    };
    // The bottom strip shares the review texture. Leave the sightline free.
    explicit Card(const Inspection& info) : pixels(width*height*3) {
        rect(210,378,604,108,ink);
        rect(210,378,4,108,gold);
        label(230,394,info.id==1 ? "01 / PATROL" : "02 / GUARD",3,paper);
        label(635,397,info.frozen ? "FROZEN" : info.waiting ? "WAITING" :
              info.id==1 ? "PATROLLING" : "ON GUARD",2,gold);
        std::string kit;
        if(info.kit.carbine) kit+="CARBINE   ";
        if(info.kit.helmet) kit+="HELMET   ";
        if(info.kit.carrier) kit+="VEST   ";
        label(230,429,kit+std::to_string(info.kit.spareMagazines)+" SPARE MAGS",2,muted);
        constexpr const char* parts[]{"NONE","HEAD","TORSO","ARM","LEG","GEAR"};
        label(230,456,"IMPACTS  "+std::to_string(info.contacts)+"     LAST  "+parts[int(info.last)],2,paper);
    }
    Card(const Score& score,int shots) : pixels(width*height*3) {
        rect(0,0,width,height,ink);
        rect(0,0,width,5,gold);
        label(48,32,"RIDGE / 01",2,gold);
        label(46,65,"RANGE CARD",4,paper);
        int accuracy=shots ? (100*score.count+shots/2)/shots : 0;
        const char* names[]{"SHOTS","HITS","ACCURACY","POINTS"};
        int values[]{shots,score.count,accuracy,score.total};
        for(int i=0;i<4;++i) {
            int x=371+i*161;
            rect(x-22,34,1,61,0x425358);
            label(x,34,names[i],2,muted);
            label(x,65,std::to_string(values[i])+(i==2 ? "%" : ""),4,i==3 ? gold : paper);
        }
        for(int y:{120,446}) rect(48,y,928,1,0x425358);
        for(int id=0;id<4;++id) panel(id,score);
        circle(54,478,5,gold);
        label(70,471,"LATEST HIT",2,paper);
        circle(226,478,5,0x66e4dd);
        label(242,471,"EARLIER HITS",2,paper);
        label(476,471,"CENTRE OUT   10 / 7 / 4 / 1",2,muted);
        label(882,471,"F9 RESET",2,gold);
    }
};
} // namespace top::range
