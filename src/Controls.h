#pragma once
#include <stdint.h>
#include <stddef.h>

namespace grav {
// Logical codes are GravNav's own pad settings. The second column is
// Starfield's native PS ButtonEvent id, including SAD's Bluetooth events.
// No HID state, XInput emulation or game-wide input changes are required.
struct Binding { uint32_t logical, ps; };
constexpr Binding bindings[]={
    {0x0001,0x0010}, {0x0002,0x0040}, // up / down
    {0x0004,0x0080}, {0x0008,0x0020}, // left / right
    {0x0040,0x0002}, {0x0080,0x0004}, // L3 / R3
    {0x0100,0x0400}, {0x0200,0x0800}, // L1 / R1
    {0x1000,0x4000}, {0x2000,0x2000}, // Cross / Circle
    {0x4000,0x8000}, {0x8000,0x1000}, // Square / Triangle
    {0x0010,0x0008}                    // Menu / Options
};
constexpr size_t bindingCount=sizeof(bindings)/sizeof(bindings[0]);
constexpr uint32_t padCode(uint32_t code,bool ps) {
    if(ps) for(const auto& b:bindings) if(code==b.logical) return b.ps;
    return code;
}
constexpr uint32_t padMask(uint32_t input,bool ps) {
    if(!ps) return input;
    uint32_t mapped=0;
    for(const auto& b:bindings) {
        if(input&b.logical) mapped|=b.ps;
        input&=~b.logical;
    }
    return mapped|input;
}

enum class PadKind {Unknown, Xbox, PlayStation};

// One layout per serialized GravNav update. Keyboard prompts are not a
// change of pad. Do not feed one button's accumulated presses to another
// button when a different controller is connected with the menu open.
struct Layout {
    bool ps=false;
    uint32_t capture=0;
    uint32_t bias[bindingCount]{};
    template<class Counter> bool select(PadKind choice, Counter readCount) {
        if(choice==PadKind::Unknown || (choice==PadKind::PlayStation)==ps) return false;
        if(capture) {
            for(size_t i=0;i<bindingCount;++i) {
                const auto& b=bindings[i];
                if(b.ps!=b.logical)
                    bias[i]+=readCount(ps?b.ps:b.logical)-readCount(ps?b.logical:b.ps);
            }
        }
        ps=!ps;
        return true;
    }
    template<class Counter> uint32_t count(uint32_t logical, Counter readCount) const {
        for(size_t i=0;i<bindingCount;++i)
            if(bindings[i].logical==logical) return readCount(ps?bindings[i].ps:logical)+bias[i];
        return readCount(logical);
    }
};
}
