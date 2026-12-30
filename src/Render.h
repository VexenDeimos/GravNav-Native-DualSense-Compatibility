#pragma once
#include "Prompts.h"
namespace grav {
enum class Field { Key, Card, Sentence };

// The caller is always a specific prompt field. Keep native alignment, measured
// return widths, background frames and every action label in GravNav's control.
template <class Painter>
double render(Painter& p,Field field,View english,bool pad,bool ps,double x,double y,double w,double size) {
    const bool sentence=field==Field::Sentence;
    const Prompt kind=identify(english,pad,ps,sentence);
    if (kind==Prompt::Original || (!sentence && (size!=12.0 || (w!=140.0 && w!=20.0))))
        return p.original();
    if (kind==Prompt::Panels) return p.text(str("L1/R1"),x,y,w);
    const double cy=y+(field==Field::Card?7.0:(sentence?size*0.5+2.0:9.0));
    const double advance=sentence?size*0.88:11.0;
    const auto icon=[&](Prompt id,double left) {
        p.symbol(id,left+advance*0.5+(field==Field::Key?1.0:0.0),cy,advance*0.5);
    };
    if (kind!=Prompt::Hold && kind!=Prompt::Sentence && kind!=Prompt::Zoom) {
        icon(kind,x);
        return advance;
    }
    // Translate the entire original string first so each language can keep
    // its own word order, punctuation and travel verb.
    const View localized=p.translate(english);
    if (!localized.p || !localized.n || localized.n>512) return p.original();
    if (kind==Prompt::Zoom) {
        size_t at=token(localized,"RB");
        if (at==localized.n) return p.original();
        char copy[513]{};
        memcpy(copy,localized.p,localized.n);
        copy[at+1]='1';
        return p.text({copy,localized.n},x,y,w);
    }
    const size_t at=token(localized,"A");
    if (at==localized.n || w<32.0) return p.original();
    size_t end=at, start=at+1;
    while(end && localized.p[end-1]==' ') --end;
    while(start<localized.n && localized.p[start]==' ') ++start;
    double offset=0;
    if(end) {
        offset=p.text({localized.p,end},x,y,w-advance-8.0);
        if(end<at) offset+=4.0;
    }
    icon(Prompt::Cross,x+offset);
    offset+=advance;
    if(start<localized.n) {
        if(start>at+1) offset+=4.0;
        if (w>offset+4.0)
            offset+=p.text({localized.p+start,localized.n-start},x+offset,y,w-offset);
    }
    return offset;
}
}
