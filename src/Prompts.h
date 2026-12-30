#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace grav {
// Passed as a pointer to a read-only, Microsoft x64 release string. Neither
// side frees memory owned by the other. Only the synchronous call borrows data.
struct View { const char* p; size_t n; };
struct Label {
    union Storage { char buf[16]; const char* ptr; } storage;
    size_t length, capacity;
    View view() const { return {capacity < 16 ? storage.buf : storage.ptr, length}; }
    static Label borrow(View v) {
        Label s{};
        s.length=v.n;
        if (v.n<=15) {
            if (v.n) memcpy(s.storage.buf,v.p,v.n);
            s.capacity=15;
        } else {
            s.storage.ptr=v.p;
            s.capacity=v.n;
        }
        return s;
    }
};
static_assert(sizeof(Label)==32 && sizeof(View)==16, "Windows x64");
inline View str(const char* s) {return {s,strlen(s)};}
inline bool eq(View v,const char* s) {
    return v.p && v.n==strlen(s) && memcmp(v.p,s,v.n)==0;
}

enum class Prompt { Original, Cross, Circle, Square, Triangle, Panels, Hold, Sentence, Zoom };
inline Prompt identify(View v,bool pad,bool ps,bool inlineText) {
    if (!pad || !ps) return Prompt::Original;
    if (inlineText) {
        if (eq(v,"Hold A to travel") || eq(v,"Hold A to jump") || eq(v,"Press A to open the system")) return Prompt::Sentence;
        if (eq(v,"Zoom in (RB) to pick planets directly")) return Prompt::Zoom;
    } else {
        if (eq(v,"A")) return Prompt::Cross;
        if (eq(v,"B")) return Prompt::Circle;
        if (eq(v,"X") || eq(v,"Square")) return Prompt::Square;
        if (eq(v,"Y")) return Prompt::Triangle;
        if (eq(v,"LB/RB")) return Prompt::Panels;
        if (eq(v,"Hold A")) return Prompt::Hold;
    }
    return Prompt::Original;
}

inline bool separator(char c) {
    return c==' ' || c=='\t' || c=='(' || c==')' || c==',' || c=='.' || c=='!' || c==':';
}
// Look for one isolated controller token after native translation. In particular,
// don't replace the A inside a word or the Portuguese article "a".
inline size_t token(View v,const char* key) {
    const size_t n=strlen(key);
    size_t found=v.n;
    if (!n || !v.p || v.n>512) return found;
    for(size_t i=0;i+n<=v.n;++i) {
        if ((!i || separator(v.p[i-1])) && (i+n==v.n || separator(v.p[i+n])) && memcmp(v.p+i,key,n)==0) {
            if (found!=v.n) return v.n;
            found=i;
        }
    }
    return found;
}
inline bool validTicket(uint64_t pressed,uint64_t now,bool focused) {
    return focused && pressed && now>=pressed && now-pressed<=100;
}

// Coordinates are local to the GravNav sprite, so panel movement, scaling,
// clipping and perspective still belong to the native UI.
template<class Segment>
inline unsigned shape(Prompt icon,double x,double y,double r,Segment draw) {
    switch(icon) {
    case Prompt::Cross:
        r*=0.87;
        draw(x-r,y-r,x+r,y+r); draw(x+r,y-r,x-r,y+r);
        return 2;
    case Prompt::Square:
        r*=0.88;
        draw(x-r,y-r,x+r,y-r); draw(x+r,y-r,x+r,y+r);
        draw(x+r,y+r,x-r,y+r); draw(x-r,y+r,x-r,y-r);
        return 4;
    case Prompt::Triangle:
        draw(x,y-r,x+r,y+r*0.80); draw(x+r,y+r*0.80,x-r,y+r*0.80);
        draw(x-r,y+r*0.80,x,y-r);
        return 3;
    case Prompt::Circle: {
        // A round outline at 11 stage pixels. No dependence on Unicode font coverage.
        constexpr double p[][2]={{1,0},{.92388,.38268},{.70711,.70711},{.38268,.92388},
            {0,1},{-.38268,.92388},{-.70711,.70711},{-.92388,.38268},
            {-1,0},{-.92388,-.38268},{-.70711,-.70711},{-.38268,-.92388},
            {0,-1},{.38268,-.92388},{.70711,-.70711},{.92388,-.38268}};
        for(unsigned i=0;i<16;++i) {
            const unsigned j=(i+1)%16;
            draw(x+r*p[i][0],y+r*p[i][1],x+r*p[j][0],y+r*p[j][1]);
        }
        return 16;
    }
    default: return 0;
    }
}
}
