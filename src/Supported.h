#pragma once
#include "GravNav201.h"
#include "GravNav210.h"

namespace grav {
inline constexpr const Profile* supported[]={&v210::profile,&v201::profile};

inline const Profile* matchBuild(uint64_t length,const uint8_t (&digest)[32]) {
    constexpr char hex[]="0123456789ABCDEF";
    for(const auto* profile:supported) {
        if(profile->fileSize!=length) continue;
        size_t i=0;
        while(i<32 && profile->sha256[2*i]==hex[digest[i]>>4] &&
              profile->sha256[2*i+1]==hex[digest[i]&15]) ++i;
        if(i==32) return profile;
    }
    return nullptr;
}

// Recheck loaded routines in addition to the disk hash. A partial match
// must leave every input and rendering route alone.
inline bool routesMatch(const Profile& profile,const uint8_t* image,size_t length) {
    if(!image || length!=profile.imageSize) return false;
    for(const auto& f:profile.functions)
        if(f.rva>length-sizeof(f.start) || memcmp(image+f.rva,&f.start,sizeof(f.start))!=0) return false;
    for(const auto& c:profile.calls)
        if(c.at>length-5 || (c.at&0xfff)>4091 || !expected(image+c.at,c)) return false;
    return true;
}
}
