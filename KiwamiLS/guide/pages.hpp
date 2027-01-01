#pragma once
#include "lesson.hpp"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace ki_guide {
inline constexpr unsigned textureRva=0x2ED0F0;
inline constexpr unsigned bannerTableRva=0x79B218;
inline constexpr unsigned pixelBytes=0x200000;
inline constexpr unsigned pageBytes=0x200800;
inline constexpr unsigned textureHeader=56;

#ifdef _MSC_VER
inline bool supportsPages(Image game) noexcept {
    return targetBuild(game) &&
        tkls::host::read<std::uint64_t>(game.at(textureRva))==0xC74850EC83485740ULL;
}
struct Caption {
    unsigned table;
    int key;
    const char *from,*to;
    Address current=0;
    // Replace only a live matching same-length translation. Never retain an
    // old object when the game has reloaded the table or changed languages.
    bool apply(Image game,bool edit) noexcept {
        using namespace tkls::host;
        if (!targetBuild(game)) return false;
        auto node=ref(game.at(table));
        if (!node || read<unsigned>(node)!=0x1144Cu ||
            read<unsigned>(node+12)!=20 || key>=read<unsigned short>(node+4)) {
            current=0;
            return false;
        }
        const unsigned offset=read<unsigned>(node+20+key*4);
        const size_t n=std::strlen(from);
        if (!offset || n!=std::strlen(to) || offset+20u+n>=read<unsigned>(node+8)) return false;
        auto p=node+20+offset;
        if (current && current!=p) current=0;
        if (!edit && !current) return true;
        __try {
            const auto raw=reinterpret_cast<char*>(p);
            if (edit) {
                if (current && !std::memcmp(raw,to,n+1)) return true;
                if (std::memcmp(raw,from,n+1)) return false;
                std::memcpy(raw,to,n);
                current=p;
            } else {
                if (!std::memcmp(raw,to,n+1)) std::memcpy(raw,from,n);
                current=0;
            }
            return true;
        } __except (1) {
            return false;
        }
    }
};
struct Pages {
    std::vector<unsigned char> texture[5];
    // Big5 source and replacement. Numeric ESC P2 and ESC P0 retain the
    // engine's platform icon renderer. No UTF-8 is placed in the Big5 table.
    Caption captions[7]={
        {titleTableRva,15,"\xa4\xd3\xa4\x4d\xa2\xb0\xa1\xe3\xa4\x40\xaf\xeb\xa7\xf0\xc0\xbb",
                          "\xa4\xd3\xa4\x4d\xa2\xb0\xa1\xe3\xb0\xf2\xc2\xa6\xb3\x73\xc0\xbb"},
        {titleTableRva,16,"\xa4\xd3\xa4\x4d\xa2\xb1\xa1\xe3\xc2\xbd\xa8\xad\xb1\xd9",
                          "\xa4\xd3\xa4\x4d\xa2\xb1\xa1\xe3\xb3\x50\xb8\xc6\xb1\xd9"},
        {titleTableRva,17,"\xa4\xd3\xa4\x4d\xa2\xb2\xa1\xe3\xaf\x75\xaa\xc5\xb1\xd9",
                          "\xa4\xd3\xa4\x4d\xa2\xb2\xa1\xe3\xae\xf0\xa4\x62\xb1\xd9"},
        {titleTableRva,18,"\xa4\xd3\xa4\x4d\xa2\xb3\xa1\xe3\xb4\xdd\xa4\xdf",
                          "\xa4\xd3\xa4\x4d\xa2\xb3\xa1\xe3\xa9\x7e\xa6\x58"},
        {titleTableRva,19,"\xa4\xd3\xa4\x4d\xa2\xb4\xa1\xe3\xb0\xad\xa4\x64\xa4\xc1",
                          "\xa4\xd3\xa4\x4d\xa2\xb4\xa1\xe3\xae\xf0\xa4\x62\xac\xf0"},
        {bannerTableRva,57,"\xa4\xd3\xa4\x4d\xa5\x69\xa5\xce\x1bP3\xbb\x50\x1bP2\xac\x49\xae\x69\xa6\x68\xbc\xcb\xa4\xc6\xaa\xba\xb3\x73\xc0\xbb",
                           "\xb3\x73\xab\xf6\x1bP2\xac\x49\xae\x69\xb3\x73\xb1\xd9\xa1\x41\xa9\xce\xb3\x73\xab\xf6\x1bP0\xb1\xb5\xa4\x57\xac\x44"},
        {bannerTableRva,19,"\xbd\xd0\xb1\x4e\xaa\x5a\xbe\xb9\xb6\x71\xaa\xed\xb2\xd6\xbf\x6e\xa8\xec\xb3\xcc\xa4\x6a\xad\xc8",
                           "\xaa\x5a\xbe\xb9\xb6\x71\xaa\xed\xba\xa1\xae\xe6\xab\xe1\xa8\xcf\xa5\x58\xae\xf0\xa4\x62\xac\xf0"}
    };
    bool load(const std::wstring& dir,bool simplified=false) {
        bool all=true;
        for (unsigned k=0;k<5;++k) {
            const auto filename=dir+(simplified?L"guide\\zh\\pages\\":L"guide\\pages\\")+std::to_wstring(15+k)+L".bc3";
            auto& buf=texture[k];
            FILE* stream=nullptr;
            if (_wfopen_s(&stream,filename.c_str(),L"rb")) {all=false;continue;}
            buf.resize(pageBytes);
            bool ok=std::fread(buf.data()+textureHeader,1,pixelBytes,stream)==pixelBytes;
            ok=ok && std::fgetc(stream)==EOF;
            std::fclose(stream);
            if (!ok) {buf.clear();all=false;}
        }
        return all;
    }
    // Native prototype: Address texture(Address data,unsigned size,Address extra,unsigned mode).
    // Return an alternate pointer only during the single-page guide texture load.
    Address select(Image game,Address data,unsigned size) noexcept {
        using namespace tkls::host;
        if (size!=pageBytes || !targetBuild(game) || !data || data!=ref(game.at(0x798B30))) return data;
        const unsigned index=read<unsigned>(game.at(0x746FF0))-15u;
        if (index>=5 || texture[index].size()!=pageBytes) return data;
        if (read<std::uint64_t>(data)!=0x3030363047315447ULL ||
            read<unsigned>(data+8)!=pixelBytes+textureHeader ||
            read<unsigned>(data+36)!=0x00AB5B10u) return data;
        unsigned char* out=texture[index].data();
        std::memcpy(out,reinterpret_cast<const void*>(data),textureHeader);
        return reinterpret_cast<Address>(out);
    }
    void refreshTitles(Image game) noexcept {
        if (!targetBuild(game)) return;
        for (unsigned k=0;k<5;++k) captions[k].apply(game,texture[k].size()==pageBytes);
        const bool training=trainingStep(game)>=0;
        captions[5].apply(game,training);
        captions[6].apply(game,training);
    }
    void restoreTitles(Image game) noexcept {
        for (auto& c:captions) c.apply(game,false);
    }
};
#endif
} // namespace ki_guide
