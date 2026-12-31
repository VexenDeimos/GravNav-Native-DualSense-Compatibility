#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <limits.h>

namespace grav {
struct Function {uint32_t rva; uint64_t start;};
enum Route { Key, Card, Sentence, FavoriteName, StartFrame, PadHold, PadDown, Presses, Capture, Count };
struct Call { uint32_t at, target; Route route; uint8_t opcode=0xE8; };
// References enforce the complete size of both reviewed layouts at compile time.
constexpr size_t callCount=52;
struct Profile {
    const char* version;
    uint32_t imageSize, fileSize, stamp, versionRva, versionValue;
    const char (&sha256)[65];
    uint32_t padHints, usingPad, prefix, platform;
    uint32_t drawText, translate, line, style, invoke, ink, favLabel, frameInput, takeHold;
    uint32_t readDown, readCount, setMask;
    const Function (&functions)[13];
    const Call (&calls)[callCount];
};
inline bool expected(const uint8_t* addr,const Call& c) {
    int32_t n;
    memcpy(&n,addr+1,sizeof(n));
    return addr[0]==c.opcode && static_cast<int64_t>(c.at)+5+n==c.target;
}
inline bool delta(uintptr_t start,uintptr_t destination,int32_t& out) {
    const int64_t d=static_cast<int64_t>(destination)-static_cast<int64_t>(start)-5;
    if (d<INT32_MIN || d>INT32_MAX) return false;
    out=static_cast<int32_t>(d);
    return true;
}

// One 16-byte x64 tail relay per destination, preserving the caller's
// register arguments, stack and return address. The final two bytes are padding.
struct Relay {
    uint8_t jump[6];
    uint8_t destination[8];
    uint8_t padding[2];
    void bind(uintptr_t dest) {
        const uint8_t code[]={0xff,0x25,0,0,0,0};
        memcpy(jump,code,sizeof(code));
        memcpy(destination,&dest,8);
        padding[0]=padding[1]=0;
    }
};
static_assert(sizeof(Relay)==16 && sizeof(uintptr_t)==8 && sizeof(Relay)*Count<=4096);
inline bool plan(const Profile& profile,uintptr_t mod,const uintptr_t (&targets)[Count],int32_t (&offset)[callCount]) {
    for(size_t i=0;i<callCount;++i) {
        const auto& c=profile.calls[i];
        if(!delta(mod+c.at,targets[c.route],offset[i])) return false;
    }
    return true;
}
}
