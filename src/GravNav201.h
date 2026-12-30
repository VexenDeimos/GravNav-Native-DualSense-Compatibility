#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <limits.h>

namespace grav::v201 {
// Addresses are only for the shipped GravNav 2.0.1 plugin (Nexus 18995).
// A mismatch in the file or loaded code leaves the original calls alone.
constexpr uint32_t imageSize=0x28F000, fileSize=0x24A200, stamp=0x6B307924;
constexpr uint32_t padHints=0x27DFA7, usingPad=0x23D576, prefix=0x233DD0, platform=0x233DC8;
constexpr uint32_t drawText=0x107C60, translate=0x4ABE0, line=0xDD800, style=0xDDA20,
                   invoke=0x15220, ink=0xDA1E0, favLabel=0xD2B00, frameInput=0x3D040, takeHold=0x3D0A0;
constexpr uint32_t readDown=0x3C6B0, readCount=0x3C700, setMask=0x3CE40;
struct Function {uint32_t rva; uint64_t start;};
constexpr Function functions[]={
    {drawText,0x5510588948c48b48ULL},{translate,0x8348574156415640ULL},
    {line,0x4154415756535540ULL},{style,0x4157565355c48b48ULL},
    {invoke,0x4156415756555340ULL},{ink,0x4818588948c48b48ULL},
    {favLabel,0x3d8030ec83485340ULL},{frameInput,0x87c28b118948d233ULL},
    {takeHold,0x7c89481824748948ULL},{0x3D180,0xc3002003ef05b60fULL},
    {readDown,0x8bff518d3e74c985ULL},
    {readCount,0x8bff518d3774c985ULL},
    {setMask,0x0736158d4cc98b44ULL}
};
enum Route { Key, Card, Sentence, FavoriteName, StartFrame, PadHold, PadDown, Presses, Capture, Count };
struct Call { uint32_t at, target; Route route; uint8_t opcode=0xE8; };
constexpr Call calls[]={
    {0xDBFA8,drawText,Key},       // KeyHint, key only
    {0xD29F0,drawText,Key},       // Favorite shortcut beside the star
    {0x83F3C,drawText,Card},      // Favorites travel mode and action
    {0xB7B0C,drawText,Card},      // Missions travel action
    {0xB1919,drawText,Sentence},  // Travel / jump
    {0xB19EE,drawText,Sentence},  // Open star system
    {0xB1B36,drawText,Sentence},  // Zoom in
    {0xA83BE,drawText,Sentence},  // Favorites status line
    {0xA6644,favLabel,FavoriteName}, // Favorites instructions and footer
    {0x10C783,frameInput,StartFrame}, // UI update consumes even blocked presses
    {0x10C7B4,takeHold,PadHold},     // GravNav's guarded gamepad toggle
    // Includes the tail jump for sustained Cross on travel cards.
    {0xDA10D,readDown,PadDown,0xE9},
    {0xEECCE,readDown,PadDown},
    {0xEED4D,readDown,PadDown},
    {0xEEDC7,readDown,PadDown},
    {0xEEE46,readDown,PadDown},
    {0xF2556,readDown,PadDown},
    {0x10C861,readDown,PadDown},
    {0x10D3B0,readDown,PadDown},
    {0x10D713,readDown,PadDown},
    {0x1107AB,readDown,PadDown},
    {0x1108E8,readDown,PadDown},
    {0x110973,readDown,PadDown},
    {0x1109F6,readDown,PadDown},
    {0xEEC98,readCount,Presses},
    {0xEED17,readCount,Presses},
    {0xEED91,readCount,Presses},
    {0xEEE10,readCount,Presses},
    {0xF2517,readCount,Presses},
    {0x106C65,readCount,Presses},
    {0x10D362,readCount,Presses},
    {0x10D489,readCount,Presses},
    {0x10D4CB,readCount,Presses},
    {0x10D6D8,readCount,Presses},
    {0x10D761,readCount,Presses},
    {0x10D7AE,readCount,Presses},
    {0x10DA5A,readCount,Presses},
    {0x10DB19,readCount,Presses},
    {0x10DC22,readCount,Presses},
    {0x10FB6E,readCount,Presses},
    {0x11076F,readCount,Presses},
    {0x1108B4,readCount,Presses},
    {0x110930,readCount,Presses},
    {0x1109C2,readCount,Presses},
    {0x110A39,readCount,Presses},
    {0x110A77,readCount,Presses},
    {0x110AB6,readCount,Presses},
    {0x118B63,readCount,Presses},
    {0x118B9F,readCount,Presses},
    {0x36125,setMask,Capture},
    {0x36AF8,setMask,Capture},
    {0x101062,setMask,Capture}
};
constexpr size_t callCount=sizeof(calls)/sizeof(calls[0]);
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
inline bool plan(uintptr_t mod,const uintptr_t (&targets)[Count],int32_t (&offset)[callCount]) {
    for(size_t i=0;i<callCount;++i) {
        const auto& c=calls[i];
        if(!delta(mod+c.at,targets[c.route],offset[i])) return false;
    }
    return true;
}
}
