// Exercise exactly the temporary mesh fit used by the renderer. Pipe fixtures only.
#include "hilt.hpp"
#include <cstdio>
#include <vector>
#include <fcntl.h>
#include <io.h>
using namespace ki_motion;

int main() {
    if(_setmode(_fileno(stdin),_O_BINARY)<0||_setmode(_fileno(stdout),_O_BINARY)<0)return 1;
    HiltKey input{};
    while(std::fread(&input,sizeof input,1,stdin)==1){
        unsigned n=input.n,m=input.m;
        if(n<2||m<2||n>100000||m>100000)return 2;
        std::vector<HiltVertex> drawn(n),stowed(m);
        if(std::fread(drawn.data(),68,n,stdin)!=n||std::fread(stowed.data(),68,m,stdin)!=m)return 3;
        auto a=positionOrder(drawn.data(),n),b=positionOrder(stowed.data(),m);
        if(a!=input.open||b!=input.closed||!knownPair(n,a,m,b))return 4;
        if(knownPair(n,a^1u,m,b)||knownPair(n,a,m,b^1u)||knownPair(0,a,m,b)||knownPair(n,a,0,b))return 5;
        unsigned counts[]={fitHilt(drawn.data(),n,false),fitHilt(stowed.data(),m,true)};
        if(!counts[0]||!counts[1])return 6;
        if(knownPair(n,positionOrder(drawn.data(),n),m,positionOrder(stowed.data(),m)))return 7;
        if(std::fwrite(counts,sizeof counts,1,stdout)!=1||std::fwrite(drawn.data(),68,n,stdout)!=n||
            std::fwrite(stowed.data(),68,m,stdout)!=m)return 8;
    }
    return std::feof(stdin)?0:9;
}
