// card.hpp uses this file to draw compact labels without a platform font dependency.
// It uses embedded glyph rows to keep test and client labels consistent.
#pragma once
namespace top::range {
template<class Rect>
void letter(char c,int x,int y,int size,unsigned colour,Rect rect) {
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
    int id=c>='0' && c<='9' ? c-'0' : c>='A' && c<='Z' ? c-'A'+10 :
    c=='%' ? 36 : c=='/' ? 37 : -1;
    if(id>=0) for(int i=0;i<5;++i) for(int j=0;j<7;++j)
    if(font[id][i]&(1<<j)) rect(x+i*size,y+j*size,size,size,colour);
    if(c=='.') rect(x+2*size,y+6*size,size,size,colour);
    if(c=='-') rect(x,y+3*size,size*5,size,colour);
}
} // namespace top::range
