// Portable C++17 regression tests. The only inputs are the patch's own headers.
#include "../src/Render.h"
#include "../src/Supported.h"

#include "../src/Controls.h"
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
using namespace grav;
unsigned checks = 0;

void check(bool ok, const char* expr, int line)
{
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "FAIL tests.cpp:%d  %s\n", line, expr);
        std::exit(EXIT_FAILURE);
    }
}
#define CHECK(expr) check((expr), #expr, __LINE__)
bool near(double x, double y) { return std::abs(x - y) < 1e-7; }

struct Text { std::string label; double x, y, w; };
struct Icon { Prompt kind; double x, y, radius; };

// Deliberately vary the text metrics. The widget must use the measured width
// even when the label is translated, drawn in a different font, or at an offset.
struct Painter {
    unsigned originals = 0, translations = 0;
    const char* translation = nullptr;
    double charWidth = 5;
    std::vector<Text> texts;
    std::vector<Icon> icons;

    double original() { ++originals; return 77.25; }
    View translate(View label) {
        ++translations;
        return translation ? str(translation) : label;
    }
    double text(View v, double x, double y, double w) {
        texts.push_back({std::string(v.p, v.n), x, y, w});
        return static_cast<double>(v.n) * charWidth;
    }
    void symbol(Prompt id, double x, double y, double radius) {
        icons.push_back({id, x, y, radius});
    }
};

void labels()
{
    for (const char* s : {"", "X", "123456789012345", "1234567890123456", "Press A to open the system"}) {
        Label l = Label::borrow(str(s));
        CHECK(eq(l.view(), s));
        if (l.length <= 15) {
            CHECK(l.capacity == 15 && l.view().p == l.storage.buf && l.view().p[l.length] == '\0');
        } else {
            CHECK(l.capacity == l.length && l.view().p == s);
        }
    }
    CHECK(!eq({nullptr, 0}, ""));
    CHECK(!eq(str("AB"), "A"));
    CHECK(token(str("A halten"), "A") == 0);
    CHECK(token(str("Maint. A"), "A") == 7);
    CHECK(token(str("Segure A para a dobra"), "A") == 7);
    CHECK(token(str("Acerca (RB)"), "RB") == 8);
    CHECK(token(str("A/D"), "A") == 3);
    CHECK(token(str("A A"), "A") == 3);
    CHECK(token(str("GALAXY"), "A") == 6);
    CHECK(token(str("RBA"), "RB") == 3);
    CHECK(token({nullptr, 44}, "A") == 44);
    CHECK(token(str("A"), "") == 1);
}

void geometry()
{
    struct Seg { double x0, y0, x1, y1; };
    struct Shape { Prompt kind; unsigned count; };
    for (auto item : {Shape{Prompt::Cross, 2}, Shape{Prompt::Circle, 16},
                      Shape{Prompt::Square, 4}, Shape{Prompt::Triangle, 3}, Shape{Prompt::Original, 0}}) {
        std::vector<Seg> segments;
        const unsigned n = shape(item.kind, 30, 50, 5, [&](double x0, double y0, double x1, double y1) {
            segments.push_back({x0, y0, x1, y1});
        });
        CHECK(n == item.count && segments.size() == n);
        for (unsigned i = 0; i < n; ++i) {
            const auto& s = segments[i];
            CHECK(s.x0 >= 25 && s.x0 <= 35 && s.x1 >= 25 && s.x1 <= 35);
            CHECK(s.y0 >= 45 && s.y0 <= 55 && s.y1 >= 45 && s.y1 <= 55);
            CHECK(!near(s.x0, s.x1) || !near(s.y0, s.y1));
            if (item.kind == Prompt::Cross) {
                CHECK(near(s.x0 + s.x1, 60) && near(s.y0 + s.y1, 100));
                CHECK((i == 0) == (s.x0 < s.x1));
            } else {
                const auto& next = segments[(i + 1) % n];
                CHECK(near(s.x1, next.x0) && near(s.y1, next.y0));
            }
            if (item.kind == Prompt::Square) CHECK(near(s.x0, s.x1) != near(s.y0, s.y1));
            if (item.kind == Prompt::Circle) CHECK(std::abs(std::hypot(s.x0 - 30, s.y0 - 50) - 5) < 0.001);
        }
    }
}

void unchanged(const char* label, Field field, bool pad, bool ps, double w = 140,
               double size = 12, const char* translation = nullptr)
{
    Painter p;
    p.translation = translation;
    CHECK(render(p, field, str(label), pad, ps, 2, 8, w, size) == 77.25);
    CHECK(p.originals == 1 && p.texts.empty() && p.icons.empty());
}

void keyFields()
{
    struct KeyField { const char* label; Prompt kind; };
    const KeyField keys[] = {{"A", Prompt::Cross}, {"B", Prompt::Circle}, {"X", Prompt::Square},
                                {"Square", Prompt::Square}, {"Y", Prompt::Triangle}};
    for (const auto& b : keys) {
        for (Field field : {Field::Key, Field::Card}) {
            Painter p;
            CHECK(render(p, field, str(b.label), true, true, 5.5, 2, 140, 12) == 11);
            CHECK(!p.originals && !p.translations && p.texts.empty() && p.icons.size() == 1);
            const auto& i = p.icons.front();
            CHECK(i.kind == b.kind && i.radius == 5.5);
            CHECK(i.x == (field == Field::Key ? 12 : 11));
            CHECK(i.y == (field == Field::Key ? 11 : 9));
        }
        unchanged(b.label, Field::Key, false, true);
        unchanged(b.label, Field::Key, true, false);
        unchanged(b.label, Field::Sentence, true, true);
    }
    for (const char* name : {"X", "Square"}) {
        Painter p;
        CHECK(render(p, Field::Key, str(name), true, true, 100, 20, 20, 12) == 11);
        CHECK(p.icons.size() == 1 && p.icons[0].kind == Prompt::Square);
        CHECK(p.icons[0].x - p.icons[0].radius >= 100 && p.icons[0].x + p.icons[0].radius <= 120);
    }
    for (const char* key : {"A-Z", "A/D", "Enter", "LMB", "RMB", "B2", "D-Pad R", "R3", "L3", "A+", "a", "Hold Enter", ""})
        unchanged(key, Field::Key, true, true);
    unchanged("A", Field::Key, true, true, 60);
    unchanged("X", Field::Key, true, true, 140, 15);
    unchanged("Hold A", Field::Key, false, true);
    unchanged("LB/RB", Field::Key, true, false);
    unchanged("Hold A to jump", Field::Key, true, true);
    unchanged("Hold A to jump", Field::Sentence, false, true);
    unchanged("Press A to open the system", Field::Sentence, true, false);
    Painter p;
    CHECK(render(p, Field::Key, str("LB/RB"), true, true, 11, 2, 140, 12) == 25);
    CHECK(p.texts.size() == 1 && p.texts[0].label == "L1/R1" && p.icons.empty());
    CHECK(p.texts[0].x == 11 && p.texts[0].y == 2 && p.texts[0].w == 140);
}

void translatedHints()
{
    for (double metric : {4.0, 6.25}) {
        Painter p;
        p.charWidth = metric;
        const double width = render(p, Field::Key, str("Hold A"), true, true, 30, 8, 140, 12);
        CHECK(near(width, 4 * metric + 4 + 11));
        CHECK(p.texts.size() == 1 && p.texts[0].label == "Hold" && p.texts[0].w == 121);
        CHECK(p.icons.size() == 1 && near(p.icons[0].x, 30 + 4 * metric + 4 + 6.5));
        CHECK(p.icons[0].kind == Prompt::Cross && p.icons[0].y == 17);
    }
    Painter card;
    card.translation = "A halten";
    CHECK(render(card, Field::Card, str("Hold A"), true, true, 10, 10, 140, 12) == 45);
    CHECK(card.icons.size() == 1 && card.icons[0].x == 15.5 && card.icons[0].y == 17);
    CHECK(card.texts.size() == 1 && card.texts[0].label == "halten" && card.texts[0].x == 25 && card.texts[0].w == 125);

    struct Example { const char *english, *translated, *before, *after; bool spaceAfter; };
    const Example samples[] = {
        {"Hold A to travel", "Hold A to travel", "Hold", "to travel", true},
        {"Hold A to jump", "Przytrzymaj A, aby skoczyć", "Przytrzymaj", ", aby skoczyć", false},
        {"Hold A to jump", "Segure A para a dobra", "Segure", "para a dobra", true},
        {"Hold A to travel", "Tieni premuto A per viaggiare", "Tieni premuto", "per viaggiare", true},
        {"Press A to open the system", "Appuyez sur A pour ouvrir le système", "Appuyez sur", "pour ouvrir le système", true},
        {"Press A to open the system", "Pulsa A para abrir el sistema", "Pulsa", "para abrir el sistema", true}
    };
    for (const auto& e : samples) {
        Painter p;
        p.translation = e.translated;
        const double w = render(p, Field::Sentence, str(e.english), true, true, 50, 7, 300, 15);
        const double left = static_cast<double>(strlen(e.before)) * 5 + 4;
        const double right = left + 13.2 + (e.spaceAfter ? 4 : 0);
        CHECK(p.translations == 1 && p.originals == 0 && p.texts.size() == 2 && p.icons.size() == 1);
        CHECK(p.texts[0].label == e.before && p.texts[1].label == e.after);
        CHECK(near(p.icons[0].x, 50 + left + 6.6) && near(p.icons[0].y, 16.5) && near(p.icons[0].radius, 6.6));
        CHECK(near(p.texts[1].x, 50 + right) && near(p.texts[1].w, 300 - right));
        CHECK(near(w, right + static_cast<double>(strlen(e.after)) * 5));
    }
    const char* zoom = "Zoom in (RB) to pick planets directly";
    Painter p;
    p.translation = "Zoomez (RB) pour choisir une planète";
    render(p, Field::Sentence, str(zoom), true, true, 10, 20, 250, 13);
    CHECK(p.texts.size() == 1 && p.texts[0].label == "Zoomez (R1) pour choisir une planète" && p.icons.empty());
    for (const char* invalid : {"", "Hold", "Hold A A", "Hold AAA", "Hold a"})
        unchanged("Hold A", Field::Key, true, true, 140, 12, invalid);
    unchanged(zoom, Field::Sentence, true, true, 250, 13, "Zoom (RB) (RB)");
    unchanged(zoom, Field::Sentence, true, true, 250, 13, "Zoom (LRB)");
    unchanged("Hold A to jump", Field::Sentence, true, true, 31, 15);
    std::string limit = "(RB)" + std::string(508, ' ');
    Painter atLimit;
    atLimit.translation = limit.c_str();
    render(atLimit, Field::Sentence, str(zoom), true, true, 0, 0, 256, 13);
    CHECK(atLimit.texts.size() == 1 && atLimit.texts.front().label == "(R1)" + std::string(508, ' '));
    limit.push_back(' ');
    unchanged(zoom, Field::Sentence, true, true, 256, 13, limit.c_str());
}

void controls() {
    // Order here follows the physical pad, not the implementation table.
    const uint32_t logical[]={0x80,0x40,1,8,2,4,0x100,0x200,0x1000,0x2000,0x4000,0x8000,0x10};
    const uint32_t ids[]={4,2,0x10,0x20,0x40,0x80,0x400,0x800,0x4000,0x2000,0x8000,0x1000,8};
    static_assert(bindingCount==sizeof(ids)/sizeof(ids[0]));
    for(size_t k=0;k<bindingCount;++k) {
        CHECK(padCode(logical[k],true)==ids[k]);
        CHECK(padCode(logical[k],false)==logical[k]);
        CHECK(padMask(logical[k],true)==ids[k]);
    }
    CHECK(padCode(0,true)==0 && padMask(0,true)==0);
    CHECK(padCode(9,true)==9 && padCode(10,true)==10);
    CHECK(padMask(0xf38f,true)==0xfcf4 && padMask(0xf3cf,true)==0xfcf6);
    CHECK(padMask(0xf34f,true)==0xfcf2 && padMask(0xf38f,false)==0xf38f);
    bool allMasks=true;
    for(uint32_t n=0;n<(1u<<bindingCount);++n) {
        uint32_t req=0, expected=0;
        for(size_t k=0;k<bindingCount;++k) if(n&(1u<<k)) {
            req|=logical[k];
            expected|=ids[k];
        }
        allMasks &= padMask(req,true)==expected && padMask(req,false)==req;
    }
    CHECK(allMasks);
    Layout l{};
    // The existing counters can differ even before the user opens GravNav.
    uint32_t raw[16]{};
    auto index=[](uint32_t bit) {unsigned i=0;while(bit>1){++i;bit>>=1;}return i;};
    auto counter=[&](uint32_t bit){return raw[index(bit)];};
    for(unsigned i=0;i<16;++i) raw[i]=i*127u;
    CHECK(l.select(PadKind::PlayStation,counter) && l.ps);
    l.capture=0xf38f;
    for(size_t k=0;k<bindingCount;++k) {
        uint32_t before[bindingCount]{};
        for(size_t i=0;i<bindingCount;++i) before[i]=l.count(logical[i],counter);
        ++raw[index(ids[k])];
        CHECK(!l.select(PadKind::Unknown,counter) && l.ps);
        for(size_t i=0;i<bindingCount;++i) CHECK(l.count(logical[i],counter)==before[i]+(i==k ? 1u:0u));
    }
    // Changing controller layout mid-menu must never replay a different count.
    uint32_t before[bindingCount]{};
    for(size_t i=0;i<bindingCount;++i) before[i]=l.count(logical[i],counter);
    CHECK(l.select(PadKind::Xbox,counter) && !l.ps);
    for(size_t i=0;i<bindingCount;++i) CHECK(l.count(logical[i],counter)==before[i]);
    ++raw[index(0x1000)];
    CHECK(l.count(0x1000,counter)==before[8]+1);
    CHECK(l.select(PadKind::PlayStation,counter) && l.ps);
    CHECK(l.count(0x1000,counter)==before[8]+1 && l.count(0x4000,counter)==before[10]);
    ++raw[index(0x4000)];
    CHECK(l.count(0x1000,counter)==before[8]+2 && l.count(0x4000,counter)==before[10]);
}
// Build a mock image from the reviewed entries. The optional reference.py
// check separately confirms them against either original DLL on disk.
void identify(const Profile& profile)
{
    const bool is210=&profile==&v210::profile;
    const auto& other=is210?v201::profile:v210::profile;
    const char* hash=is210 ?
        "84985ACF0C215E5E5E78D1730CF0AFADAA2838084B4B9E8B942F2503A4568C2B" :
        "4EA186DA690AE53D3A1CAE02BDF7E30B3801E3275D843F381BC32B97E7F08012";
    CHECK(profile.versionValue==(is210 ? 0x02010000u : 0x02000010u));
    CHECK(profile.fileSize==(is210 ? 0x24E600u : 0x24A200u));
    CHECK(std::strcmp(profile.version,is210 ? "2.1.0" : "2.0.1")==0);
    uint8_t digest[32]{};
    auto nibble=[](char c) { return c>='A' ? c-'A'+10 : c-'0'; };
    for(size_t i=0;i<32;++i)
        digest[i]=static_cast<uint8_t>(16*nibble(hash[2*i])+nibble(hash[2*i+1]));
    CHECK(matchBuild(profile.fileSize,digest)==&profile);
    CHECK(matchBuild(other.fileSize,digest)==nullptr);
    CHECK(matchBuild(profile.fileSize-1,digest)==nullptr);
    CHECK(matchBuild(0,digest)==nullptr);
    for(auto& b:digest) {
        b^=1;
        CHECK(matchBuild(profile.fileSize,digest)==nullptr);
        b^=1;
    }
    std::vector<uint8_t> image(profile.imageSize);
    for(const auto& f:profile.functions) {
        CHECK(f.rva+sizeof(f.start)<=image.size());
        memcpy(image.data()+f.rva,&f.start,sizeof(f.start));
    }
    for(const auto& c:profile.calls) {
        int32_t d=0;
        CHECK(delta(c.at,c.target,d));
        CHECK((c.at&0xfffu)<=4091);
        image[c.at]=c.opcode;
        memcpy(image.data()+c.at+1,&d,sizeof(d));
    }
    CHECK(routesMatch(profile,image.data(),image.size()));
    CHECK(!routesMatch(other,image.data(),image.size()));
    CHECK(!routesMatch(profile,image.data(),image.size()-1));
    CHECK(!routesMatch(profile,nullptr,image.size()));
    for(const auto& f:profile.functions) {
        image[f.rva]^=1;
        CHECK(!routesMatch(profile,image.data(),image.size()));
        image[f.rva]^=1;
    }
    for(const auto& c:profile.calls) {
        for(size_t i=0;i<5;++i) {
            image[c.at+i]^=1;
            CHECK(!routesMatch(profile,image.data(),image.size()));
            image[c.at+i]^=1;
        }
    }
    CHECK(routesMatch(profile,image.data(),image.size()));
    std::printf("PASS  GravNav %s | %zu routes | unknown or modified builds rejected\n",profile.version,callCount);
}
void placement(const Profile& profile) {
    namespace gn=grav;
    constexpr uintptr_t module=0x180000000ull;
    uintptr_t dest[gn::Count]{},local[gn::Count]{};
    int32_t disp[gn::callCount]{};
    gn::Relay slots[gn::Count]{};
    for(size_t i=0;i<gn::Count;++i) dest[i]=module+0x500000+i*16;
    CHECK(gn::plan(profile,module,dest,disp));
    for(size_t i=0;i<gn::callCount;++i) {
        const auto& c=profile.calls[i];
        CHECK(module+c.at+5+disp[i]==dest[c.route]);
    }
    for(size_t i=0;i<gn::Count;++i) {
        dest[i]=0x7ffa41300000ull+i*32;
        slots[i].bind(dest[i]);
        CHECK(memcmp(slots[i].jump,"\xff\x25\0\0\0\0",6)==0);
    }
    CHECK(!gn::plan(profile,module,dest,disp));
    for(uintptr_t page:{module+0x70000000ull,module-0x70000000ull}) {
        for(size_t i=0;i<gn::Count;++i) local[i]=page+i*sizeof(gn::Relay);
        CHECK(gn::plan(profile,module,local,disp));
        for(size_t i=0;i<gn::callCount;++i) {
            const auto& c=profile.calls[i];
            const auto entry=module+c.at+5+disp[i];
            CHECK(entry==local[c.route]);
            uintptr_t end=0;
            memcpy(&end,slots[(entry-page)/sizeof(gn::Relay)].destination,8);
            CHECK(end==dest[c.route]);
        }
    }
}

void edgeAndSites(const Profile& profile)
{
    CHECK(validTicket(1000, 1000, true));
    CHECK(validTicket(1000, 1100, true));
    CHECK(!validTicket(1000, 1101, true));
    CHECK(!validTicket(0, 1, true));
    CHECK(!validTicket(1000, 999, true));
    CHECK(!validTicket(1000, 1000, false));
    namespace gn = grav;
    unsigned counts[gn::Count]{};
    for (const auto& c : profile.calls) {
        CHECK(c.route < gn::Count && c.at + 5 < profile.imageSize && c.target < profile.imageSize);
        ++counts[c.route];
        const uint32_t target[] = {profile.drawText, profile.drawText, profile.drawText, profile.favLabel, profile.frameInput, profile.takeHold, profile.readDown, profile.readCount, profile.setMask};
        CHECK(c.target == target[c.route]);
        bool known = false;
        for (const auto& f : profile.functions) if (c.target == f.rva && f.start) known = true;
        CHECK(known);
        for (const auto& other : profile.calls) {
            if (&c != &other) CHECK(c.at + 5 <= other.at || other.at + 5 <= c.at);
        }
        int32_t displacement = 0;
        CHECK(gn::delta(c.at, c.target, displacement));
        uint8_t bytes[5]{c.opcode};
        CHECK(c.opcode==(c.at==(profile.versionValue==0x02010000 ? 0xDA9CDu : 0xDA10Du) ? 0xE9 : 0xE8));
        memcpy(bytes + 1, &displacement, sizeof(displacement));
        CHECK(gn::expected(bytes, c));
        bytes[0] ^= 1;
        CHECK(!gn::expected(bytes, c));
        bytes[0] = c.opcode;
        bytes[1] ^= 1;
        CHECK(!gn::expected(bytes, c));
    }
    CHECK(counts[gn::Key] == 2 && counts[gn::Card] == 2 && counts[gn::Sentence] == 4);
    CHECK(counts[gn::FavoriteName] == 1 && counts[gn::StartFrame] == 1 && counts[gn::PadHold] == 1);
    CHECK(counts[gn::PadDown]==13 && counts[gn::Presses]==25 && counts[gn::Capture]==3);
    int32_t d = 0;
    constexpr uintptr_t start = 0x100000000ULL;
    CHECK(gn::delta(start, start + 5, d) && d == 0);
    CHECK(gn::delta(start, start + 5 + 0x7fffffff, d) && d == INT32_MAX);
    CHECK(gn::delta(start, start + 5 - 0x80000000ULL, d) && d == INT32_MIN);
    CHECK(!gn::delta(start, start + 5 + 0x80000000ULL, d));
    CHECK(!gn::delta(start, start + 5 - 0x80000001ULL, d));
}
}

int main()
{
    labels();
    geometry();
    keyFields();
    translatedHints();
    controls();
    for (auto* profile : supported) {
        placement(*profile);
        edgeAndSites(*profile);
        identify(*profile);
    }
    std::printf("PASS  GravNav controls, capture, prompts, localization, Edge timing and near/far placement (%u assertions)\n", checks);
    return 0;
}
