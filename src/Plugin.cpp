// GravNav - Native DualSense Compatibility. Windows x64, SFSE 1.16.244.0.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <bcrypt.h>
#ifdef _MSC_VER
#include <intrin.h>
#endif
#include <stdio.h>
#include <stdarg.h>
#include <wchar.h>
#include "Render.h"
#include "Supported.h"
#include "Controls.h"

namespace grav {
constexpr uint32_t runtime=0x01100F40u;
struct PluginInfo {
    uint32_t dataVersion,version;
    char name[256],author[256];
    uint32_t addressFlags,structureFlags,runtimes[16],minimum,reserved,breaking;
};
static_assert(sizeof(PluginInfo)==0x25c && offsetof(PluginInfo,runtimes)==528);
struct LoadInterface {
    uint32_t sfseVersion, runtimeVersion, interfaceVersion;
    void* (*query)(uint32_t);
    uint32_t (*handle)();
};
struct Message { const char* sender; uint32_t type, length; void* data; };
struct Messages { uint32_t version; bool (*listen)(uint32_t,const char*,void (*)(Message*)); };
struct Tasks { uint32_t version; void (*add)(void*); void (*permanent)(void*); };

namespace {
wchar_t logFile[1024]{};
SRWLOCK logLock=SRWLOCK_INIT;
uint8_t* base=nullptr;
// Assigned once before the first route is installed. Never guess a layout.
const Profile* activeBuild=nullptr;
Tasks* tasks=nullptr;
constexpr char marker[]="GravNav DualSense Compatibility v1.0.1";
constexpr char action[]="GravNav.ToggleMenu";
using EdgeRead=uint32_t(*)(const char*);
using EdgeBlock=const char*(*)();
using EdgeRegister=uint32_t(*)(const char*,const char*,const char*);
EdgeRead mapped=nullptr,take=nullptr;
EdgeBlock blocked=nullptr;
alignas(8) volatile LONG64 pending=0;
bool registered=false;
volatile LONG ready=0;
uint64_t framePress=0;
DWORD frameThread=0;
bool edgePresentation=false;

void startLog() {
    wchar_t docs[MAX_PATH]{},dir[800]{};
    if (FAILED(SHGetFolderPathW(nullptr,CSIDL_PERSONAL,nullptr,SHGFP_TYPE_CURRENT,docs))) return;
    swprintf(dir,800,L"%ls\\My Games\\Starfield\\SFSE\\Logs",docs);
    SHCreateDirectoryExW(nullptr,dir,nullptr);
    swprintf(logFile,1024,L"%ls\\GravNav_DualSenseCompatibility.log",dir);
    HANDLE f=CreateFileW(logFile,GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
                         CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f!=INVALID_HANDLE_VALUE) CloseHandle(f);
}
void report(const char* format,...) {
    if(!logFile[0]) return;
    char line[450]{},msg[380]{};
    va_list args; va_start(args,format); vsnprintf(msg,sizeof(msg),format,args); va_end(args);
    SYSTEMTIME t{}; GetLocalTime(&t);
    snprintf(line,sizeof(line),"[%02u:%02u:%02u.%03u] %s\r\n",unsigned(t.wHour),unsigned(t.wMinute),
             unsigned(t.wSecond),unsigned(t.wMilliseconds),msg);
    AcquireSRWLockExclusive(&logLock);
    HANDLE f=CreateFileW(logFile,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                         nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f!=INVALID_HANDLE_VALUE) {
        DWORD n=0;
        WriteFile(f,line,static_cast<DWORD>(strlen(line)),&n,nullptr);
        CloseHandle(f);
    }
    ReleaseSRWLockExclusive(&logLock);
}

template<class Fn> Fn native(uintptr_t rva) {return reinterpret_cast<Fn>(base+rva);}
template<class Fn> Fn api(HMODULE mod,const char* name) {
    FARPROC p=mod?GetProcAddress(mod,name):nullptr;
    Fn out=nullptr; static_assert(sizeof(out)==sizeof(p)); memcpy(&out,&p,sizeof(out)); return out;
}

const Profile* identifyBuild(HMODULE module) {
    wchar_t path[2048]{};
    DWORD n=GetModuleFileNameW(module,path,2048);
    if(!n || n>=2048) return nullptr;
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if(file==INVALID_HANDLE_VALUE) return nullptr;
    LARGE_INTEGER size{};
    BCRYPT_ALG_HANDLE provider=nullptr;
    BCRYPT_HASH_HANDLE hash=nullptr;
    BYTE block[16384],digest[32]{};
    bool knownSize=false;
    if(GetFileSizeEx(file,&size)) {
        for(const auto* candidate:supported)
            if(size.QuadPart==candidate->fileSize) knownSize=true;
    }
    bool ok=knownSize &&
        BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0 &&
        BCryptCreateHash(provider,&hash,nullptr,0,nullptr,0,0)>=0;
    DWORD total=0;
    while(ok && total<size.QuadPart) {
        DWORD bytes=0;
        ok=ReadFile(file,block,sizeof(block),&bytes,nullptr) && bytes && BCryptHashData(hash,block,bytes,0)>=0;
        total+=bytes;
    }
    ok=ok && total==size.QuadPart && BCryptFinishHash(hash,digest,32,0)>=0;
    if(hash) BCryptDestroyHash(hash);
    if(provider) BCryptCloseAlgorithmProvider(provider,0);
    CloseHandle(file);
    return ok ? matchBuild(total,digest) : nullptr;
}
bool imageMatches(HMODULE module) {
    const auto* dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<0 || dos->e_lfanew>0x800) return false;
    const auto* nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
    if(nt->Signature!=IMAGE_NT_SIGNATURE || nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64 ||
       nt->FileHeader.TimeDateStamp!=activeBuild->stamp || nt->OptionalHeader.SizeOfImage!=activeBuild->imageSize) return false;
    const auto* ver=api<const PluginInfo*>(module,"SFSEPlugin_Version");
    if(reinterpret_cast<const uint8_t*>(ver)!=base+activeBuild->versionRva || ver->dataVersion!=1 ||
       ver->version!=activeBuild->versionValue || ver->runtimes[0]!=runtime || memcmp(ver->name,"GravNav",8)!=0) return false;
    return routesMatch(*activeBuild,base,nt->OptionalHeader.SizeOfImage);
}

// Read the active controller type only. No device is opened and the patch
// never generates mouse, keyboard, XInput or native gamepad events.
template<class T> bool readValue(uintptr_t p,T& v) {
    SIZE_T n=0;
    return p>=0x10000 && ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(p),
                                           &v,sizeof(v),&n) && n==sizeof(v);
}
// Resolve the layout independently of the displayed prompts. A keyboard
// frame (255) does not turn a connected DualSense into an Xbox controller.
Layout layout;
PadKind detectController() {
    const auto game=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    uintptr_t mgr=0,vt=0,handler=0,device=0,getter=0;
    uint8_t active=255;
    if(game && readValue(game+0x5FD9CD8,mgr) && readValue(mgr,vt) && vt==game+0x4D59D70 &&
       readValue(mgr+0x60,active)) {
        if(active==1) return PadKind::PlayStation;
        if(active==0) return PadKind::Xbox;
        // Even with the keyboard active we can identify a USB DualSense
        // or the native PS type getter on SAD's Bluetooth delegate.
        if(readValue(mgr+0x78,handler) && readValue(handler,vt) && vt==game+0x4D5B988 &&
           readValue(handler+0xC0,device) && readValue(device,vt) && vt &&
           (vt==game+0x4D5BD70 || (readValue(vt+0x58,getter) && getter==game+0x2B75D0)))
            return PadKind::PlayStation;
    }
    uint32_t platform=0;
    memcpy(&platform,base+activeBuild->platform,sizeof(platform));
    if(platform==3 || ((platform==1 || platform==2) && memcmp(base+activeBuild->prefix,"PSN_",4)==0))
        return PadKind::PlayStation;
    return PadKind::Unknown;
}
bool isPS() {return layout.ps || edgePresentation;}

uint32_t physicalCount(uint32_t id) {
    return native<uint32_t(*)(uint32_t)>(activeBuild->readCount)(id);
}
uint32_t presses(uint32_t button) {
    return layout.count(button,physicalCount);
}
bool down(uint32_t button) {
    return native<bool(*)(uint32_t)>(activeBuild->readDown)(padCode(button,layout.ps));
}
void capture(uint32_t mask) {
    layout.capture=mask;
    const uint32_t translated=padMask(mask,layout.ps);
    native<void(*)(uint32_t)>(activeBuild->setMask)(translated);
    static unsigned reports=0;
    if(reports<10) {
        ++reports;
        report("Menu capture %s | logical 0x%04X -> native 0x%04X",layout.ps?"PS":"original",mask,translated);
    }
}
void refreshLayout(PadKind kind) {
    if(layout.select(kind,physicalCount)) {
        if(layout.capture) capture(layout.capture);
        report("Input layout: %s",layout.ps?"PlayStation (R3=0x04, Cross=0x4000)":"original");
    }
}

using Text=double(*)(void*,const Label*,double,double,double,double,uint32_t,int,bool);
struct NativePainter {
    void* painter;
    const Label* source;
    double x0,y0,width,size;
    uint32_t color;
    int align;
    bool fit;
    double original() const {
        return native<Text>(activeBuild->drawText)(painter,source,x0,y0,width,size,color,align,fit);
    }
    double text(View textValue,double x,double y,double w) const {
        const auto label=Label::borrow(textValue);
        return native<Text>(activeBuild->drawText)(painter,&label,x,y,w,size,color,align,fit);
    }
    View translate(View en) const {
        View out{};
        native<View*(*)(View*,const View*)>(activeBuild->translate)(&out,&en);
        return out;
    }
    void symbol(Prompt id,double x,double y,double radius) const {
        auto ink=native<uint32_t(*)(uint32_t)>(activeBuild->ink);
        auto style=native<void(*)(void*,double,uint32_t,double)>(activeBuild->style);
        auto segment=native<void(*)(void*,double,double,double,double)>(activeBuild->line);
        auto invoke=native<bool(*)(void*,const char*,void*,const void*,size_t)>(activeBuild->invoke);
        style(painter,1.55,ink(color),1.0);
        shape(id,x,y,radius,[&](double x1,double y1,double x2,double y2){segment(painter,x1,y1,x2,y2);});
        // Match GravNav's Painter::NoLine before the surrounding SoftFrame.
        invoke(static_cast<uint8_t*>(painter)+0x38,"lineStyle",nullptr,nullptr,0);
    }
};

template<Field field>
double draw(void* p,const Label* label,double x,double y,double w,double size,uint32_t color,int align,bool fit) {
    NativePainter painter{p,label,x,y,w,size,color,align,fit};
    if (!base[activeBuild->padHints] || !InterlockedCompareExchange(&ready,0,0)) return painter.original();
    const auto view=label->view();
    auto kind=identify(view,true,true,field==Field::Sentence);
    if(kind==Prompt::Original) return painter.original();
    const bool ps=isPS();
    static volatile LONG seen=0;
    const LONG flag=ps?1:2;
    if(!(InterlockedOr(&seen,flag)&flag)) report("Controller hints: %s",ps?"PlayStation":"original labels (no PS selector)");
    return render(painter,field,view,true,ps,x,y,w,size);
}

Label* favoriteName(Label* storage) {
    // GravNav formats both the empty Favorites page and the row hint with
    // this short key name. Its footer uses the same name for the square icon.
    auto* value=native<Label*(*)(Label*)>(activeBuild->favLabel)(storage);
    if(InterlockedCompareExchange(&ready,0,0) && base[activeBuild->padHints] && value && value->capacity==15 &&
       eq(value->view(),"X") && isPS()) {
        memcpy(value->storage.buf,"Square",7);
        value->length=6;
    }
    return value;
}

bool inForeground() {
    DWORD pid=0;
    const auto wnd=GetForegroundWindow();
    return wnd && GetWindowThreadProcessId(wnd,&pid) && pid==GetCurrentProcessId();
}

// Game thread only. SAD handles chord suppression, duplicate assignments,
// button edges and transport changes. Only a timestamp crosses to the UI thread.
struct GameTick {
    virtual void Run() {
        if(!registered) return;
        const bool pressed=take(action)==1;
        if(!pressed && !InterlockedCompareExchange64(&pending,0,0)) return;
        if(!mapped(action) || !inForeground() || blocked()) {
            InterlockedExchange64(&pending,0);
        } else if(pressed) {
            InterlockedExchange64(&pending,static_cast<LONG64>(GetTickCount64()));
        }
    }
    virtual void Destroy() {}
};
GameTick tick;

// GravNav serializes the UI update. Snapshot and discard on each pass, even
// when the ship HUD is blocked and it will never query the gamepad shortcut.
void* startFrame(void* mouse) {
    void* result=native<void*(*)(void*)>(activeBuild->frameInput)(mouse);
    framePress=static_cast<uint64_t>(InterlockedExchange64(&pending,0));
    frameThread=GetCurrentThreadId();
    edgePresentation=false;
    refreshLayout(detectController());
    return result;
}
bool padHold(uint32_t button,float seconds) {
    const auto id=padCode(button,layout.ps);
    const bool physical=native<bool(*)(uint32_t,float)>(activeBuild->takeHold)(id,seconds);
    static unsigned reports=0;
    if(physical && reports<8) {
        ++reports;
        report("Physical hold accepted | logical 0x%04X -> native 0x%04X",button,id);
    }
    const uint64_t t=framePress;
    framePress=0;
    if(!t || GetCurrentThreadId()!=frameThread || !validTicket(t,GetTickCount64(),inForeground())) return physical;
    // The mapped Edge press is a controller event. Set only GravNav's last
    // input flag, leaving physical button state and the repair tap untouched.
#ifdef _MSC_VER
    _InterlockedExchange8(reinterpret_cast<volatile char*>(base+activeBuild->usingPad),1);
#else
    __atomic_store_n(base+activeBuild->usingPad,static_cast<uint8_t>(1),__ATOMIC_SEQ_CST);
#endif
    edgePresentation=true;
    refreshLayout(PadKind::PlayStation);
    static volatile LONG first=0;
    if(!InterlockedExchange(&first,1)) report("Edge press routed to GravNav's guarded toggle.");
    // The caller still enforces ship HUD, text capture, jump and menu checks.
    return true;
}

// Windows can load the two SFSE plugins farther apart than a direct
// x64 relative call can reach. Reserve just one nearby page for the nine
// fixed routes of this build. Never repurpose bytes in either DLL.
Relay* nearbyPage(uintptr_t module) {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    const uintptr_t step=info.dwAllocationGranularity;
    if(!step || (step&(step-1))!=0 || info.dwPageSize!=4096) return nullptr;
    const auto low=reinterpret_cast<uintptr_t>(info.lpMinimumApplicationAddress);
    const auto high=reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress);
    constexpr uintptr_t radius=0x7f000000u;
    const uintptr_t first=module>low+radius ? module-radius : low;
    const uintptr_t last=module+radius<high ? module+radius : high;
    auto find=[&](uintptr_t begin,uintptr_t end)->Relay*{
        uintptr_t where=(begin+step-1)&~(step-1);
        while(where<end && end-where>=4096) {
            MEMORY_BASIC_INFORMATION region{};
            if(!VirtualQuery(reinterpret_cast<void*>(where),&region,sizeof(region))) break;
            const auto next=reinterpret_cast<uintptr_t>(region.BaseAddress)+region.RegionSize;
            if(next<=where) break;
            if(region.State==MEM_FREE && next-where>=4096) {
                void* p=VirtualAlloc(reinterpret_cast<void*>(where),4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
                if(p) return static_cast<Relay*>(p);
            }
            where=(next+step-1)&~(step-1);
        }
        return nullptr;
    };
    if(auto* page=find(module+activeBuild->imageSize,last)) return page;
    return find(first,module);
}

// All targets and branch instructions are validated as a set before
// changing page protections. The relay is executable only after it is sealed.
bool connect() {
    const auto& calls=activeBuild->calls;
    const uintptr_t targets[Count]={
        reinterpret_cast<uintptr_t>(&draw<Field::Key>),
        reinterpret_cast<uintptr_t>(&draw<Field::Card>),
        reinterpret_cast<uintptr_t>(&draw<Field::Sentence>),
        reinterpret_cast<uintptr_t>(&favoriteName),
        reinterpret_cast<uintptr_t>(&startFrame),
        reinterpret_cast<uintptr_t>(&padHold),
        reinterpret_cast<uintptr_t>(&down),
        reinterpret_cast<uintptr_t>(&presses),
        reinterpret_cast<uintptr_t>(&capture)
    };
    int32_t prior[callCount]{},offset[callCount]{};
    struct Page {uint8_t* address; DWORD previous;};
    Page pages[callCount]{};
    size_t pageCount=0;
    for(size_t i=0;i<callCount;++i) {
        const auto& c=calls[i];
        uint8_t* at=base+c.at;
        if(!expected(at,c)) {
            report("GravNav branch changed at +0x%X. Nothing installed.",c.at);
            return false;
        }
        memcpy(&prior[i],at+1,sizeof(int32_t));
        auto* page=base+(c.at&~0xfffu);
        bool found=false;
        for(size_t k=0;k<pageCount;++k) if(pages[k].address==page) found=true;
        if(!found) pages[pageCount++]={page,0};
    }
    const auto module=reinterpret_cast<uintptr_t>(base);
    Relay* relay=nullptr;
    if(!plan(*activeBuild,module,targets,offset)) {
        relay=nearbyPage(module);
        if(!relay) {report("Direct calls out of range. No nearby page available.");return false;}
        uintptr_t local[Count]{};
        for(size_t k=0;k<Count;++k) {
            relay[k].bind(targets[k]);
            local[k]=reinterpret_cast<uintptr_t>(&relay[k]);
        }
        DWORD old=0;
        if(!plan(*activeBuild,module,local,offset) || !VirtualProtect(relay,4096,PAGE_EXECUTE_READ,&old) ||
           !FlushInstructionCache(GetCurrentProcess(),relay,4096)) {
            report("Unable to prepare nearby routes. Windows error %lu.",GetLastError());
            VirtualFree(relay,0,MEM_RELEASE);
            return false;
        }
    }
    size_t unlocked=0;
    for(;unlocked<pageCount;++unlocked) {
        if(!VirtualProtect(pages[unlocked].address,4096,PAGE_EXECUTE_WRITECOPY,&pages[unlocked].previous)) {
            report("Cannot prepare GravNav page %u. Windows error %lu.",unsigned(unlocked),GetLastError());
            break;
        }
    }
    bool ok=unlocked==pageCount;
    for(size_t i=0;i<callCount && ok;++i) ok=expected(base+calls[i].at,calls[i]);
    if(ok) {
        for(size_t i=0;i<callCount;++i) memcpy(base+calls[i].at+1,&offset[i],4);
        for(size_t k=0;k<pageCount;++k)
            if(!FlushInstructionCache(GetCurrentProcess(),pages[k].address,4096)) ok=false;
        if(!ok) {
            for(size_t i=0;i<callCount;++i) memcpy(base+calls[i].at+1,&prior[i],4);
            for(size_t k=0;k<pageCount;++k) FlushInstructionCache(GetCurrentProcess(),pages[k].address,4096);
        }
    }
    while(unlocked) {
        DWORD ignored=0;
        Page& p=pages[--unlocked];
        if(!VirtualProtect(p.address,4096,p.previous,&ignored)) {
            if (!VirtualProtect(p.address,4096,PAGE_EXECUTE_READ,&ignored))
                report("Warning: original code page protection could not be restored.");
        }
    }
    if(!ok && relay) VirtualFree(relay,0,MEM_RELEASE);
    if(ok) report("GravNav routing: %s | %u verified sites",relay?"nearby relay":"direct",unsigned(callCount));
    return ok;
}

void install() {
    const HMODULE grav=GetModuleHandleW(L"GravNav.dll");
    if(!grav) {report("Inactive: GravNav.dll is not loaded."); return;}
    base=reinterpret_cast<uint8_t*>(grav);
    activeBuild=identifyBuild(grav);
    if(!activeBuild) {report("Inactive: expected the original GravNav 2.1.0 or 2.0.1 DLL (SHA256 mismatch or file unreadable).");return;}
    if(!imageMatches(grav)) {report("Inactive: GravNav image, renderer or input calls differ from %s.",activeBuild->version);return;}
    HMODULE pinned=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&logFile),&pinned)) {
        report("Inactive: could not keep the companion loaded."); return;
    }
    const auto sad=GetModuleHandleW(L"StarfieldDualSense.dll");
    const auto reg=api<EdgeRegister>(sad,"SAD_RegisterEdgeActionV1");
    mapped=api<EdgeRead>(sad,"SAD_IsEdgeActionMappedV1");
    take=api<EdgeRead>(sad,"SAD_TakeEdgeActionV1");
    blocked=api<EdgeBlock>(sad,"SAD_CompanionGameplayBlockV1");
    const bool offer=reg && mapped && take && blocked && tasks && tasks->permanent;
    if(!connect()) {report("Inactive: could not install GravNav controls and prompts.");return;}
    InterlockedExchange(&ready,1);
    if(offer && reg(action,"GravNav","Toggle GravNav")==1) {
        registered=true;
        tasks->permanent(&tick);
    }
    report("READY | GravNav %s | controls and PS prompts installed | Edge: %s",activeBuild->version,registered?"GravNav / Toggle GravNav":"unavailable (physical controls enabled)");
}
void onMessage(Message* msg) {
    static volatile LONG installed=0;
    if(msg && msg->type==1 && !InterlockedExchange(&installed,1)) install();
}
}
}
extern "C" __declspec(dllexport) const grav::PluginInfo SFSEPlugin_Version={
    1,0x01000010u,"GravNav_DualSenseCompatibility","VexenDeimos",0,0,{grav::runtime},0,0,0
};
extern "C" __declspec(dllexport) bool SFSEPlugin_Load(const grav::LoadInterface* sfse) {
    using namespace grav;
    startLog();
    report("%s",marker);
    if(!sfse || !sfse->query || !sfse->handle || sfse->runtimeVersion!=runtime) {
        report("Unsupported runtime. Expected Starfield 1.16.244.0.");return false;
    }
    auto* bus=static_cast<Messages*>(sfse->query(1));
    tasks=static_cast<Tasks*>(sfse->query(4));
    if(!bus || !bus->listen || !bus->listen(sfse->handle(),"SFSE",onMessage)) {
        report("SFSE messaging unavailable.");return false;
    }
    return true;
}
