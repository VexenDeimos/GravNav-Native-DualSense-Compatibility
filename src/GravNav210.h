#pragma once
#include "Profile.h"

namespace grav::v210 {
// Original GravNav 2.1.0 for Windows x64 (Nexus 18995).
inline constexpr uint32_t imageSize=0x294000, fileSize=0x24E600, stamp=0x6B34EF42;
inline constexpr uint32_t versionRva=0x238380, versionValue=0x02010000;
inline constexpr char sha256[]="84985ACF0C215E5E5E78D1730CF0AFADAA2838084B4B9E8B942F2503A4568C2B";
inline constexpr uint32_t padHints=0x281E4F, usingPad=0x2414B6, prefix=0x237D30, platform=0x237D28;
inline constexpr uint32_t drawText=0x108CF0, translate=0x4AC90, line=0xDE0E0, style=0xDE300,
                   invoke=0x15210, ink=0xDAAA0, favLabel=0xD31C0, frameInput=0x3CEA0, takeHold=0x3CF00;
inline constexpr uint32_t readDown=0x3C510, readCount=0x3C560, setMask=0x3CCA0;
inline constexpr Function functions[]={
    {drawText,0x5510588948c48b48ULL},
    {translate,0x8348574156415640ULL},
    {line,0x4154415756535540ULL},
    {style,0x4157565355c48b48ULL},
    {invoke,0x4156415756555340ULL},
    {ink,0x4818588948c48b48ULL},
    {favLabel,0x3d8030ec83485340ULL},
    {frameInput,0x87c28b118948d233ULL},
    {takeHold,0x7c89481824748948ULL},
    {0x3CFE0,0xc3002044cf05b60fULL},
    {readDown,0x8bff518d3e74c985ULL},
    {readCount,0x8bff518d3774c985ULL},
    {setMask,0x4816158d4cc98b44ULL},
};
inline constexpr Call calls[]={
    {0xDC888,drawText,Key},       // KeyHint, key only
    {0xD30B0,drawText,Key},       // Favorite shortcut beside the star
    {0x8401C,drawText,Card},      // Favorites travel mode and action
    {0xB815C,drawText,Card},      // Missions travel action
    {0xB1F69,drawText,Sentence},  // Travel / jump
    {0xB203E,drawText,Sentence},  // Open star system
    {0xB2186,drawText,Sentence},  // Zoom in
    {0xA8A0E,drawText,Sentence},  // Favorites status line
    {0xA6C94,favLabel,FavoriteName}, // Favorites instructions and footer
    {0x10D700,frameInput,StartFrame}, // UI update consumes even blocked presses
    {0x10D731,takeHold,PadHold},     // GravNav's guarded gamepad toggle
    // Held Cross on travel cards uses a tail jump.
    {0xDA9CD,readDown,PadDown,0xE9},
    {0xF004E,readDown,PadDown},
    {0xF00CD,readDown,PadDown},
    {0xF0147,readDown,PadDown},
    {0xF01C6,readDown,PadDown},
    {0xF38D6,readDown,PadDown},
    {0x10D7DE,readDown,PadDown},
    {0x10E436,readDown,PadDown},
    {0x10E7A9,readDown,PadDown},
    {0x11185B,readDown,PadDown},
    {0x111998,readDown,PadDown},
    {0x111A23,readDown,PadDown},
    {0x111AA6,readDown,PadDown},
    {0xF0018,readCount,Presses},
    {0xF0097,readCount,Presses},
    {0xF0111,readCount,Presses},
    {0xF0190,readCount,Presses},
    {0xF3897,readCount,Presses},
    {0x107CE5,readCount,Presses},
    {0x10E3E5,readCount,Presses},
    {0x10E527,readCount,Presses},
    {0x10E568,readCount,Presses},
    {0x10E76E,readCount,Presses},
    {0x10E7F6,readCount,Presses},
    {0x10E843,readCount,Presses},
    {0x10EAEC,readCount,Presses},
    {0x10EBAB,readCount,Presses},
    {0x10ECAE,readCount,Presses},
    {0x110C0E,readCount,Presses},
    {0x11181F,readCount,Presses},
    {0x111964,readCount,Presses},
    {0x1119E0,readCount,Presses},
    {0x111A72,readCount,Presses},
    {0x111AE9,readCount,Presses},
    {0x111B27,readCount,Presses},
    {0x111B66,readCount,Presses},
    {0x119F23,readCount,Presses},
    {0x119F5F,readCount,Presses},
    {0x360A5,setMask,Capture},
    {0x36A78,setMask,Capture},
    {0x102252,setMask,Capture}
};
inline constexpr Profile profile{
    "2.1.0", imageSize, fileSize, stamp, versionRva, versionValue, sha256,
    padHints, usingPad, prefix, platform,
    drawText, translate, line, style, invoke, ink, favLabel, frameInput, takeHold,
    readDown, readCount, setMask, functions, calls
};
}
