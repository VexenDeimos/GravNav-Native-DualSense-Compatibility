#pragma once
#include "Profile.h"

namespace grav::v201 {
// Original GravNav 2.0.1 for Windows x64 (Nexus 18995).
inline constexpr uint32_t imageSize=0x28F000, fileSize=0x24A200, stamp=0x6B307924;
inline constexpr uint32_t versionRva=0x234410, versionValue=0x02000010;
inline constexpr char sha256[]="4EA186DA690AE53D3A1CAE02BDF7E30B3801E3275D843F381BC32B97E7F08012";
inline constexpr uint32_t padHints=0x27DFA7, usingPad=0x23D576, prefix=0x233DD0, platform=0x233DC8;
inline constexpr uint32_t drawText=0x107C60, translate=0x4ABE0, line=0xDD800, style=0xDDA20,
                   invoke=0x15220, ink=0xDA1E0, favLabel=0xD2B00, frameInput=0x3D040, takeHold=0x3D0A0;
inline constexpr uint32_t readDown=0x3C6B0, readCount=0x3C700, setMask=0x3CE40;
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
    {0x3D180,0xc3002003ef05b60fULL},
    {readDown,0x8bff518d3e74c985ULL},
    {readCount,0x8bff518d3774c985ULL},
    {setMask,0x0736158d4cc98b44ULL},
};
inline constexpr Call calls[]={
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
    // Held Cross on travel cards uses a tail jump.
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
inline constexpr Profile profile{
    "2.0.1", imageSize, fileSize, stamp, versionRva, versionValue, sha256,
    padHints, usingPad, prefix, platform,
    drawText, translate, line, style, invoke, ink, favLabel, frameInput, takeHold,
    readDown, readCount, setMask, functions, calls
};
}
