// The flora editor's package, built from the game's own packages: see flora_build.h. Each part follows its Python
// original in tools/flora/ (named in the comments), which is where the build was worked out and tested in the game.
#include "flora_build.h"
#include "tab_icons.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <tuple>

namespace flora {

namespace {

using Bytes = std::vector<uint8_t>;
constexpr double kPi = 3.14159265358979323846;

uint32_t U32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
uint16_t U16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }
float F32(const uint8_t* p) { float v; memcpy(&v, p, 4); return v; }
uint32_t BE32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
void Put32(Bytes& b, size_t at, uint32_t v) { memcpy(&b[at], &v, 4); }
void PutF(Bytes& b, size_t at, float v) { memcpy(&b[at], &v, 4); }
void Add32(Bytes& b, uint32_t v) { b.insert(b.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 4); }
void Add16(Bytes& b, uint16_t v) { b.insert(b.end(), reinterpret_cast<uint8_t*>(&v), reinterpret_cast<uint8_t*>(&v) + 2); }
void AddF(Bytes& b, float v) { Add32(b, [&] { uint32_t u; memcpy(&u, &v, 4); return u; }()); }
void AddBE32(Bytes& b, uint32_t v) { for (int s = 24; s >= 0; s -= 8) b.push_back(uint8_t(v >> s)); }
void Append(Bytes& b, const uint8_t* p, size_t n) { b.insert(b.end(), p, p + n); }

struct Fail {
    std::string why;
};
[[noreturn]] void Throw(const std::string& why) { throw Fail{why}; }

// ---- packages (tools/rig/dbpf.py) -------------------------------------------------------------------------------

struct Entry {
    uint32_t type, group, inst, off, size, mem;
    bool comp;
};

Bytes RefPack(const Bytes& d)
{
    size_t o = 2;
    uint8_t flags = d.at(0);
    if (flags & 1)
        o += (flags & 0x80) ? 4 : 3;
    int n = (flags & 0x80) ? 4 : 3;
    size_t size = 0;
    for (int k = 0; k < n; ++k)
        size = size << 8 | d.at(o + k);
    o += n;
    Bytes out;
    out.reserve(size);
    for (;;) {
        uint8_t b0 = d.at(o);
        size_t lit, cnt, dist;
        if (b0 < 0x80) {
            uint8_t b1 = d.at(o + 1);
            o += 2;
            lit = b0 & 3, cnt = ((b0 >> 2) & 7) + 3, dist = ((b0 & 0x60) << 3) + b1 + 1;
        } else if (b0 < 0xc0) {
            uint8_t b1 = d.at(o + 1), b2 = d.at(o + 2);
            o += 3;
            lit = b1 >> 6, cnt = (b0 & 0x3f) + 4, dist = ((b1 & 0x3f) << 8) + b2 + 1;
        } else if (b0 < 0xe0) {
            uint8_t b1 = d.at(o + 1), b2 = d.at(o + 2), b3 = d.at(o + 3);
            o += 4;
            lit = b0 & 3, cnt = ((b0 & 0x0c) << 6) + b3 + 5, dist = ((b0 & 0x10) << 12) + (b1 << 8) + b2 + 1;
        } else if (b0 < 0xfc) {
            o += 1;
            lit = ((b0 & 0x1f) << 2) + 4, cnt = 0, dist = 0;
        } else {
            o += 1;
            lit = b0 & 3;
            if (o + lit > d.size())
                Throw("a compressed resource ends early");
            Append(out, &d[o], lit);
            break;
        }
        if (o + lit > d.size())
            Throw("a compressed resource ends early");
        Append(out, &d[o], lit);
        o += lit;
        if (dist > out.size())
            Throw("a compressed resource points before its start");
        for (size_t k = 0; k < cnt; ++k)
            out.push_back(out[out.size() - dist]);
    }
    if (out.size() != size)
        Throw("a compressed resource has the wrong size");
    return out;
}

struct Package {
    std::string name;
    FILE* f = nullptr;
    std::vector<Entry> index;
    ~Package() { if (f) fclose(f); }

    Bytes Raw(uint32_t off, uint32_t size)
    {
        Bytes d(size);
        if (fseek(f, long(off), SEEK_SET) != 0 || (size && fread(d.data(), 1, size, f) != size))
            Throw(name + " couldn't be read");
        return d;
    }
    Bytes Read(const Entry& e) { Bytes d = Raw(e.off, e.size); return e.comp ? RefPack(d) : d; }

    void ReadIndex()
    {
        Bytes h = Raw(0, 96);
        if (memcmp(h.data(), "DBPF", 4) != 0)
            Throw(name + " isn't a package");
        uint32_t count = U32(&h[0x24]), isize = U32(&h[0x2c]), ioff = U32(&h[0x40]);
        Bytes d = Raw(ioff, isize);
        uint32_t flags = U32(&d[0]);
        size_t o = 4;
        uint32_t konst[4] = {};
        for (int bit = 0; bit < 4; ++bit)
            if (flags & (1u << bit))
                konst[bit] = U32(&d[o]), o += 4;
        index.reserve(count);
        for (uint32_t k = 0; k < count; ++k) {
            uint32_t v[3];
            for (int bit = 0; bit < 3; ++bit)
                if (flags & (1u << bit))
                    v[bit] = konst[bit];
                else {
                    if (o + 4 > d.size())
                        Throw(name + "'s index ends early");
                    v[bit] = U32(&d[o]), o += 4;
                }
            if (o + 20 > d.size())
                Throw(name + "'s index ends early");
            Entry e{v[0], v[1], U32(&d[o]), U32(&d[o + 4]), U32(&d[o + 8]) & 0x7fffffff, U32(&d[o + 12]),
                    U16(&d[o + 16]) == 0xffff};
            o += 20;
            index.push_back(e);
        }
    }
};

using Key = std::tuple<uint32_t, uint32_t, uint32_t>;  // type, group, instance

const char* const kOrder[] = {"PatchData.package", "Spore_Game.package", "Spore_Graphics.package", "Spore_Content.package"};
const char* const kAdventures = "Spore_EP1_Data.package";  // Galactic Adventures'; only its Sporepedia lists are used

// The game's packages, highest first (tools/flora/data.py's Game).
struct Game {
    std::vector<std::unique_ptr<Package>> packages;
    std::map<Key, std::pair<Package*, const Entry*>> keys;
    std::unique_ptr<Package> adventures;  // null without Galactic Adventures

    Bytes Get(uint32_t t, uint32_t g, uint32_t i)
    {
        auto it = keys.find(Key{t, g, i});
        return it == keys.end() ? Bytes() : it->second.first->Read(*it->second.second);
    }
    Bytes Need(uint32_t t, uint32_t g, uint32_t i)
    {
        Bytes b = Get(t, g, i);
        if (b.empty()) {
            char s[96];
            snprintf(s, sizeof s, "the game has no %08x!%08x.%08x", g, i, t);
            Throw(s);
        }
        return b;
    }
    // Instances of a type and group, highest package first, each once, in index order.
    std::vector<uint32_t> Each(uint32_t t, uint32_t g, std::initializer_list<const char*> only = {})
    {
        std::vector<uint32_t> out;
        std::set<uint32_t> seen;
        for (auto& p : packages) {
            if (only.size() && std::none_of(only.begin(), only.end(), [&](const char* n) { return p->name == n; }))
                continue;
            for (const Entry& e : p->index)
                if (e.type == t && e.group == g && seen.insert(e.inst).second)
                    out.push_back(e.inst);
        }
        return out;
    }
    Package* Named(const char* n)
    {
        for (auto& p : packages)
            if (p->name == n)
                return p.get();
        return nullptr;
    }
};

Bytes WritePackage(const std::vector<std::pair<Key, Bytes>>& items)
{
    Bytes body, idx;
    Add32(idx, 4), Add32(idx, 0);  // flags 4: every instance's high half is the one constant, 0
    for (auto& [k, d] : items) {
        Add32(idx, std::get<0>(k)), Add32(idx, std::get<1>(k)), Add32(idx, std::get<2>(k));
        Add32(idx, uint32_t(96 + body.size())), Add32(idx, uint32_t(d.size()) | 0x80000000u), Add32(idx, uint32_t(d.size()));
        Add16(idx, 0), Add16(idx, 1);
        Append(body, d.data(), d.size());
    }
    Bytes h(96);
    memcpy(h.data(), "DBPF", 4);
    Put32(h, 4, 2), Put32(h, 0x24, uint32_t(items.size())), Put32(h, 0x2c, uint32_t(idx.size()));
    Put32(h, 0x3c, 3), Put32(h, 0x40, uint32_t(96 + body.size()));
    Bytes out = h;
    Append(out, body.data(), body.size());
    Append(out, idx.data(), idx.size());
    return out;
}

// ---- property lists (tools/flora/prop.py): big-endian ids and types; values as the game writes them ---------------

struct Prop {
    uint32_t id;
    uint16_t type;
    bool array;
    uint32_t count;
    size_t start, end, value;  // the whole entry; its first value
};

std::vector<Prop> ParseProps(const Bytes& b)
{
    static const std::map<int, int> sz = {{1, 1}, {2, 1}, {5, 1}, {6, 1}, {7, 2}, {8, 2}, {9, 4}, {0xa, 4}, {0xb, 8},
                                          {0xc, 8}, {0xd, 4}, {0xe, 8}, {0x20, 12}, {0x30, 8}, {0x31, 12}, {0x32, 12},
                                          {0x33, 16}, {0x34, 16}, {0x38, 56}, {0x39, 24}};
    std::vector<Prop> out;
    if (b.size() < 4)
        Throw("a property list is empty");
    uint32_t n = BE32(&b[0]);
    size_t o = 4;
    auto need = [&](size_t k) { if (o + k > b.size()) Throw("a property list ends early"); };
    for (uint32_t i = 0; i < n; ++i) {
        need(8);
        Prop p{BE32(&b[o]), uint16_t(b[o + 4] << 8 | b[o + 5]), false, 1, o, 0, 0};
        uint16_t fl = uint16_t(b[o + 6] << 8 | b[o + 7]);
        o += 8;
        p.array = (fl & 0x30) != 0;
        if (p.array)
            need(8), p.count = BE32(&b[o]), o += 8;
        p.value = o;
        for (uint32_t k = 0; k < p.count; ++k) {
            if (p.type == 0x12 || p.type == 0x13) {
                need(4);
                uint32_t l = BE32(&b[o]);
                o += 4 + size_t(l) * (p.type == 0x12 ? 1 : 2);
            } else if (p.type == 0x22) {
                o += 8 + 512;
            } else if (p.type == 0x20) {
                o += 12 + (p.array ? 0 : 4);
            } else {
                auto it = sz.find(p.type);
                if (it == sz.end())
                    Throw("a property list has an unknown type");
                o += it->second;
                if (!p.array && (p.type == 0x31 || p.type == 0x32))
                    o += 4;
                if (!p.array && p.type == 0x30)
                    o += 8;
            }
            need(0);
        }
        p.end = o;
        out.push_back(p);
    }
    return out;
}

// A parsed list with lookups as mkpkg.py's dict L (the last entry with an id wins).
struct Props {
    const Bytes* b;
    std::vector<Prop> list;
    explicit Props(const Bytes& bytes) : b(&bytes), list(ParseProps(bytes)) {}
    const Prop* Find(uint32_t id) const
    {
        const Prop* hit = nullptr;
        for (const Prop& p : list)
            if (p.id == id)
                hit = &p;
        return hit;
    }
    bool Has(uint32_t id) const { return Find(id) != nullptr; }
    std::string String(uint32_t id, const std::string& dflt = "?") const
    {
        const Prop* p = Find(id);
        if (!p || (p->type != 0x12 && p->type != 0x13) || !p->count)
            return dflt;
        uint32_t l = BE32(&(*b)[p->value]);
        const uint8_t* c = &(*b)[p->value + 4];
        if (p->type == 0x12)
            return std::string(reinterpret_cast<const char*>(c), l);
        std::string s;  // UTF-16 to UTF-8 (names are in the Basic Multilingual Plane)
        for (uint32_t i = 0; i < l; ++i) {
            unsigned u = c[2 * i] | c[2 * i + 1] << 8;
            if (u < 0x80)
                s += char(u);
            else if (u < 0x800)
                s += char(0xc0 | u >> 6), s += char(0x80 | (u & 0x3f));
            else
                s += char(0xe0 | u >> 12), s += char(0x80 | (u >> 6 & 0x3f)), s += char(0x80 | (u & 0x3f));
        }
        return s;
    }
    // a resource key's (instance, type, group)
    bool KeyOf(uint32_t id, uint32_t& inst, uint32_t& type, uint32_t& group) const
    {
        const Prop* p = Find(id);
        if (!p || p->type != 0x20 || !p->count)
            return false;
        inst = U32(&(*b)[p->value]), type = U32(&(*b)[p->value + 4]), group = U32(&(*b)[p->value + 8]);
        return true;
    }
    bool Vec3(uint32_t id, double v[3]) const
    {
        const Prop* p = Find(id);
        if (!p || p->type != 0x31 || !p->count)
            return false;
        for (int k = 0; k < 3; ++k)
            v[k] = std::round(double(F32(&(*b)[p->value + 4 * k])) * 1000) / 1000;  // prop.py rounds to 3 places
        return true;
    }
};

// prop.entries / prop.build: a list rebuilt from whole entries
using RawEntries = std::vector<std::pair<uint32_t, Bytes>>;
RawEntries Entries(const Bytes& b)
{
    RawEntries out;
    for (const Prop& p : ParseProps(b))
        out.emplace_back(p.id, Bytes(b.begin() + p.start, b.begin() + p.end));
    return out;
}
Bytes BuildProps(const RawEntries& es)
{
    Bytes out;
    AddBE32(out, uint32_t(es.size()));
    for (auto& e : es)
        Append(out, e.second.data(), e.second.size());
    return out;
}

size_t FindBytes(const Bytes& hay, const uint8_t* needle, size_t n, size_t from = 0)
{
    if (hay.size() < n)
        return size_t(-1);
    for (size_t i = from; i + n <= hay.size(); ++i)
        if (memcmp(&hay[i], needle, n) == 0)
            return i;
    return size_t(-1);
}

// mkpkg.setkey: point a key property at another resource
void SetKey(Bytes& b, uint32_t pid, uint32_t inst, uint32_t type, uint32_t group)
{
    uint8_t tag[8] = {uint8_t(pid >> 24), uint8_t(pid >> 16), uint8_t(pid >> 8), uint8_t(pid), 0, 0x20, 0, 0};
    size_t at = FindBytes(b, tag, 8);
    if (at == size_t(-1) || at == 0)
        Throw("a part has no model key");
    Put32(b, at + 8, inst), Put32(b, at + 12, type), Put32(b, at + 16, group);
}

// ---- RenderWare 4 models (tools/rig/rw4.py) ---------------------------------------------------------------------

struct Section {
    uint32_t pos, z, size, align, ti, tc;
    Bytes body;
};

std::vector<Section> Sections(const Bytes& d)
{
    if (d.size() < 0x134)
        Throw("a model is too short");
    uint32_t n = U32(&d[0x20]), table = U32(&d[0x30]), buf = U32(&d[0x44]);
    std::vector<Section> out;
    for (uint32_t i = 0; i < n; ++i) {
        size_t at = table + size_t(i) * 24;
        if (at + 24 > d.size())
            Throw("a model's section table ends early");
        Section s{U32(&d[at]), U32(&d[at + 4]), U32(&d[at + 8]), U32(&d[at + 12]), U32(&d[at + 16]), U32(&d[at + 20]), {}};
        size_t start = s.tc == 0x10030 ? size_t(buf) + s.pos : s.pos;
        if (start + s.size > d.size())
            Throw("a model's section ends early");
        s.body.assign(d.begin() + start, d.begin() + start + s.size);
        out.push_back(std::move(s));
    }
    return out;
}

int FindSection(const std::vector<Section>& S, uint32_t tc)
{
    for (size_t i = 0; i < S.size(); ++i)
        if (S[i].tc == tc)
            return int(i);
    Throw("a model lacks a section it needs");
}

struct Vert {
    double p[3], n[3], t[3], uv[2];
};
using Tri = std::array<uint32_t, 3>;

uint8_t PackDir1(double c)
{
    double v = std::nearbyint(c * 127.5 + 127.5);  // round half to even, as Python's round()
    return uint8_t(std::max(0.0, std::min(255.0, v)));
}

struct Node {
    int parent, axis, lc, li, rc, ri;
    double lmax, rmin;
};

// rw4.kdtree: the picking tree over triangles
void KdTree(const std::vector<Vert>& V, const std::vector<Tri>& tris, std::vector<int>& order, std::vector<Node>& nodes,
            size_t leaf = 8)
{
    // Python's sum() of floats (3.12 and later: compensated, Neumaier), so ties between centres break the same way
    auto sum3 = [](double a, double b, double c) {
        double total = 0, comp = 0;
        for (double x : {a, b, c}) {
            double t = total + x;
            comp += std::fabs(total) >= std::fabs(x) ? (total - t) + x : (x - t) + total;
            total = t;
        }
        return total + comp;
    };
    std::vector<std::array<double, 3>> cen(tris.size());
    for (size_t t = 0; t < tris.size(); ++t)
        for (int k = 0; k < 3; ++k)
            cen[t][k] = sum3(V[tris[t][0]].p[k], V[tris[t][1]].p[k], V[tris[t][2]].p[k]) / 3;
    auto lo_hi = [&](const std::vector<int>& ids, int ax) {
        if (ids.empty())
            return std::pair<double, double>(0.0, 0.0);
        double lo = 1e300, hi = -1e300;
        for (int t : ids)
            for (uint32_t i : tris[t])
                lo = std::min(lo, V[i].p[ax]), hi = std::max(hi, V[i].p[ax]);
        return std::pair<double, double>(lo, hi);
    };
    std::function<int(std::vector<int>, int)> build;
    auto child = [&](const std::vector<int>& ids, int parent) -> std::pair<int, int> {
        if (ids.size() <= leaf) {
            int start = int(order.size());
            order.insert(order.end(), ids.begin(), ids.end());
            return {int(ids.size()), start};
        }
        return {-1, build(ids, parent)};
    };
    build = [&](std::vector<int> ids, int parent) -> int {
        int me = int(nodes.size());
        nodes.push_back({});
        int ax = 0;
        std::vector<int> L, R;
        if (ids.size() <= leaf) {
            L = ids;
        } else {
            double ext[3];
            for (int k = 0; k < 3; ++k) {
                double lo = 1e300, hi = -1e300;
                for (int t : ids)
                    lo = std::min(lo, cen[t][k]), hi = std::max(hi, cen[t][k]);
                ext[k] = hi - lo;
            }
            ax = int(std::max_element(ext, ext + 3) - ext);
            std::stable_sort(ids.begin(), ids.end(), [&](int a, int b) { return cen[a][ax] < cen[b][ax]; });
            size_t h = ids.size() / 2;
            L.assign(ids.begin(), ids.begin() + h), R.assign(ids.begin() + h, ids.end());
        }
        double lmax = !L.empty() ? lo_hi(L, ax).second : lo_hi(ids, ax).first;
        std::pair<int, int> lc = !L.empty() ? child(L, me) : std::pair<int, int>(0, int(order.size()));
        double rmin = !R.empty() ? lo_hi(R, ax).first : lo_hi(ids, ax).second;
        std::pair<int, int> rc = !R.empty() ? child(R, me) : std::pair<int, int>(0, int(order.size()));
        nodes[me] = {parent, ax, lc.first, lc.second, rc.first, rc.second, lmax, rmin};
        return me;
    };
    std::vector<int> all(tris.size());
    for (size_t i = 0; i < all.size(); ++i)
        all[i] = int(i);
    build(all, 0);
}

// rw4.part: a template's model around new geometry (and, when given, another texture)
Bytes Part(const Bytes& tmpl, const std::vector<Vert>& verts, const std::vector<Tri>& tris, const Bytes* texture = nullptr)
{
    std::vector<Section> S = Sections(tmpl);
    if (texture) {
        std::vector<Section> T2 = Sections(*texture);
        const Section& r2 = T2[FindSection(T2, 0x20003)];
        int ir = FindSection(S, 0x20003);
        uint32_t blob = U32(&S[ir].body[28]);
        Bytes body = r2.body;
        Put32(body, 28, blob);
        S[ir].body = body;
        S.at(blob).body = T2.at(U32(&r2.body[28])).body;
    }
    int ivb = FindSection(S, 0x20005), iib = FindSection(S, 0x20007), imesh = FindSection(S, 0x20009),
        ibox = FindSection(S, 0x80005), itree = FindSection(S, 0x80003);
    uint32_t vblob = U32(&S[ivb].body[24]), iblob = U32(&S[iib].body[24]);
    double lo[3], hi[3];
    for (int k = 0; k < 3; ++k) {
        lo[k] = hi[k] = verts.empty() ? 0 : verts[0].p[k];
        for (const Vert& v : verts)
            lo[k] = std::min(lo[k], v.p[k]), hi[k] = std::max(hi[k], v.p[k]);
    }
    Bytes& vb = S.at(vblob).body;
    vb.clear();
    for (const Vert& v : verts) {
        for (double c : v.p) AddF(vb, float(c));
        for (double c : v.n) vb.push_back(PackDir1(c));
        vb.push_back(0);
        for (double c : v.t) vb.push_back(PackDir1(c));
        vb.push_back(0);
        AddF(vb, float(v.uv[0])), AddF(vb, float(-v.uv[1]));
    }
    Bytes& ib = S.at(iblob).body;
    ib.clear();
    for (const Tri& t : tris)
        for (uint32_t i : t)
            Add16(ib, uint16_t(i));
    Put32(S[ivb].body, 12, uint32_t(verts.size()));
    Put32(S[iib].body, 8, uint32_t(3 * tris.size()));
    Put32(S[imesh].body, 12, uint32_t(tris.size())), Put32(S[imesh].body, 24, uint32_t(3 * tris.size()));
    Put32(S[imesh].body, 32, uint32_t(verts.size()));
    for (int k = 0; k < 3; ++k)
        PutF(S[ibox].body, 4 * k, float(lo[k])), PutF(S[ibox].body, 16 + 4 * k, float(hi[k]));
    size_t nt = tris.size(), nv = verts.size();
    std::vector<int> torder;
    std::vector<Node> tnodes;
    if (nt)
        KdTree(verts, tris, torder, tnodes);
    size_t nib = ((nt + 1) / 2 + 15) / 16 * 16;
    size_t tree_len = 0x50 + 16 * nv + 16 * nt + nib + 16 + 32 + 32 * tnodes.size();
    S[itree].body.assign(tree_len, 0);
    // layout: sections in their old order of position, then the table, then the blobs
    std::vector<int> order;
    for (size_t i = 0; i < S.size(); ++i)
        if (S[i].tc != 0x10030)
            order.push_back(int(i));
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return S[a].pos < S[b].pos; });
    uint32_t first = S[order[0]].pos;
    for (int i : order)
        first = std::min(first, S[i].pos);
    Bytes out(tmpl.begin(), tmpl.begin() + first);
    size_t pos = first;
    for (int i : order) {
        size_t a = std::max<uint32_t>(S[i].align, 1);
        pos = (pos + a - 1) / a * a;
        out.resize(pos);
        S[i].pos = uint32_t(pos);
        Append(out, S[i].body.data(), S[i].body.size());
        pos += S[i].body.size();
    }
    size_t table = (pos + 3) / 4 * 4;
    out.resize(table + 24 * S.size());
    size_t buf = out.size(), bpos = 0;
    std::vector<int> blobs;
    for (size_t i = 0; i < S.size(); ++i)
        if (S[i].tc == 0x10030)
            blobs.push_back(int(i));
    std::stable_sort(blobs.begin(), blobs.end(), [&](int a, int b) { return S[a].pos < S[b].pos; });
    for (int i : blobs) {
        size_t a = std::max<uint32_t>(S[i].align, 1);
        bpos = (bpos + a - 1) / a * a;
        out.resize(buf + bpos);
        S[i].pos = uint32_t(bpos);
        Append(out, S[i].body.data(), S[i].body.size());
        bpos += S[i].body.size();
    }
    for (size_t i = 0; i < S.size(); ++i) {
        S[i].size = uint32_t(S[i].body.size());
        uint32_t row[6] = {S[i].pos, S[i].z, S[i].size, S[i].align, S[i].ti, S[i].tc};
        memcpy(&out[table + i * 24], row, 24);
    }
    Put32(out, 0x30, uint32_t(table)), Put32(out, 0x44, uint32_t(buf)), Put32(out, 0x4c, uint32_t(out.size() - buf));
    Put32(out, 0x12c, uint32_t(buf)), Put32(out, 0x130, uint32_t(buf));
    // the picking tree, now that it has a place
    size_t t0 = S[itree].pos;
    Bytes t(tree_len, 0);
    Bytes box;
    for (int k = 0; k < 3; ++k) AddF(box, float(lo[k]));
    Add32(box, 0);
    for (int k = 0; k < 3; ++k) AddF(box, float(hi[k]));
    Add32(box, 0);
    size_t vp = t0 + 0x50, tp = vp + 16 * nv, np_ = tp + 16 * nt, nodes = np_ + nib;
    memcpy(&t[0], box.data(), 32);
    uint32_t head[9] = {0x00d59208, tnodes.empty() ? 2u : 0xau, uint32_t(nt), 0, uint32_t(nv), uint32_t(tp), uint32_t(vp),
                        uint32_t(nodes), uint32_t(np_)};
    memcpy(&t[32], head, 36);
    size_t o = 0x50;
    for (const Vert& v : verts) {
        for (int k = 0; k < 3; ++k) PutF(t, o + 4 * k, float(v.p[k]));
        o += 16;
    }
    for (int k : torder) {
        for (int j = 0; j < 3; ++j) Put32(t, o + 4 * j, tris[k][j]);
        o += 16;
    }
    std::fill(t.begin() + o, t.begin() + o + (nodes - np_), 0xff);
    o = nodes - t0;
    Put32(t, o, tnodes.empty() ? 0 : uint32_t(t0 + 48)), Put32(t, o + 4, uint32_t(tnodes.size())), Put32(t, o + 8, uint32_t(nt));
    memcpy(&t[o + 16], box.data(), 32);
    for (size_t k = 0; k < tnodes.size(); ++k) {
        const Node& n = tnodes[k];
        int32_t w[6] = {n.parent, n.axis, n.lc, n.li, n.rc, n.ri};
        memcpy(&t[o + 48 + 32 * k], w, 24);
        PutF(t, o + 48 + 32 * k + 24, float(n.lmax)), PutF(t, o + 48 + 32 * k + 28, float(n.rmin));
    }
    memcpy(&out[t0], t.data(), tree_len);
    return out;
}

// ---- textures (tools/flora/tex.py, cutout.py, shade.py) -----------------------------------------------------------

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // 4 a pixel
};

void Rgb565(uint16_t c, int out[3])
{
    int r = c >> 11 & 31, g = c >> 5 & 63, b = c & 31;
    out[0] = r << 3 | r >> 2, out[1] = g << 2 | g >> 4, out[2] = b << 3 | b >> 2;
}

void AlphaBlock(const uint8_t* b, uint8_t out[16])  // cutout.dxt5_alpha's palette
{
    int a0 = b[0], a1 = b[1], al[8] = {a0, a1};
    if (a0 > a1)
        for (int i = 1; i <= 6; ++i) al[i + 1] = ((7 - i) * a0 + i * a1) / 7;
    else {
        for (int i = 1; i <= 4; ++i) al[i + 1] = ((5 - i) * a0 + i * a1) / 5;
        al[6] = 0, al[7] = 255;
    }
    uint64_t bits = 0;
    for (int k = 0; k < 6; ++k) bits |= uint64_t(b[2 + k]) << (8 * k);
    for (int i = 0; i < 16; ++i) out[i] = uint8_t(al[bits >> (3 * i) & 7]);
}

// A texture model's top raster as RGBA (DXT1/3/5 or A8R8G8B8, as tex.image)
Image Decode(const Bytes& model)
{
    std::vector<Section> S = Sections(model);
    const Bytes& r = S[FindSection(S, 0x20003)].body;
    Image im;
    im.w = U16(&r[12]), im.h = U16(&r[14]);
    const Bytes& data = S.at(U32(&r[28])).body;
    im.rgba.assign(size_t(im.w) * im.h * 4, 255);
    std::string fmt(reinterpret_cast<const char*>(r.data()), 4);
    if (fmt == "DXT1" || fmt == "DXT3" || fmt == "DXT5") {
        size_t bs = fmt == "DXT1" ? 8 : 16, o = 0;
        for (int by = 0; by < im.h; by += 4)
            for (int bx = 0; bx < im.w; bx += 4) {
                if (o + bs > data.size())
                    Throw("a texture ends early");
                const uint8_t* b = &data[o];
                const uint8_t* c = b + (bs - 8);
                uint8_t alpha[16];
                for (int i = 0; i < 16; ++i) alpha[i] = 255;
                if (fmt == "DXT5")
                    AlphaBlock(b, alpha);
                else if (fmt == "DXT3")
                    for (int i = 0; i < 16; ++i) alpha[i] = uint8_t((b[i / 2] >> (4 * (i & 1)) & 15) * 17);
                uint16_t c0 = U16(c), c1 = U16(c + 2);
                int p[4][4];
                Rgb565(c0, p[0]), Rgb565(c1, p[1]);
                bool four = c0 > c1 || fmt != "DXT1";
                for (int k = 0; k < 3; ++k) {
                    p[2][k] = four ? (2 * p[0][k] + p[1][k]) / 3 : (p[0][k] + p[1][k]) / 2;
                    p[3][k] = four ? (p[0][k] + 2 * p[1][k]) / 3 : 0;
                }
                uint32_t bits = U32(c + 4);
                for (int i = 0; i < 16; ++i) {
                    int x = bx + i % 4, y = by + i / 4;
                    if (x >= im.w || y >= im.h)
                        continue;
                    int sel = bits >> (2 * i) & 3;
                    uint8_t* px = &im.rgba[(size_t(y) * im.w + x) * 4];
                    for (int k = 0; k < 3; ++k) px[k] = uint8_t(p[sel][k]);
                    px[3] = (fmt == "DXT1" && !four && sel == 3) ? 0 : alpha[i];
                }
                o += bs;
            }
    } else {
        if (data.size() < size_t(im.w) * im.h * 4)
            Throw("a texture ends early");
        for (size_t i = 0; i < size_t(im.w) * im.h; ++i)  // BGRA
            im.rgba[4 * i] = data[4 * i + 2], im.rgba[4 * i + 1] = data[4 * i + 1], im.rgba[4 * i + 2] = data[4 * i],
            im.rgba[4 * i + 3] = data[4 * i + 3];
    }
    return im;
}

struct Mask {
    int w = 0, h = 0;
    std::vector<uint8_t> a;
};

// cutout.mask_of: a DXT5 texture's alpha, when it cuts a shape out (between 5% and 95% clear)
bool MaskOf(const Bytes& tex, Mask& m)
{
    std::vector<Section> S = Sections(tex);
    const Bytes& r = S[FindSection(S, 0x20003)].body;
    if (memcmp(r.data(), "DXT5", 4) != 0)
        return false;
    m.w = U16(&r[12]), m.h = U16(&r[14]);
    const Bytes& b = S.at(U32(&r[28])).body;
    m.a.assign(size_t(m.w) * m.h, 0);
    size_t o = 0, clear = 0;
    for (int by = 0; by < m.h; by += 4)
        for (int bx = 0; bx < m.w; bx += 4) {
            if (o + 16 > b.size())
                Throw("a texture ends early");
            uint8_t al[16];
            AlphaBlock(&b[o], al);
            for (int i = 0; i < 16; ++i)
                if (by + i / 4 < m.h && bx + i % 4 < m.w)
                    m.a[size_t(by + i / 4) * m.w + bx + i % 4] = al[i];
            o += 16;
        }
    for (uint8_t v : m.a) clear += v < 128;
    double f = double(clear) / m.a.size();
    return f > 0.05 && f < 0.95;
}

// cutout.cut: a flat part's triangles subdivided on a grid, keeping the cells inside the mask
void Cut(std::vector<Vert>& verts, std::vector<Tri>& tris, const Mask& mask, int n = 40)
{
    std::vector<Vert> ov;
    std::vector<Tri> ot;
    auto inside = [&](double u, double v) {
        int x = std::min(mask.w - 1, std::max(0, int(u * mask.w))), y = std::min(mask.h - 1, std::max(0, int(v * mask.h)));
        return mask.a[size_t(y) * mask.w + x] >= 128;
    };
    for (const Tri& tr : tris) {
        const Vert &A = verts[tr[0]], &B = verts[tr[1]], &C = verts[tr[2]];
        std::map<std::pair<int, int>, uint32_t> idx;
        auto vert = [&](int i, int j) {
            auto it = idx.find({i, j});
            if (it != idx.end())
                return it->second;
            double l1 = double(i) / n, l2 = double(j) / n, l0 = 1 - l1 - l2;
            Vert v;
            double len = 0;
            for (int k = 0; k < 3; ++k) {
                v.p[k] = l0 * A.p[k] + l1 * B.p[k] + l2 * C.p[k];
                v.n[k] = l0 * A.n[k] + l1 * B.n[k] + l2 * C.n[k];
                v.t[k] = l0 * A.t[k] + l1 * B.t[k] + l2 * C.t[k];
            }
            for (int k = 0; k < 2; ++k) v.uv[k] = l0 * A.uv[k] + l1 * B.uv[k] + l2 * C.uv[k];
            len = std::sqrt(v.n[0] * v.n[0] + v.n[1] * v.n[1] + v.n[2] * v.n[2]);
            for (double& c : v.n) c = c / std::max(len, 1e-6);
            uint32_t id = uint32_t(ov.size());
            ov.push_back(v);
            idx[{i, j}] = id;
            return id;
        };
        auto keep = [&](const int c[3][2]) {
            double uv[2] = {0, 0};
            for (int k = 0; k < 2; ++k) {
                for (int q = 0; q < 3; ++q) {
                    double i = c[q][0], j = c[q][1];
                    uv[k] += (1 - i / n - j / n) * A.uv[k] + (i / n) * B.uv[k] + (j / n) * C.uv[k];
                }
                uv[k] /= 3;
            }
            return inside(uv[0], uv[1]);
        };
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n - i; ++j) {
                const int t1[3][2] = {{i, j}, {i + 1, j}, {i, j + 1}};
                if (keep(t1)) {
                    Tri t;
                    for (int q = 0; q < 3; ++q) t[q] = vert(t1[q][0], t1[q][1]);
                    ot.push_back(t);
                }
                if (i + j < n - 1) {
                    const int t2[3][2] = {{i + 1, j}, {i + 1, j + 1}, {i, j + 1}};
                    if (keep(t2)) {
                        Tri t;
                        for (int q = 0; q < 3; ++q) t[q] = vert(t2[q][0], t2[q][1]);
                        ot.push_back(t);
                    }
                }
            }
    }
    verts.swap(ov), tris.swap(ot);
}

// One channel, resampled with a Lanczos-3 filter (as shade.py's PIL resize)
std::vector<double> Resample1(const std::vector<double>& src, int sw, int sh, int dw, int dh)
{
    auto pass = [](const std::vector<double>& in, int w, int h, int nw, bool horizontal) {
        int len = horizontal ? w : h, nlen = nw;
        int nw2 = horizontal ? nw : w, nh2 = horizontal ? h : nw;
        std::vector<double> out(size_t(nw2) * nh2);
        double scale = double(len) / nlen, fs = std::max(scale, 1.0), support = 3 * fs;
        auto lanczos = [](double x) {
            if (x == 0) return 1.0;
            if (x <= -3 || x >= 3) return 0.0;
            double px = kPi * x;
            return 3 * std::sin(px) * std::sin(px / 3) / (px * px);
        };
        for (int o = 0; o < nlen; ++o) {
            double c = (o + 0.5) * scale;
            int lo = std::max(0, int(c - support + 0.5)), hi = std::min(len, int(c + support + 0.5));
            std::vector<double> wts;
            double sum = 0;
            for (int i = lo; i < hi; ++i) wts.push_back(lanczos((i - c + 0.5) / fs)), sum += wts.back();
            int other = horizontal ? h : nw2;
            for (int q = 0; q < other; ++q) {
                double acc = 0;
                for (int i = lo; i < hi; ++i)
                    acc += wts[i - lo] * (horizontal ? in[size_t(q) * w + i] : in[size_t(i) * w + q]);
                acc = sum ? acc / sum : 0;
                acc = std::min(255.0, std::max(0.0, std::round(acc)));
                if (horizontal)
                    out[size_t(q) * nw2 + o] = acc;
                else
                    out[size_t(o) * nw2 + q] = acc;
            }
        }
        return out;
    };
    std::vector<double> a = pass(src, sw, sh, dw, true);
    return pass(a, dw, sh, dh, false);
}

// shade.texture: gray shading from the part's paint-region map, in the A8R8G8B8 container of its 0x02424656
bool Shade(const Bytes& container, const Bytes& regions_model, Bytes& out)
{
    std::vector<Section> S = Sections(container);
    const Bytes& b = S[FindSection(S, 0x20003)].body;
    if (U32(&b[0]) != 0x15)
        return false;
    int w = U16(&b[12]), h = U16(&b[14]), mips = b[17];
    Image reg = Decode(regions_model);
    size_t np = size_t(reg.w) * reg.h;
    std::vector<double> v(np);
    double lo = 1e300, hi = -1e300;
    for (size_t i = 0; i < np; ++i) {
        v[i] = std::max({reg.rgba[4 * i], reg.rgba[4 * i + 1], reg.rgba[4 * i + 2]}) / 255.0;
        lo = std::min(lo, v[i]), hi = std::max(hi, v[i]);
    }
    for (double& x : v) x = (x - lo) / std::max(hi - lo, 1e-6);
    // a Gaussian blur, sigma 3, of the map as 8-bit gray
    std::vector<double> g8(np), tmp(np), blur(np);
    for (size_t i = 0; i < np; ++i) g8[i] = std::floor(v[i] * 255);
    const int R = 9;
    double k[2 * R + 1], ks = 0;
    for (int i = -R; i <= R; ++i) ks += k[i + R] = std::exp(-i * i / 18.0);
    for (double& x : k) x /= ks;
    for (int y = 0; y < reg.h; ++y)
        for (int x = 0; x < reg.w; ++x) {
            double acc = 0;
            for (int i = -R; i <= R; ++i) acc += k[i + R] * g8[size_t(y) * reg.w + std::min(reg.w - 1, std::max(0, x + i))];
            tmp[size_t(y) * reg.w + x] = acc;
        }
    for (int y = 0; y < reg.h; ++y)
        for (int x = 0; x < reg.w; ++x) {
            double acc = 0;
            for (int i = -R; i <= R; ++i) acc += k[i + R] * tmp[size_t(std::min(reg.h - 1, std::max(0, y + i))) * reg.w + x];
            blur[size_t(y) * reg.w + x] = std::round(acc) / 255;
        }
    std::vector<double> g(np);
    for (size_t i = 0; i < np; ++i)
        g[i] = std::floor(std::min(255.0, std::max(0.0, (0.16 + 0.16 * blur[i] + 0.12 * (v[i] - blur[i])) * 255)));
    std::vector<double> full = Resample1(g, reg.w, reg.h, w, h);
    Bytes data;
    for (int m = 0; m < mips; ++m) {
        int mw = std::max(1, w >> m), mh = std::max(1, h >> m);
        std::vector<double> px = Resample1(full, w, h, mw, mh);
        for (double p : px)
            for (int c = 0; c < 4; ++c) data.push_back(uint8_t(p));  // B, G, R, A all the same gray
    }
    uint32_t bi = U32(&b[28]);
    if (data.size() != S.at(bi).size)
        return false;
    out = container;
    size_t start = U32(&container[0x44]) + S[bi].pos;
    std::copy(data.begin(), data.end(), out.begin() + start);
    return true;
}

// ---- the parts cut from Maxis's baked plants (tools/flora/extract.py; tools/rig/runtime.py, parts.py, gmdl.py) --------

Bytes Rle(const Bytes& d, size_t& o, size_t size)
{
    Bytes out;
    uint8_t fill = 0;
    const uint8_t* buf = nullptr;
    size_t n = 0, i = 0;
    while (out.size() < size) {
        if (i >= n) {
            if (o + 2 > d.size())
                Throw("a creation's data ends early");
            n = U16(&d[o]), o += 2;
            if (o + n > d.size())
                Throw("a creation's data ends early");
            buf = &d[o], o += n, i = 0;
        }
        uint8_t b = buf[i];
        if (b == 0xfe) {
            uint8_t c = buf[++i];
            if (c)
                out.insert(out.end(), c, fill);
            else
                out.push_back(0xfe), fill = 0xfe;
        } else
            out.push_back(b), fill = b;
        ++i;
    }
    return out;
}

struct Block {
    int type;
    double rot[9], tr[3];
};

std::vector<Block> Runtime(const Bytes& d)
{
    if (d.size() < 24 || U32(&d[0]) != 0xabb455b7)
        Throw("a plant's runtime data has the wrong magic");
    uint32_t version = U32(&d[4]);
    size_t o = 8;
    uint32_t ne = U32(&d[o]);
    o += version >= 10 ? 16 : 12;
    Rle(d, o, 0x80);
    std::vector<Block> out;
    for (uint32_t i = 0; i < ne; ++i) {
        size_t r = o + size_t(i) * 0x8c;
        if (r + 0x8c > d.size())
            Throw("a plant's runtime data ends early");
        Block b;
        b.type = d[r + 0xb];
        for (int k = 0; k < 9; ++k) b.rot[k] = F32(&d[r + 0x30 + 4 * k]);
        for (int k = 0; k < 3; ++k) b.tr[k] = F32(&d[r + 0x54 + 4 * k]);
        out.push_back(b);
    }
    return out;
}

struct PartRec {
    uint32_t group, inst;
    double scale, pos[3];
};

std::vector<PartRec> PartList(const Bytes& d)
{
    if (d.size() < 16 || U32(&d[0]) != 0x48657ed3 || U32(&d[4]) != 5)
        Throw("a plant's part list has the wrong magic");
    uint32_t n = U32(&d[8]);
    size_t o = 16;
    Rle(d, o, 0x80);
    Bytes body = Rle(d, o, size_t(n) * 0x1d8);
    std::vector<PartRec> out;
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* p = &body[size_t(i) * 0x1d8];
        PartRec r{U32(p), U32(p + 4), F32(p + 0x10), {F32(p + 0x14), F32(p + 0x18), F32(p + 0x1c)}};
        out.push_back(r);
    }
    return out;
}

struct Gmdl {
    std::vector<std::vector<uint32_t>> ibs;
    struct VB {
        std::vector<std::array<int, 4>> fmt;  // offset, type, usage, usage index
        uint32_t count, stride;
        const uint8_t* data;
    };
    std::vector<VB> vbs;
    std::vector<std::pair<uint32_t, uint32_t>> meshes;
};

Gmdl ParseGmdl(const Bytes& d)
{
    Gmdl g;
    size_t o = 0;
    auto need = [&](size_t k) { if (o + k > d.size()) Throw("a baked model ends early"); };
    auto u = [&] { need(4); uint32_t v = U32(&d[o]); o += 4; return v; };
    u();
    need(4);
    uint32_t refs = BE32(&d[o]);
    o += 4 + size_t(refs) * 12;
    uint32_t meshes = u();
    o += 28;
    for (uint32_t n = u(); n; --n) {
        uint32_t prim = u(), cnt = u(), bits = u(), by = u();
        (void)prim;
        need(by);
        std::vector<uint32_t> ib(cnt);
        for (uint32_t k = 0; k < cnt; ++k) ib[k] = bits == 16 ? U16(&d[o + 2 * k]) : U32(&d[o + 4 * k]);
        g.ibs.push_back(std::move(ib));
        o += by;
    }
    std::vector<std::vector<std::array<int, 4>>> fmts;
    for (uint32_t n = u(); n; --n) {
        std::vector<std::array<int, 4>> f;
        for (uint32_t m = u(); m; --m) {
            need(12);
            f.push_back({U16(&d[o + 2]), d[o + 4], d[o + 6], d[o + 7]});
            o += 12;
        }
        fmts.push_back(f);
    }
    for (uint32_t n = u(); n; --n) {
        uint32_t fm = u(), cnt = u(), by = u();
        need(by);
        if (fm >= fmts.size() || !cnt)
            Throw("a baked model's vertex buffer is malformed");
        g.vbs.push_back({fmts[fm], cnt, by / cnt, &d[o]});
        o += by;
    }
    for (uint32_t n = 0; n < meshes; ++n) {
        uint32_t a = u(), b = u();
        g.meshes.emplace_back(a, b);
    }
    return g;
}

struct Geom {
    std::vector<Vert> verts;
    std::vector<Tri> tris;
};

// extract.py: for each flora part, the copy with the most triangles among the baked plants
void Extract(Game& game, std::map<uint32_t, Geom>& best, std::vector<uint32_t>& order, const LogFn& log)
{
    Package* content = game.Named("Spore_Content.package");
    std::map<std::pair<uint32_t, uint32_t>, const Entry*> res;  // (instance, type)
    for (const Entry& e : content->index) {
        if ((e.group == 0x40666200 && (e.type == 0x1a99b06b || e.type == 0x0f43029a)) ||
            (e.group == 0x40667100 && e.type == 0x00e6bce5))
            res[{e.inst, e.type}] = &e;
        if (e.group == 0x406b6200 && (e.type == 0x1a99b06b || e.type == 0x0f43029a || e.type == 0x00e6bce5))
            res.emplace(std::make_pair(e.inst, e.type), &e);
    }
    std::set<uint32_t> plants;
    for (auto& [k, e] : res)
        if (k.second == 0x1a99b06b && res.count({k.first, 0x0f43029a}) && res.count({k.first, 0x00e6bce5}))
            plants.insert(k.first);
    int skipped = 0;
    for (uint32_t inst : plants) {
        std::vector<PartRec> P;
        std::vector<Block> bl;
        Bytes gm;
        Gmdl g;
        try {
            P = PartList(content->Read(*res[{inst, 0x1a99b06b}]));
            bl = Runtime(content->Read(*res[{inst, 0x0f43029a}]));
            gm = content->Read(*res[{inst, 0x00e6bce5}]);
            g = ParseGmdl(gm);
        } catch (...) {
            ++skipped;
            continue;
        }
        for (auto [ib, vbi] : g.meshes) {
            if (vbi >= g.vbs.size() || ib >= g.ibs.size())
                continue;
            const Gmdl::VB& vb = g.vbs[vbi];
            std::map<int, int> el;
            for (auto& f : vb.fmt)
                if (f[3] == 0)
                    el[f[2]] = f[0];
            if (!el.count(2))
                continue;
            uint32_t cnt = vb.count;
            auto row = [&](uint32_t i) { return vb.data + size_t(i) * vb.stride; };
            auto unpack = [](uint8_t b) { return (double(b) - 127.5) / 127.5; };
            std::vector<int> dom(cnt);
            for (uint32_t i = 0; i < cnt; ++i) {
                const uint8_t* bw = row(i) + el[1];
                const uint8_t* bi = row(i) + el[2];
                int m = 0;
                for (int k = 1; k < 4; ++k)
                    if (bw[k] > bw[m]) m = k;
                dom[i] = bi[m] / 3;
            }
            const std::vector<uint32_t>& idxs = g.ibs[ib];
            size_t ntri = idxs.size() / 3;
            for (size_t k = 0; k < bl.size(); ++k) {
                const Block& b = bl[k];
                if (b.type != 2)
                    continue;  // rigid blocks only (limbs are skinned by the editor)
                size_t j = 0;
                double bestd = 1e300;
                for (size_t q = 0; q < P.size(); ++q) {
                    double s = 0;
                    for (int c = 0; c < 3; ++c) s += (P[q].pos[c] - b.tr[c]) * (P[q].pos[c] - b.tr[c]);
                    if (s < bestd) bestd = s, j = q;
                }
                if (P.empty() || bestd > 1e-4)
                    continue;
                uint32_t group = P[j].group, part = P[j].inst;
                double scale = P[j].scale ? P[j].scale : 1.0;
                if (group != 0x40666000)
                    continue;
                std::vector<int> remap(cnt, -1);
                std::vector<uint32_t> idx;
                for (uint32_t i = 0; i < cnt; ++i)
                    if (dom[i] == int(k)) remap[i] = int(idx.size()), idx.push_back(i);
                std::vector<Tri> T;
                for (size_t t = 0; t < ntri; ++t) {
                    uint32_t a = idxs[3 * t], c1 = idxs[3 * t + 1], c2 = idxs[3 * t + 2];
                    if (a >= cnt || c1 >= cnt || c2 >= cnt)
                        continue;
                    if (remap[a] >= 0 && remap[c1] >= 0 && remap[c2] >= 0)
                        T.push_back({uint32_t(remap[a]), uint32_t(remap[c1]), uint32_t(remap[c2])});
                }
                if (T.empty())
                    continue;
                auto it = best.find(part);
                if (it != best.end() && T.size() <= it->second.tris.size())
                    continue;
                Geom gm2;
                double umin[2] = {1e300, 1e300}, umax[2] = {-1e300, -1e300};
                std::vector<std::array<double, 2>> uvs(idx.size());
                for (size_t q = 0; q < idx.size(); ++q) {
                    const uint8_t* r = row(idx[q]);
                    for (int c = 0; c < 2; ++c) {
                        uvs[q][c] = F32(r + el[5] + 4 * c);
                        umin[c] = std::min(umin[c], uvs[q][c]), umax[c] = std::max(umax[c], uvs[q][c]);
                    }
                }
                for (size_t q = 0; q < idx.size(); ++q) {
                    const uint8_t* r = row(idx[q]);
                    double p[3], n[3], t[3];
                    for (int c = 0; c < 3; ++c) {
                        p[c] = F32(r + 4 * c) - b.tr[c];
                        n[c] = unpack(r[el[3] + c]);
                        t[c] = el.count(6) ? unpack(r[el[6] + c]) : (c == 0 ? 1.0 : 0.0);
                    }
                    Vert v;
                    for (int i = 0; i < 3; ++i) {  // x @ R.T: row i of R
                        v.p[i] = (p[0] * b.rot[3 * i] + p[1] * b.rot[3 * i + 1] + p[2] * b.rot[3 * i + 2]) / scale;
                        v.n[i] = n[0] * b.rot[3 * i] + n[1] * b.rot[3 * i + 1] + n[2] * b.rot[3 * i + 2];
                        v.t[i] = t[0] * b.rot[3 * i] + t[1] * b.rot[3 * i + 1] + t[2] * b.rot[3 * i + 2];
                    }
                    for (int c = 0; c < 2; ++c) v.uv[c] = (uvs[q][c] - umin[c]) / std::max(umax[c] - umin[c], 1e-6);
                    gm2.verts.push_back(v);
                }
                gm2.tris = T;
                if (it == best.end())
                    order.push_back(part);
                best[part] = std::move(gm2);
            }
        }
    }
    char s[96];
    snprintf(s, sizeof s, "%u baked plants (%d unreadable): %u parts' geometry", unsigned(plants.size()), skipped,
             unsigned(best.size()));
    log(s);
}

// ---- made shapes (tools/flora/gen.py) -------------------------------------------------------------------------

Geom Tube(double length, double r0, double r1, int sides = 12, int rings = 16, double bump = 0, double bulb = 0)
{
    Geom g;
    for (int i = 0; i <= rings; ++i) {
        double s = double(i) / rings, y = -length * s, r = r0 + (r1 - r0) * s;
        r *= 1 + bump * std::sin(s * kPi * 7) + bulb * std::exp(-std::pow((s - 0.15) / 0.08, 2));
        for (int j = 0; j <= sides; ++j) {
            double a = 2 * kPi * j / sides, c = std::cos(a), sn = std::sin(a);
            g.verts.push_back({{r * c, y, r * sn}, {c, 0.0, sn}, {-sn, 0.0, c}, {double(j) / sides, s}});
        }
    }
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < sides; ++j) {
            uint32_t a = i * (sides + 1) + j, b = a + sides + 1;
            g.tris.push_back({a, b, a + 1}), g.tris.push_back({a + 1, b, b + 1});
        }
    for (int e = 0; e < 2; ++e) {  // caps
        int end = e ? rings : 0;
        double y = e ? -length : 0.0, ny = e ? -1.0 : 1.0;
        uint32_t c = uint32_t(g.verts.size());
        g.verts.push_back({{0.0, y, 0.0}, {0.0, ny, 0.0}, {1.0, 0.0, 0.0}, {0.5, 0.5}});
        uint32_t base = end * (sides + 1);
        for (int j = 0; j < sides; ++j)
            g.tris.push_back(ny > 0 ? Tri{c, base + j + 1, base + j} : Tri{c, base + j, base + j + 1});
    }
    return g;
}

// gen.rand: a small generator both builds share (gen.py has the same), so the perch is the same everywhere
struct Rand {
    uint64_t s;
    double Next()  // [0, 1)
    {
        s = s * 6364136223846793005ull + 1442695040888963407ull;
        return double(s >> 11) / 9007199254740992.0;
    }
    double Uniform(double a, double b) { return a + (b - a) * Next(); }
};

Geom Pyramids(int n = 7, uint64_t seed = 3)
{
    Rand rng{seed};
    Geom g;
    for (int k = 0; k < n; ++k) {
        double ctr[3];
        for (double& c : ctr) c = rng.Uniform(-0.6, 0.6);
        double s = rng.Uniform(0.25, 0.45);
        double yaw = rng.Uniform(0, 2 * kPi), pitch = rng.Uniform(-kPi / 2, kPi / 2), roll = rng.Uniform(0, 2 * kPi);
        double cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch), cr = std::cos(roll),
               sr = std::sin(roll);
        double R[3][3] = {{cy * cp, cy * sp * sr - sy * cr, cy * sp * cr + sy * sr},
                          {sy * cp, sy * sp * sr + cy * cr, sy * sp * cr - cy * sr},
                          {-sp, cp * sr, cp * cr}};
        const double base[4][3] = {{0, 1.2, 0}, {-1, 0, -0.8}, {1, 0, -0.8}, {0, 0, 1}};
        double pts[4][3];
        for (int q = 0; q < 4; ++q)
            for (int i = 0; i < 3; ++i)
                pts[q][i] = ctr[i] + R[i][0] * base[q][0] * s + R[i][1] * base[q][1] * s + R[i][2] * base[q][2] * s;
        const int faces[4][3] = {{0, 1, 2}, {0, 2, 3}, {0, 3, 1}, {1, 3, 2}};
        for (auto& f : faces) {
            const double *a = pts[f[0]], *b = pts[f[1]], *c = pts[f[2]];
            double ab[3], ac[3], nrm[3];
            for (int i = 0; i < 3; ++i) ab[i] = b[i] - a[i], ac[i] = c[i] - a[i];
            nrm[0] = ab[1] * ac[2] - ab[2] * ac[1], nrm[1] = ab[2] * ac[0] - ab[0] * ac[2], nrm[2] = ab[0] * ac[1] - ab[1] * ac[0];
            double nl = std::sqrt(nrm[0] * nrm[0] + nrm[1] * nrm[1] + nrm[2] * nrm[2]);
            double tl = std::sqrt(ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2]);
            uint32_t b0 = uint32_t(g.verts.size());
            const double uvs[3][2] = {{0, 0}, {1, 0}, {0.5, 1}};
            const double* ps[3] = {a, b, c};
            for (int q = 0; q < 3; ++q) {
                Vert v;
                for (int i = 0; i < 3; ++i)
                    v.p[i] = ps[q][i], v.n[i] = nrm[i] / (nl ? nl : 1), v.t[i] = ab[i] / (tl ? tl : 1);
                v.uv[0] = uvs[q][0], v.uv[1] = uvs[q][1];
                g.verts.push_back(v);
            }
            g.tris.push_back({b0, b0 + 1, b0 + 2});
        }
    }
    return g;
}

Geom Dome(double r = 0.4, double h = 0.15, int sides = 24, int rings = 6)
{
    Geom g;
    for (int i = 0; i <= rings; ++i) {
        double a = (kPi / 2) * i / rings, rr = r * std::cos(a), y = h * std::sin(a);
        for (int j = 0; j <= sides; ++j) {
            double b = 2 * kPi * j / sides, c = std::cos(b), s = std::sin(b);
            double n[3] = {std::cos(a) * c / r, std::sin(a) / h, std::cos(a) * s / r};
            double l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            g.verts.push_back({{rr * c, y, rr * s}, {n[0] / l, n[1] / l, n[2] / l}, {-s, 0.0, c}, {double(j) / sides, double(i) / rings}});
        }
    }
    for (int i = 0; i < rings; ++i)
        for (int j = 0; j < sides; ++j) {
            uint32_t a = i * (sides + 1) + j, b = a + sides + 1;
            g.tris.push_back({a, a + 1, b}), g.tris.push_back({a + 1, b + 1, b});
        }
    return g;
}

Geom Cube(double h = 0.25)
{
    Geom g;
    for (int ax = 0; ax < 3; ++ax)
        for (int sgn : {1, -1}) {
            double n[3] = {0, 0, 0}, u[3] = {0, 0, 0}, w[3] = {0, 0, 0};
            n[ax] = sgn, u[(ax + 1) % 3] = 1, w[(ax + 2) % 3] = 1;
            uint32_t base = uint32_t(g.verts.size());
            const int ab[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
            for (auto& q : ab) {
                Vert v;
                for (int k = 0; k < 3; ++k) v.p[k] = n[k] * h + u[k] * q[0] * h + w[k] * q[1] * h, v.n[k] = n[k], v.t[k] = u[k];
                v.uv[0] = (q[0] + 1) / 2.0, v.uv[1] = (q[1] + 1) / 2.0;
                g.verts.push_back(v);
            }
            if (sgn > 0)
                g.tris.push_back({base, base + 1, base + 2}), g.tris.push_back({base, base + 2, base + 3});
            else
                g.tris.push_back({base, base + 2, base + 1}), g.tris.push_back({base, base + 3, base + 2});
        }
    return g;
}

struct Seg {
    double r0, r1, bump, bulb;
};
const std::map<std::string, Seg> kSegments = {
    {"01: 750-1250", {0.28, 0.16, 0.0, 0.25}}, {"02: 700-1500", {0.26, 0.18, 0.0, 0.35}},
    {"03: 700-2000", {0.26, 0.2, 0.08, 0.0}}, {"01: 70-480", {0.07, 0.06, 0.0, 0.0}}, {"02: 70-440", {0.08, 0.05, 0.04, 0.0}},
    {"03: 70-750", {0.08, 0.06, 0.12, 0.0}}, {"04: 70-520", {0.09, 0.06, 0.06, 0.2}}, {"05: 70-330", {0.05, 0.05, 0.0, 0.0}}};
const std::map<std::string, std::string> kBorrow = {{"canopy 03: 735", "canopy 01: 355"}, {"canopy 04: 820", "canopy 06: 885"},
    {"canopy 07: 300", "canopy 11: 300"}, {"canopy 09: 820", "canopy 05: 610"}, {"FE_cap_07a", "01: 195"}};
const std::map<std::string, std::string> kFamily = {{"FE_flat leaf_02", "flat_01: 200"}, {"FE_flat leaf_05", "flat_04: 170"},
    {"FE_leaf_19", "18: 780"}, {"FE_leaf_33", "34: 480"}, {"FE_leaves_deciduous_01a", "canopy 02: 575"},
    {"FE_leaves_deciduous_02a", "canopy 05: 610"}, {"FE_leaves_palm_01a", "27: 810"}, {"FE_leaves_palm_02a", "28: 660"},
    {"FE_leaves_palm_03a", "29: 855"}, {"FE_leaves_palm_04a", "31: 1000"}, {"FE_leaves_palm_05a", "35: 540"},
    {"FE_leaves_palm_06a", "26: 830"}, {"FE_leaves_palm_08a", "25: 550"}, {"FE_leaves_stalk_01a", "16: 710"}};
struct TubeArgs {
    double length, r0, r1;
    int sides, rings;
    double bump, bulb;
};
std::map<std::string, TubeArgs> Tubes()
{
    std::map<std::string, TubeArgs> t = {{"fruit 01", {0.35, 0.14, 0.05, 12, 16, 0.0, 0.6}},
        {"fruit 02", {0.4, 0.12, 0.06, 12, 16, 0.0, 0.8}}, {"fruit 03", {0.3, 0.16, 0.08, 12, 16, 0.0, 0.5}},
        {"Vertebra", {0.4, 0.12, 0.12, 12, 16, 0.3, 0.0}}};
    for (const char* n : {"FE_branch_01a", "FE_branch_02a", "FE_branch_04a", "FE_branch_05a", "FE_branch_06a", "FE_branch_07a"})
        t[n] = {1.0, 0.08, 0.03, 10, 16, 0.1, 0.0};
    for (const char* n : {"fe_root_01a", "fe_root_02a", "fe_root_03a", "fe_roots_01", "fe_roots_02", "fe_roots_03"})
        t[n] = {0.8, 0.12, 0.02, 10, 16, 0.2, 0.0};
    return t;
}

// gen.make
bool Make(const std::string& name, const Props& L, const std::map<std::string, const Geom*>& byName, Geom& out)
{
    static const std::map<std::string, TubeArgs> tubes = Tubes();
    auto seg = kSegments.find(name);
    if (seg != kSegments.end()) {
        double end[3] = {0, -1.0, 0};
        L.Vec3(0x3061e2b8, end);
        out = Tube(std::fabs(end[1]) ? std::fabs(end[1]) : 1.0, seg->second.r0, seg->second.r1, 12, 16, seg->second.bump,
                   seg->second.bulb);
        return true;
    }
    if (name == "Creature Perch")
        return out = Pyramids(), true;
    auto fam = kFamily.find(name);
    if (fam != kFamily.end() && byName.count(fam->second))
        return out = *byName.at(fam->second), true;
    auto tb = tubes.find(name);
    if (tb != tubes.end()) {
        const TubeArgs& a = tb->second;
        return out = Tube(a.length, a.r0, a.r1, a.sides, a.rings, a.bump, a.bulb), true;
    }
    auto bor = kBorrow.find(name);
    if (bor != kBorrow.end() && byName.count(bor->second))
        return out = *byName.at(bor->second), true;
    return false;
}

// ---- the Create menu (tools/flora/spui.py, mkbutton.py) -------------------------------------------------------------

struct Layout {
    uint16_t ver, a, b, h, o;
    Bytes head;  // up to the end of the hit masks
    std::vector<uint32_t> classes;
    struct Blk {
        uint16_t idx, flags;
        size_t start, end;  // in the layout's bytes, the 6-byte header included
        uint16_t count;
    };
    std::vector<Blk> blocks;
    Bytes tail;
    const Bytes* d;
};

size_t SkipProps(const Bytes& d, size_t q, size_t count);
size_t SkipValue(const Bytes& d, size_t q, uint16_t t, uint16_t n)
{
    auto need = [&](size_t k) { if (q + k > d.size()) Throw("a layout ends early"); };
    switch (t) {
    case 2: case 3: case 7: return q + n;
    case 4: case 8: case 0x13: return q + 2 * size_t(n);
    case 5: case 9: case 0xb: return q + 4 * size_t(n);
    case 6: case 0xa: case 0xc: case 0xf: case 0x11: return q + 8 * size_t(n);
    case 0xe: case 0x10: return q + 16 * size_t(n);
    case 0x12:
        for (uint16_t k = 0; k < n; ++k) {
            need(2);
            uint16_t ln = U16(&d[q]);
            q += 2 + (ln == 0xffff ? 8 : 2 * size_t(ln));
        }
        return q;
    case 0x14:
        q += 4;
        for (uint16_t k = 0; k < n; ++k) {
            need(2);
            uint16_t c = U16(&d[q]);
            q = SkipProps(d, q + 2, c);
        }
        return q;
    }
    Throw("a layout has an unknown type");
}
size_t SkipProps(const Bytes& d, size_t q, size_t count)
{
    for (size_t k = 0; k < count; ++k) {
        if (q + 8 > d.size())
            Throw("a layout ends early");
        uint16_t t = U16(&d[q + 4]), n = U16(&d[q + 6]);
        q = SkipValue(d, q + 8, t, n);
    }
    return q;
}

Layout ParseLayout(const Bytes& d)
{
    Layout L;
    L.d = &d;
    if (d.size() < 14 || U32(&d[0]) != 0xE3FE3FB8)
        Throw("the Create menu's layout has the wrong magic");
    L.ver = U16(&d[4]), L.a = U16(&d[6]), L.b = U16(&d[8]), L.h = U16(&d[10]), L.o = U16(&d[12]);
    size_t p = 14 + 12 * size_t(L.a) + 12 * size_t(L.b);
    for (int i = 0; i < L.h; ++i) {
        uint8_t k = d.at(p);
        p += 1;
        if (k == 1)
            p += 12 + 2 * size_t(int32_t(U32(&d.at(p + 8))));
        else if (k == 0)
            p += 12;
    }
    L.head.assign(d.begin(), d.begin() + p);
    for (int i = 0; i < L.o; ++i) L.classes.push_back(U32(&d.at(p))), p += 4;
    for (;;) {
        if (p + 4 > d.size() || U16(&d[p]) != 0x5ff5)
            Throw("the Create menu's layout is malformed");
        uint16_t idx = U16(&d[p + 2]);
        if (idx == 0xffff)
            break;
        uint16_t flags = U16(&d[p + 4]);
        size_t start = p;
        p = SkipProps(d, p + 6, flags & 0x7fff);
        L.blocks.push_back({idx, flags, start, p, uint16_t(flags & 0x7fff)});
    }
    L.tail.assign(d.begin() + p, d.end());
    return L;
}

// spui.remap_props: properties copied with their object references (type 0x13) rewritten
size_t RemapProps(const Bytes& data, size_t q, size_t count, const std::function<uint16_t(uint16_t)>& f, Bytes& out)
{
    for (size_t k = 0; k < count; ++k) {
        uint16_t t = U16(&data.at(q + 4)), n = U16(&data.at(q + 6));
        Append(out, &data[q], 8);
        q += 8;
        if (t == 0x13) {
            for (uint16_t i = 0; i < n; ++i) {
                uint16_t r = U16(&data.at(q));
                Add16(out, r == 0xffff ? r : f(r));
                q += 2;
            }
        } else if (t == 0x14) {
            Append(out, &data.at(q), 4);
            q += 4;
            for (uint16_t i = 0; i < n; ++i) {
                uint16_t c = U16(&data.at(q));
                Append(out, &data[q], 2);
                q = RemapProps(data, q + 2, c, f, out);
            }
        } else {
            size_t e = SkipValue(data, q, t, n);
            Append(out, &data.at(q), e - q);
            q = e;
        }
    }
    return q;
}

struct NewBlock {
    uint16_t idx, flags;
    Bytes body;
};

Bytes WriteLayout(const Layout& L, const std::vector<Bytes>& textures, const std::vector<NewBlock>& added,
                  const std::vector<uint32_t>& classes, const std::set<uint16_t>& dropped)
{
    uint16_t shift = uint16_t(textures.size());
    auto f = [&](uint16_t r) { return uint16_t(r >= L.a + L.b ? r + shift : r); };
    Bytes out;
    Add32(out, 0xE3FE3FB8), Add16(out, L.ver), Add16(out, L.a), Add16(out, uint16_t(L.b + shift)), Add16(out, L.h);
    Add16(out, uint16_t(L.o + classes.size()));
    size_t keys_end = 14 + 12 * size_t(L.a) + 12 * size_t(L.b);
    Append(out, &L.head[14], keys_end - 14);
    for (auto& t : textures) Append(out, t.data(), t.size());
    Append(out, &L.head[keys_end], L.head.size() - keys_end);
    for (uint32_t c : L.classes) Add32(out, c);
    for (uint32_t c : classes) Add32(out, c);
    for (auto& b : L.blocks) {
        if (dropped.count(b.idx))
            continue;
        Add16(out, 0x5ff5), Add16(out, f(b.idx)), Add16(out, b.flags);
        RemapProps(*L.d, b.start + 6, b.count, f, out);
    }
    for (auto& nb : added) {
        Add16(out, 0x5ff5), Add16(out, nb.idx), Add16(out, nb.flags);
        Append(out, nb.body.data(), nb.body.size());
    }
    Append(out, L.tail.data(), L.tail.size());
    return out;
}

struct PropAt {
    uint32_t id;
    uint16_t t, n;
    size_t s, e;
};
std::vector<PropAt> Walk(const Bytes& body, size_t count)
{
    std::vector<PropAt> out;
    size_t q = 0;
    for (size_t k = 0; k < count; ++k) {
        PropAt p{U32(&body.at(q)), U16(&body.at(q + 4)), U16(&body.at(q + 6)), q, 0};
        q = SkipValue(body, q + 8, p.t, p.n);
        p.e = q;
        out.push_back(p);
    }
    return out;
}

// The Create menu's plant buttons, one per size: id, picture (a shipped plant's Sporepedia picture, 2f7d0004 in
// 40666200) and place (in the group's coordinates: the ring's centre is near (2, -5); the Creature button at
// (21, -137); the title strip that opens on a hover spans y -93 to 61 on the right, so the buttons stay above it).
struct PlantButton {
    uint32_t id, picture;
    float area[4];
};
const PlantButton kPlantButtons[3] = {
    {0xf10a0011, 0x45b88e68, {62.0f, -166.0f, 114.0f, -114.0f}},   // small: a low succulent
    {0xf10a0012, 0x2a7280a2, {120.0f, -154.0f, 172.0f, -102.0f}},  // medium: a round bush
    {0xf10a0013, 0x213b3d94, {178.0f, -150.0f, 230.0f, -98.0f}},   // large: a tree
};

// mkbutton.build: three buttons in the Create menu, a plant of each size: copies of the UFO button's group, each
// with its own id, place and picture
Bytes CreateMenu(const Bytes& d)
{
    const uint16_t kUfoGroup = 1275, kRoot = 1276, kButton = 1268, kIcon = 1260, kIconTex = 55;
    const uint16_t n = uint16_t(std::size(kPlantButtons));
    Layout L = ParseLayout(d);
    uint16_t a = L.a, b = L.b, h = L.h, o = L.o;
    int total = a + b + h + o;
    std::map<uint16_t, const Layout::Blk*> blocks;
    for (auto& blk : L.blocks) blocks[blk.idx] = &blk;
    std::vector<uint16_t> sub, todo = {kUfoGroup};
    while (!todo.empty()) {
        uint16_t i = todo.back();
        todo.pop_back();
        if (std::find(sub.begin(), sub.end(), i) != sub.end() || i < a + b)
            continue;
        sub.push_back(i);
        auto it = blocks.find(i);
        if (it == blocks.end())
            continue;
        size_t q = it->second->start + 6;
        for (size_t k = 0; k < it->second->count; ++k) {
            uint16_t t = U16(&d[q + 4]), m = U16(&d[q + 6]);
            if (t == 0x13)
                for (uint16_t j = 0; j < m; ++j) {
                    uint16_t r = U16(&d[q + 8 + 2 * j]);
                    if (r != 0xffff) todo.push_back(r);
                }
            q = SkipValue(d, q + 8, t, m);
        }
    }
    auto shift = [&](uint16_t r) { return uint16_t(r >= a + b ? r + n : r); };
    std::vector<NewBlock> added;
    std::vector<uint32_t> classes;
    std::vector<uint16_t> groups;
    for (uint16_t c = 0; c < n; ++c) {
        const PlantButton& pb = kPlantButtons[c];
        uint16_t newtex = uint16_t(a + b + c);
        std::map<uint16_t, uint16_t> fresh;
        for (size_t k = 0; k < sub.size(); ++k) fresh[sub[k]] = uint16_t(total + n + c * sub.size() + k);
        auto f = [&](uint16_t r) {
            auto it = fresh.find(r);
            if (it != fresh.end()) return it->second;
            if (r == kIconTex) return newtex;
            return shift(r);
        };
        for (uint16_t old : sub) {
            size_t ci = size_t(old) - (a + b + h);
            if (ci >= L.classes.size())
                Throw("the Create menu's layout isn't the one this build knows");
            classes.push_back(L.classes[ci]);
            auto it = blocks.find(old);
            if (it == blocks.end())
                continue;
            Bytes body;
            RemapProps(d, it->second->start + 6, it->second->count, f, body);
            if (old == kIcon)  // the icon: the whole picture, not the atlas's UFO
                for (const PropAt& p : Walk(body, it->second->count))
                    if (p.id == 0x01be0002)
                        for (int k = 0; k < 4; ++k) PutF(body, p.s + 8 + 4 * k, k < 2 ? 0.0f : 1.0f);
            if (old == kButton) {
                for (const PropAt& p : Walk(body, it->second->count)) {
                    if (p.id == 0xeec1b001)
                        Put32(body, p.s + 8, pb.id);
                    if (p.id == 0xeec1b005)
                        for (int k = 0; k < 4; ++k) PutF(body, p.s + 8 + 4 * k, pb.area[k]);
                }
            }
            added.push_back({fresh[old], it->second->flags, body});
        }
        groups.push_back(fresh[kUfoGroup]);
    }
    auto root = blocks.find(kRoot);
    if (root == blocks.end())
        Throw("the Create menu's layout isn't the one this build knows");
    Bytes body;
    RemapProps(d, root->second->start + 6, root->second->count, shift, body);
    bool added_child = false;
    for (const PropAt& p : Walk(body, root->second->count))
        if (p.id == 0xeec1b00b) {
            Bytes nb(body.begin(), body.begin() + p.s);
            Add32(nb, p.id), Add16(nb, p.t), Add16(nb, uint16_t(p.n + n));
            nb.insert(nb.end(), body.begin() + p.s + 8, body.begin() + p.e);
            for (uint16_t g : groups) Add16(nb, g);
            nb.insert(nb.end(), body.begin() + p.e, body.end());
            body = nb;
            added_child = true;
            break;
        }
    if (!added_child)
        Throw("the Create menu's layout isn't the one this build knows");
    added.push_back({shift(kRoot), root->second->flags, body});
    std::vector<Bytes> icons;
    for (const PlantButton& pb : kPlantButtons) {
        Bytes icon;
        Add32(icon, pb.picture), Add32(icon, 0x2f7d0004), Add32(icon, 0x40666200);
        icons.push_back(icon);
    }
    return WriteLayout(L, icons, added, classes, {kRoot});
}

// ---- data.py's recipes ------------------------------------------------------------------------------------------

const uint32_t kSkinEffects[3][2] = {{0xda39af7c, 0x8ec5176c}, {0xfee8b97f, 0xcf48a38f}, {0x3bb13255, 0xdd5391a5}};

Bytes Setup(Game& game)
{
    Bytes b = game.Need(0x00b1b104, 0x40600100, 0x1c7eca95);
    for (auto& se : kSkinEffects) {
        uint8_t o[4] = {uint8_t(se[0] >> 24), uint8_t(se[0] >> 16), uint8_t(se[0] >> 8), uint8_t(se[0])};
        size_t i = FindBytes(b, o, 4);
        if (i == size_t(-1) || FindBytes(b, o, 4, i + 1) != size_t(-1))
            Throw("the flora editor's setup isn't the one this build knows");
        for (int k = 0; k < 4; ++k) b[i + k] = uint8_t(se[1] >> (24 - 8 * k));
    }
    const std::pair<uint32_t, float> bounds[] = {
        {0x2704959d, 24.0f}, {0x700db77d, 34.0f}, {0x44c7f29f, -1.9f}};  // the shipped trees: up to 22.7 tall, 16.4
    // from the middle, and most shipped plants have parts below the ground, down to -1.67
    for (auto& [pid, val] : bounds) {
        uint8_t tag[8] = {uint8_t(pid >> 24), uint8_t(pid >> 16), uint8_t(pid >> 8), uint8_t(pid), 0, 0x0d, 0, 0};
        size_t i = FindBytes(b, tag, 8);
        if (i == size_t(-1) || i == 0)
            Throw("the flora editor's setup isn't the one this build knows");
        uint32_t u;
        memcpy(&u, &val, 4);
        for (int k = 0; k < 4; ++k) b[i + 8 + k] = uint8_t(u >> (24 - 8 * k));
    }
    RawEntries kept;
    for (auto& e : Entries(b))
        if (e.first != 0x711306cd && e.first != 0x711306ce)
            kept.push_back(e);
    return BuildProps(kept);
}

// The plant editor's camera: how far out it goes (40 in the game's), so a tree of the tallest size fits.
Bytes Camera(Game& game)
{
    Bytes b = game.Need(0x00b1b104, 0x40410100, 0xef076725);
    const uint8_t tag[8] = {0x00, 0xfe, 0x24, 0x37, 0, 0x0d, 0, 0};
    size_t i = FindBytes(b, tag, 8);
    if (i == size_t(-1) || i + 12 > b.size())
        Throw("the flora editor's camera isn't the one this build knows");
    const float out = 60.0f;
    uint32_t u;
    memcpy(&u, &out, 4);
    for (int k = 0; k < 4; ++k) b[i + 8 + k] = uint8_t(u >> (24 - 8 * k));
    return b;
}

void Replace(std::string& s, const std::string& from, const std::string& to)
{
    for (size_t i = s.find(from); i != std::string::npos; i = s.find(from, i + to.size()))
        s.replace(i, from.size(), to);
}

uint32_t NameHash(const std::string& s)  // the game's: FNV-1 of the lower-case name
{
    uint32_t h = 0x811c9dc5;
    for (char c : s) h = (h * 0x1000193) ^ uint8_t(tolower(uint8_t(c)));
    return h;
}

// Maxis's plants, and the plant paint themes, name skin-paint effects that never shipped (skinpaint_floracoat_turtle):
// only a plant's base colour was painted. Most are the creature's effect (skinpaint_coat_turtle), which did ship, and
// the rest get a near one. Each is the creature effect's script with the plant's name in it. Keep as in data.py.
const char* const kNearEffects[][2] = {
    {"base_auratus", "base_amphibian"}, {"base_banded", "base_stripeslm"}, {"base_bark", "base_leather"},
    {"base_morinda", "base_spotted"}, {"base_striated", "base_zebra"}, {"base_valuegradientlight", "base_gradient"},
    {"base_vittatum1", "base_vittatum4"}, {"base_vittatum2", "base_vittatum4"}, {"base_vittatum3", "base_vittatum4"},
    {"coat_stripesll", "coat_stripeslm"}, {"coat_stripesml", "coat_stripeslm"}, {"coat_suckers", "coat_polkadot"},
    {"detail_banded", "detail_stripeslm"}, {"detail_giraffe", "detail_giraffelimbs"},
    {"detail_quilted", "detail_lateral"}, {"detail_stripesll", "detail_stripeslm"},
    {"detail_stripesml", "detail_stripeslm"}, {"detail_turtle", "detail_plateslarge"},
    {"detail_walrus", "detail_walruslimbs"}, {"detail_zebra", "detail_stripeslm"}};
constexpr uint32_t kEffectText = 0x497767b9, kEffectGroup = 0xea5118b1;

std::vector<std::pair<uint32_t, Bytes>> Effects(Game& game)
{
    auto lower = [](std::string s) { for (char& c : s) c = char(tolower(uint8_t(c))); return s; };
    std::map<std::string, std::string> creature;  // by the name of the effect a script ends with, not its instance
    std::set<uint32_t> shipped;
    for (uint32_t i : game.Each(kEffectText, kEffectGroup)) {
        shipped.insert(i);
        Bytes b = game.Get(kEffectText, kEffectGroup, i);
        std::string text(b.begin(), b.end()), low = lower(text);
        size_t at = low.rfind("effect skinpaint_");
        if (at == std::string::npos)
            continue;
        size_t from = at + 7, to = low.find_first_of(" \t\r\n", from);
        creature.emplace(low.substr(from, to == std::string::npos ? to : to - from), text);
    }
    std::vector<std::pair<uint32_t, Bytes>> out;
    std::set<uint32_t> made;
    for (uint32_t i : game.Each(0x00b1b104, 0x406a0200, {"PatchData.package", "Spore_Game.package"})) {
        Bytes theme = game.Get(0x00b1b104, 0x406a0200, i);
        const std::string name = lower(Props(theme).String(0x00b2ccca, "")), head = "skinpaint_flora";
        if (name.compare(0, head.size(), head) != 0)
            continue;
        const std::string rest = name.substr(head.size());  // "coat_turtle"
        uint32_t id = NameHash(name);
        if (rest.find('_') == std::string::npos || shipped.count(id) || !made.insert(id).second)
            continue;
        std::string near = rest;
        for (auto& n : kNearEffects)
            if (rest == n[0])
                near = n[1];
        auto found = creature.find("skinpaint_" + near);
        if (found == creature.end()) {
            Replace(near, "topside", "underside");
            found = creature.find("skinpaint_" + near);
        }
        if (found == creature.end())
            found = creature.find("skinpaint_" + rest.substr(0, rest.find('_')) + (rest[0] == 'b' ? "_blankmatte" : "_blank"));
        if (found == creature.end())
            Throw("the game has no creature paint to lend for " + name);
        std::string text, low = lower(found->second);
        size_t done = 0;
        for (size_t k; (k = low.find(found->first, done)) != std::string::npos; done = k + found->first.size())
            text += found->second.substr(done, k - done) + name;
        text += found->second.substr(done);
        out.emplace_back(id, Bytes(text.begin(), text.end()));
    }
    return out;
}

// Paint mode's tabs name a picture that never shipped (100d976e!29563736), so they had no width: Ribosome's own
// pictures instead (draw_tabs.py). Theme's place is before Base's (both were 100). The swatch page
// starts higher, so its 9 rows fit the panel. Keep as in data.py.
std::vector<std::pair<Key, Bytes>> PaintPalette(Game& game)
{
    auto tag = [](uint32_t id, uint8_t type) {
        return std::vector<uint8_t>{uint8_t(id >> 24), uint8_t(id >> 16), uint8_t(id >> 8), uint8_t(id), 0, type, 0, 0};
    };
    auto set = [](Bytes& b, const std::vector<uint8_t>& after, uint32_t value) {
        size_t i = FindBytes(b, after.data(), after.size());
        if (i == size_t(-1) || i + after.size() + 4 > b.size())
            Throw("the flora paint palette isn't the one this build knows");
        for (int k = 0; k < 4; ++k) b[i + after.size() + k] = uint8_t(value >> (24 - 8 * k));
    };
    constexpr uint32_t kTabs = 0x406b6e15, kTemplates = 0x406b0100, kPage = 0xe2ba450d, kTheme = 0x461c192b;
    const struct { uint32_t tab, picture; const uint8_t* png; size_t size; } tabs[] = {
        {kTheme, 0xf10a0021, kTabTheme, sizeof kTabTheme}, {0x496d5ccb, 0xf10a0022, kTabBase, sizeof kTabBase},
        {0xcfbfaa99, 0xf10a0023, kTabCoat, sizeof kTabCoat}, {0x43aad7d7, 0xf10a0024, kTabDetail, sizeof kTabDetail}};
    std::vector<std::pair<Key, Bytes>> out;
    for (auto& t : tabs) {
        Bytes b = game.Need(0x00b1b104, kTabs, t.tab);
        uint32_t pic = t.picture;  // a key's numbers are little-endian
        set(b, tag(0xe6a31466, 0x20), pic >> 24 | (pic >> 8 & 0xff00) | (pic << 8 & 0xff0000) | pic << 24);
        if (t.tab == kTheme)
            set(b, tag(0x35eeb8b5, 0x0a), 50);
        out.push_back({Key{0x00b1b104, kTabs, t.tab}, b});
        out.push_back({Key{0x2f7d0004, 0x100d976e, t.picture}, Bytes(t.png, t.png + t.size)});
    }
    Bytes page = game.Need(0x00b1b104, kTemplates, kPage);
    const float top = 5.0f;  // 114 in the game's
    uint32_t u;
    memcpy(&u, &top, 4);
    set(page, tag(0xb0a1610d, 0x0d), u);
    out.push_back({Key{0x00b1b104, kTemplates, kPage}, page});
    return out;
}

// All but 3 of the 118 plant paint swatches have no colours of their own (black), and show grey. Each gets the colours
// of one of Maxis's plants: one that uses the most of the swatch's patterns, isn't grey there, and whose colours the
// fewest swatches before it took, then the most vivid. Keep as in data.py.
std::vector<std::pair<uint32_t, Bytes>> SwatchColors(Game& game)
{
    struct Plant { uint32_t effects[3]; float colors[9]; int used; };
    auto u32 = [](const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; };
    std::vector<Plant> plants;
    auto ids = game.Each(0x1a99b06b, 0x40666200);
    std::sort(ids.begin(), ids.end());
    for (uint32_t i : ids) {
        Bytes b = game.Get(0x1a99b06b, 0x40666200, i);
        uint8_t head[0x80];  // run-length coded, after 16 bytes and the coded length: 0xfe n repeats, 0xfe 0 is 0xfe
        size_t n = 0;
        for (size_t o = 18; o < b.size() && n < sizeof head; ++o) {
            if (b[o] != 0xfe) {
                head[n++] = b[o];
            } else if (++o < b.size()) {
                if (!b[o])
                    head[n++] = 0xfe;
                else
                    for (int k = b[o]; k && n && n < sizeof head; --k, ++n) head[n] = head[n - 1];
            }
        }
        if (n < sizeof head)
            Throw("one of the game's plants can't be read");
        Plant p{};
        memcpy(p.effects, head + 8, 12);
        memcpy(p.colors, head + 32, 36);
        plants.push_back(p);
    }
    std::vector<std::pair<uint32_t, Bytes>> out;
    std::set<uint32_t> seen;
    for (uint32_t page : {0x4a7f024au, 0xba3fbe8eu, 0xdafd0a40u, 0xf9c69a3au}) {  // Theme, Base, Coat, Detail
        RawEntries list = Entries(game.Need(0x00b1b104, 0x406b6d15, page));
        for (auto& l : list) {
            if (l.first != 0xeeead734)
                continue;
            for (size_t o = 16; o + 12 <= l.second.size(); o += 12) {
                uint32_t id = u32(&l.second[o]);
                Bytes theme = game.Get(0x00b1b104, 0x406a0200, id);
                if (theme.empty() || !seen.insert(id).second)
                    continue;
                RawEntries es = Entries(theme);
                uint32_t effects[3] = {};
                Bytes* colors = nullptr;
                for (auto& e : es) {
                    if (e.first == 0xb0e066a7 && e.second.size() == 52)
                        for (int k = 0; k < 3; ++k) effects[k] = u32(&e.second[16 + 12 * k]);
                    if (e.first == 0xb0e066a8 && e.second.size() == 52)
                        colors = &e.second;
                }
                if (!colors || std::any_of(colors->begin() + 16, colors->end(), [](uint8_t c) { return c != 0; }))
                    continue;
                Plant* best = nullptr;
                double bestVivid = 0;
                for (int want = 3; want >= 0 && !best; --want)
                    for (Plant& p : plants) {
                        int same = 0, layers = 0;
                        double vivid = 0;
                        for (int k = 0; k < 3; ++k) {
                            if (!effects[k])
                                continue;
                            const float* c = p.colors + 3 * k;
                            same += p.effects[k] == effects[k];
                            vivid += double((std::max)({c[0], c[1], c[2]})) - double((std::min)({c[0], c[1], c[2]}));
                            ++layers;
                        }
                        if (same != want || vivid < 0.2 * layers)
                            continue;
                        if (!best || p.used < best->used || (p.used == best->used && vivid > bestVivid))
                            best = &p, bestVivid = vivid;
                    }
                if (!best)
                    continue;
                ++best->used;
                memcpy(colors->data() + 16, best->colors, 36);
                out.emplace_back(id, BuildProps(es));
            }
        }
    }
    return out;
}

// The swatches' pictures: 128 x 128 PNGs, 8-bit RGBA, not interlaced.
constexpr size_t kSwatchSide = 128, kSwatchPixels = kSwatchSide * kSwatchSide;

// zlib data (the header and the checksum not looked at), `size` bytes of it once inflated
Bytes Inflate(const Bytes& in, size_t size)
{
    size_t pos = 16;  // in bits, after zlib's two bytes
    auto bits = [&](int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i, ++pos) {
            if (pos / 8 >= in.size())
                Throw("a picture ends too soon");
            v |= uint32_t(in[pos / 8] >> (pos % 8) & 1) << i;
        }
        return v;
    };
    struct Huffman { uint16_t count[16] = {}, symbol[288] = {}; };
    auto build = [](const uint8_t* lengths, int n) {
        Huffman h;
        uint16_t at[16] = {};
        for (int i = 0; i < n; ++i) ++h.count[lengths[i]];
        h.count[0] = 0;
        for (int i = 1; i < 16; ++i) at[i] = uint16_t(at[i - 1] + h.count[i - 1]);
        for (int i = 0; i < n; ++i)
            if (lengths[i])
                h.symbol[at[lengths[i]]++] = uint16_t(i);
        return h;
    };
    auto decode = [&](const Huffman& h) {
        int code = 0, first = 0, index = 0;
        for (int n = 1; n < 16; ++n) {
            code |= int(bits(1));
            int c = h.count[n];
            if (code - first < c)
                return int(h.symbol[index + code - first]);
            index += c, first = (first + c) << 1, code <<= 1;
        }
        Throw("a picture's data can't be read");
        return 0;
    };
    static const uint16_t kLen[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115,
                                      131, 163, 195, 227, 258};
    static const uint8_t kLenBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    Bytes out;
    out.reserve(size);
    for (bool last = false; !last && out.size() < size;) {
        last = bits(1) != 0;
        uint32_t kind = bits(2);
        if (kind == 0) {
            pos = (pos + 7) / 8 * 8;
            uint32_t n = bits(16);
            bits(16);
            while (n--) out.push_back(uint8_t(bits(8)));
            continue;
        }
        uint8_t lengths[320] = {};
        Huffman codes, distances;
        if (kind == 1) {
            for (int i = 0; i < 288; ++i) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            codes = build(lengths, 288);
            for (int i = 0; i < 30; ++i) lengths[i] = 5;
            distances = build(lengths, 30);
        } else if (kind == 2) {
            int nl = int(bits(5)) + 257, nd = int(bits(5)) + 1, nc = int(bits(4)) + 4;
            for (int i = 0; i < nc; ++i) lengths[kOrder[i]] = uint8_t(bits(3));
            Huffman h = build(lengths, 19);
            memset(lengths, 0, sizeof lengths);
            for (int i = 0; i < nl + nd;) {
                int c = decode(h);
                if (c < 16) {
                    lengths[i++] = uint8_t(c);
                    continue;
                }
                uint8_t v = c == 16 && i ? lengths[i - 1] : uint8_t(0);
                int n = c == 16 ? 3 + int(bits(2)) : c == 17 ? 3 + int(bits(3)) : 11 + int(bits(7));
                while (n-- && i < nl + nd) lengths[i++] = v;
            }
            if (nl > 288)
                Throw("a picture's data can't be read");
            codes = build(lengths, nl);
            distances = build(lengths + nl, nd);
        } else {
            Throw("a picture's data can't be read");
        }
        for (int c; (c = decode(codes)) != 256;) {
            if (c < 256) {
                out.push_back(uint8_t(c));
                continue;
            }
            c -= 257;
            if (c >= 29)
                Throw("a picture's data can't be read");
            size_t n = kLen[c] + bits(kLenBits[c]);
            int d = decode(distances);
            size_t back = d < 4 ? size_t(d) + 1 : (size_t(2 + (d & 1)) << (d / 2 - 1)) + 1 + bits(d / 2 - 1);
            if (back > out.size() || out.size() + n > size)
                Throw("a picture's data can't be read");
            while (n--) out.push_back(out[out.size() - back]);
        }
    }
    if (out.size() != size)
        Throw("a picture ends too soon");
    return out;
}

Bytes ReadSwatchPng(const Bytes& b)
{
    auto be = [&](size_t o) { return uint32_t(b[o]) << 24 | uint32_t(b[o + 1]) << 16 | uint32_t(b[o + 2]) << 8 | b[o + 3]; };
    if (b.size() < 33 || be(0) != 0x89504e47 || be(16) != kSwatchSide || be(20) != kSwatchSide || b[24] != 8 || b[25] != 6 || b[28])
        Throw("a paint swatch's picture isn't the kind this build knows");
    Bytes data;
    for (size_t o = 8; o + 12 <= b.size();) {
        size_t n = be(o);
        if (n > b.size() - o - 12)
            Throw("a picture ends too soon");
        if (be(o + 4) == 0x49444154)  // IDAT
            data.insert(data.end(), b.begin() + o + 8, b.begin() + o + 8 + n);
        o += n + 12;
    }
    const size_t row = kSwatchSide * 4;
    Bytes raw = Inflate(data, (row + 1) * kSwatchSide), out(row * kSwatchSide);
    for (size_t y = 0; y < kSwatchSide; ++y)
        for (size_t x = 0; x < row; ++x) {
            int left = x >= 4 ? out[y * row + x - 4] : 0, up = y ? out[(y - 1) * row + x] : 0;
            int corner = x >= 4 && y ? out[(y - 1) * row + x - 4] : 0, add = 0;
            switch (raw[y * (row + 1)]) {
            case 1: add = left; break;
            case 2: add = up; break;
            case 3: add = (left + up) / 2; break;
            case 4: {
                int a = abs(up - corner), c = abs(left - corner), d = abs(left + up - 2 * corner);
                add = a <= c && a <= d ? left : c <= d ? up : corner;
            }
            }
            out[y * row + x] = uint8_t(raw[y * (row + 1) + 1 + x] + add);
        }
    return out;
}

// Not compressed (zlib's stored blocks, one a row).
Bytes WriteSwatchPng(const Bytes& rgba)
{
    const size_t row = kSwatchSide * 4;
    Bytes out = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    auto be = [](Bytes& b, uint32_t v) { for (int i = 24; i >= 0; i -= 8) b.push_back(uint8_t(v >> i)); };
    auto chunk = [&](const char* name, const Bytes& d) {
        be(out, uint32_t(d.size()));
        size_t from = out.size();
        out.insert(out.end(), name, name + 4);
        out.insert(out.end(), d.begin(), d.end());
        uint32_t crc = ~0u;
        for (size_t i = from; i < out.size(); ++i) {
            crc ^= out[i];
            for (int k = 0; k < 8; ++k) crc = crc >> 1 ^ (crc & 1 ? 0xedb88320 : 0);
        }
        be(out, ~crc);
    };
    Bytes head, data = {0x78, 0x01};
    be(head, kSwatchSide), be(head, kSwatchSide);
    for (uint8_t v : {8, 6, 0, 0, 0}) head.push_back(v);
    uint32_t a = 1, b = 0;
    for (size_t y = 0; y < kSwatchSide; ++y) {
        uint16_t n = uint16_t(row + 1), m = uint16_t(~n);
        for (int v : {int(y + 1 == kSwatchSide), n & 255, n >> 8, m & 255, m >> 8, 0}) data.push_back(uint8_t(v));
        data.insert(data.end(), rgba.begin() + y * row, rgba.begin() + (y + 1) * row);
        b = (b + a) % 65521;  // the filter byte, 0
        for (size_t x = 0; x < row; ++x) a = (a + rgba[y * row + x]) % 65521, b = (b + a) % 65521;
    }
    be(data, b << 16 | a);
    chunk("IHDR", head), chunk("IDAT", data), chunk("IEND", {});
    return out;
}

// The parts list shows a picture of each part (2f7d0004, group 023ad4c1). 25 of the plant editor's, the ready-made
// roots and a branch, shipped blank, so their places in the list looked empty. Their baked models did ship, so each is
// drawn here as the others look: white, lit from above, with a soft shadow.
constexpr uint32_t kPicture = 0x2f7d0004, kPartPictures = 0x023ad4c1;

Bytes DrawPart(const Gmdl& g)
{
    constexpr int kSide = int(kSwatchSide), kFine = 4, kBig = kSide * kFine;
    const double turn = 35 * kPi / 180, tilt = 20 * kPi / 180;  // from the side and a little above
    const double right[3] = {cos(turn), sin(turn), 0};
    const double up[3] = {-sin(turn) * sin(tilt), cos(turn) * sin(tilt), cos(tilt)};
    const double toward[3] = {sin(turn) * cos(tilt), -cos(turn) * cos(tilt), sin(tilt)};
    auto dot = [](const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    struct Corner { double x, y, z, light; };
    std::vector<std::array<Corner, 3>> tris;
    double lo[2] = {1e300, 1e300}, hi[2] = {-1e300, -1e300};
    for (auto [ib, vbi] : g.meshes) {
        if (ib >= g.ibs.size() || vbi >= g.vbs.size())
            continue;
        const Gmdl::VB& vb = g.vbs[vbi];
        int normal = -1;
        for (auto& f : vb.fmt)
            if (f[2] == 3 && f[3] == 0)
                normal = f[0];
        if (normal < 0 || vb.stride < 12 || normal + 3 > int(vb.stride))
            continue;
        std::vector<Corner> at(vb.count);
        for (uint32_t i = 0; i < vb.count; ++i) {
            const uint8_t* r = vb.data + size_t(i) * vb.stride;
            double p[3], n[3];
            for (int c = 0; c < 3; ++c) p[c] = F32(r + 4 * c), n[c] = (double(r[normal + c]) - 127.5) / 127.5;
            const double len = std::max(1e-6, sqrt(dot(n, n)));
            // light from above and to the left of the view
            const double l = (0.75 * dot(n, up) - 0.35 * dot(n, right) + 0.55 * dot(n, toward)) / len;
            at[i] = {dot(p, right), dot(p, up), dot(p, toward), l};
        }
        const std::vector<uint32_t>& idx = g.ibs[ib];
        for (size_t t = 0; t + 2 < idx.size(); t += 3) {
            if (idx[t] >= vb.count || idx[t + 1] >= vb.count || idx[t + 2] >= vb.count)
                continue;
            tris.push_back({at[idx[t]], at[idx[t + 1]], at[idx[t + 2]]});
            for (const Corner& c : tris.back()) {
                lo[0] = std::min(lo[0], c.x), hi[0] = std::max(hi[0], c.x);
                lo[1] = std::min(lo[1], c.y), hi[1] = std::max(hi[1], c.y);
            }
        }
    }
    if (tris.empty())
        return {};
    const double zoom = 100.0 * kFine / std::max(1e-6, std::max(hi[0] - lo[0], hi[1] - lo[1]));
    std::vector<float> depth(size_t(kBig) * kBig, -1e30f), light(size_t(kBig) * kBig, 0.0f);
    for (auto& t : tris) {
        double x[3], y[3];
        for (int k = 0; k < 3; ++k) {
            x[k] = kBig / 2.0 + (t[k].x - (lo[0] + hi[0]) / 2) * zoom;
            y[k] = kBig / 2.0 - (t[k].y - (lo[1] + hi[1]) / 2) * zoom;
        }
        const double area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
        if (fabs(area) < 1e-9)
            continue;
        const int x0 = std::max(0, int(floor(std::min({x[0], x[1], x[2]})))), x1 = std::min(kBig - 1, int(std::max({x[0], x[1], x[2]})));
        const int y0 = std::max(0, int(floor(std::min({y[0], y[1], y[2]})))), y1 = std::min(kBig - 1, int(std::max({y[0], y[1], y[2]})));
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                const double fx = px + 0.5, fy = py + 0.5;
                const double b = ((fx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (fy - y[0])) / area;
                const double c = ((x[1] - x[0]) * (fy - y[0]) - (fx - x[0]) * (y[1] - y[0])) / area, a = 1 - b - c;
                if (a < 0 || b < 0 || c < 0)
                    continue;
                const float z = float(a * t[0].z + b * t[1].z + c * t[2].z);
                const size_t q = size_t(py) * kBig + px;
                if (z > depth[q])
                    depth[q] = z, light[q] = float(a * t[0].light + b * t[1].light + c * t[2].light);
            }
    }
    std::vector<double> cover(kSwatchPixels), shade(kSwatchPixels);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            double n = 0, sum = 0;
            for (int j = 0; j < kFine; ++j)
                for (int i = 0; i < kFine; ++i) {
                    const size_t q = size_t(y * kFine + j) * kBig + x * kFine + i;
                    if (depth[q] > -1e29f)
                        n += 1, sum += light[q];
                }
            cover[y * kSide + x] = n / (kFine * kFine), shade[y * kSide + x] = n ? sum / n : 0;
        }
    Bytes out(4 * kSwatchPixels);
    for (int y = 0; y < kSide; ++y)
        for (int x = 0; x < kSide; ++x) {
            const size_t q = size_t(y) * kSide + x;
            double under = 0, weight = 0;
            for (int j = -3; j <= 3; ++j)
                for (int i = -3; i <= 3; ++i) {
                    const int sx = x - 2 + i, sy = y - 3 + j;
                    const double w = exp(-(i * i + j * j) / 5.0);
                    weight += w;
                    if (sx >= 0 && sy >= 0 && sx < kSide && sy < kSide)
                        under += w * cover[size_t(sy) * kSide + sx];
                }
            const double shadow = 0.55 * under / weight, a = cover[q] + shadow * (1 - cover[q]);
            const double l = std::max(0.0, std::min(1.0, 0.62 + 0.5 * shade[q]));
            const double rgb[3] = {255 * l, 253 * l, 248 * l};
            for (int c = 0; c < 3; ++c) out[4 * q + c] = uint8_t(a > 0 ? rgb[c] * cover[q] / a : 0);
            out[4 * q + 3] = uint8_t(255 * a + 0.5);
        }
    return WriteSwatchPng(out);
}

std::vector<std::pair<uint32_t, Bytes>> PartPictures(Game& game, const std::vector<uint32_t>& parts)
{
    std::vector<std::pair<uint32_t, Bytes>> out;
    for (uint32_t part : parts) {
        Bytes old = game.Get(kPicture, kPartPictures, part), model = game.Get(0x00e6bce5, 0x406b6200, part);
        if (old.empty() || model.empty())
            continue;
        try {
            Bytes p = ReadSwatchPng(old);
            bool blank = true;
            for (size_t i = 0; i < kSwatchPixels && blank; ++i) blank = p[4 * i + 3] <= 8;
            if (!blank)
                continue;
            Bytes drawn = DrawPart(ParseGmdl(model));
            if (!drawn.empty())
                out.emplace_back(part, drawn);
        } catch (const Fail&) {
            continue;  // a picture or model of another kind: left as it is
        }
    }
    return out;
}

// The shipped pictures of the swatches SwatchColors gave colours to are grey. They are tinted from the game's own: the
// base's colour over the picture of its pattern, then the coat's and the detail's where their pattern's picture differs
// from the plain one; a swatch without a base is plain grey under them. Keep as in data.py.
std::vector<std::pair<uint32_t, Bytes>> SwatchPictures(Game& game, const std::vector<std::pair<uint32_t, Bytes>>& themes)
{
    struct Swatch { uint32_t id, effects[3]; float colors[9]; bool tint; Bytes rgba; };
    std::vector<Swatch> all;
    std::map<std::pair<int, uint32_t>, size_t> alone;  // a layer and its pattern: the first swatch with that and no more
    std::set<uint32_t> seen;
    for (uint32_t page : {0x4a7f024au, 0xba3fbe8eu, 0xdafd0a40u, 0xf9c69a3au})
        for (auto& l : Entries(game.Need(0x00b1b104, 0x406b6d15, page))) {
            if (l.first != 0xeeead734)
                continue;
            for (size_t o = 16; o + 12 <= l.second.size(); o += 12) {
                Swatch w{};
                memcpy(&w.id, &l.second[o], 4);
                auto own = std::find_if(themes.begin(), themes.end(), [&](auto& t) { return t.first == w.id; });
                w.tint = own != themes.end();
                Bytes theme = w.tint ? own->second : game.Get(0x00b1b104, 0x406a0200, w.id);
                Bytes picture = game.Get(0x2f7d0004, 0xf13d3d23, w.id);
                if (theme.empty() || picture.empty() || !seen.insert(w.id).second)
                    continue;
                for (auto& e : Entries(theme)) {
                    if (e.first == 0xb0e066a7 && e.second.size() == 52)
                        for (int k = 0; k < 3; ++k) memcpy(&w.effects[k], &e.second[16 + 12 * k], 4);
                    if (e.first == 0xb0e066a8 && e.second.size() == 52)
                        memcpy(w.colors, &e.second[16], 36);
                }
                w.rgba = ReadSwatchPng(picture);
                int layers = 0, layer = 0;
                for (int k = 0; k < 3; ++k)
                    if (w.effects[k])
                        ++layers, layer = k;
                if (layers == 1)
                    alone.insert({{layer, w.effects[layer]}, all.size()});
                all.push_back(std::move(w));
            }
        }
    auto light = [](const Bytes& p, size_t i) { return (p[4 * i] + p[4 * i + 1] + p[4 * i + 2]) / 765.0; };
    auto blank = alone.find({1, 0xfee8b97f});  // the coat that paints nothing
    if (blank == alone.end())
        Throw("the plain paint swatch isn't there");
    const Bytes plain = all[blank->second].rgba;
    std::vector<std::pair<uint32_t, Bytes>> out;
    for (const Swatch& w : all) {
        if (!w.tint)
            continue;
        std::vector<double> rgb(3 * kSwatchPixels);
        auto base = alone.find({0, w.effects[0]});
        const Bytes& under = !w.effects[0] ? plain : base != alone.end() ? all[base->second].rgba : w.rgba;
        for (size_t i = 0; i < kSwatchPixels; ++i)
            for (int c = 0; c < 3; ++c)
                rgb[3 * i + c] = (std::min)(1.0, light(under, i) * (w.effects[0] ? w.colors[c] / 0.62 : 1.1));
        for (int k = 1; k < 3; ++k) {
            auto it = w.effects[k] ? alone.find({k, w.effects[k]}) : alone.end();
            if (it == alone.end())
                continue;
            const Bytes& pattern = all[it->second].rgba;
            std::vector<double> differs(kSwatchPixels), solid;
            for (size_t i = 0; i < kSwatchPixels; ++i) {
                differs[i] = pattern[4 * i + 3] > 127 ? fabs(light(pattern, i) - light(plain, i)) : 0;
                if (pattern[4 * i + 3] > 229)
                    solid.push_back(differs[i]);
            }
            std::sort(solid.begin(), solid.end());
            double most = solid.empty() ? 0 : solid[solid.size() * 95 / 100];
            for (size_t i = 0; i < kSwatchPixels; ++i) {
                double m = most > 0.006 ? 0.95 * pow((std::min)(1.0, differs[i] / most), 0.8) : 0;  // else it paints nothing
                for (int c = 0; c < 3; ++c)
                    rgb[3 * i + c] = rgb[3 * i + c] * (1 - m) + (std::min)(1.0, light(plain, i) * w.colors[3 * k + c] / 0.62) * m;
            }
        }
        Bytes p = w.rgba;
        for (size_t i = 0; i < kSwatchPixels; ++i)
            for (int c = 0; c < 3; ++c) p[4 * i + c] = uint8_t(rgb[3 * i + c] * 255);
        out.emplace_back(w.id, WriteSwatchPng(p));
    }
    return out;
}

// The Sporepedia's filter lists that leave plants out (My Creations, editable creations, downloads), with the game's
// own plant filter (Flora: Small, Medium, Large) added after vehicles. Galactic Adventures has its own copies, with
// adventures in them, so they are taken from there when it's installed.
constexpr uint32_t kFilters = 0xcc489c6f, kFilterChildren = 0x7435a2d3;  // AssetBrowserFilter, its children's keys
constexpr uint32_t kFloraFilter = 0x5bdcec35, kVehiclesFilter = 0x39e64a16;
const uint32_t kPlantlessFilters[] = {0x37216f9c, 0xd59e9335, 0x89ca8a12};  // UserCreated, editable, UserPollinated

std::vector<std::pair<uint32_t, Bytes>> Filters(Game& game)
{
    std::vector<std::pair<uint32_t, Bytes>> out;
    for (uint32_t inst : kPlantlessFilters) {
        Bytes b;
        if (game.adventures)
            for (const Entry& e : game.adventures->index)
                if (e.type == 0x00b1b104 && e.group == kFilters && e.inst == inst)
                    b = game.adventures->Read(e);
        if (b.empty())
            b = game.Need(0x00b1b104, kFilters, inst);
        Bytes nb;
        for (const Prop& p : ParseProps(b)) {
            if (p.id != kFilterChildren || p.type != 0x20 || !p.array)
                continue;
            size_t at = p.end;
            bool has = false;
            for (uint32_t k = 0; k < p.count; ++k) {
                uint32_t child = U32(&b[p.value + 12 * k]);
                has = has || child == kFloraFilter;
                if (child == kVehiclesFilter)
                    at = p.value + 12 * (k + 1);
            }
            if (has)
                break;
            nb.assign(b.begin(), b.begin() + at);
            Add32(nb, kFloraFilter), Add32(nb, 0), Add32(nb, 0);
            nb.insert(nb.end(), b.begin() + at, b.end());
            for (int k = 0; k < 4; ++k) nb[p.value - 8 + k] = uint8_t((p.count + 1) >> (24 - 8 * k));
            break;
        }
        if (!nb.empty())
            out.emplace_back(inst, nb);
    }
    return out;
}

// ---- mkpkg.py -----------------------------------------------------------------------------------------------------

constexpr uint32_t kRw4 = 0x2f4e681b, kProp = 0x00b1b104;
constexpr uint32_t kRootKey = 0xf10a0002, kLimb = 0x8e027904;

std::vector<std::pair<Key, Bytes>> Items(Game& game, const LogFn& log)
{
    // the flora parts, in mkpkg's order: Spore_Game's, then PatchData's new ones; each the highest copy
    std::vector<uint32_t> order;
    std::set<uint32_t> seen;
    for (const char* p : {"Spore_Game.package", "PatchData.package"})
        for (uint32_t i : game.Each(kProp, 0x40666000, {p}))
            if (seen.insert(i).second)
                order.push_back(i);
    std::map<uint32_t, Bytes> got;
    for (uint32_t i : order) got[i] = game.Get(kProp, 0x40666000, i);
    std::set<Key> have;
    for (auto& p : game.packages)
        if (p->name != "Spore_Content.package")
            for (const Entry& e : p->index) have.insert(Key{e.type, e.group, e.inst});
    std::map<uint32_t, Bytes> lods;
    for (uint32_t i : game.Each(kRw4, 0x406a2100)) lods[i] = game.Get(kRw4, 0x406a2100, i);
    const Bytes tmpl = game.Need(kRw4, 0x40606000, 0x6a6d84cc);

    std::map<uint32_t, Geom> geom;
    std::vector<uint32_t> geomOrder;
    Extract(game, geom, geomOrder, log);
    std::map<std::string, const Geom*> byName;
    for (uint32_t k : geomOrder) {
        auto g = got.find(k);
        byName[g == got.end() ? "?" : Props(g->second).String(0x00b2ccca)] = &geom[k];
    }
    auto lodKey = [&](const Props& L, uint32_t q, uint32_t& k) {
        uint32_t t, g;
        return L.KeyOf(q, k, t, g);
    };
    std::vector<std::pair<Key, Bytes>> items;
    std::map<std::string, int> counts;
    for (uint32_t inst : order) {
        const Bytes& raw = got[inst];
        Props L(raw);
        uint32_t mi, mt, mg;
        if (!L.KeyOf(0x00f9efbb, mi, mt, mg))
            continue;
        if (have.count(Key{mt, mg, mi}))
            continue;
        std::string name = L.String(0x00b2ccca);
        bool muscle = L.Has(0x105f54ff), root = name == "fe_root_dummy";
        if (!muscle && !root) {
            auto gi = geom.find(inst);
            if (gi != geom.end()) {  // a rigid part with geometry from a baked plant: make_model
                std::vector<Vert> V = gi->second.verts;
                std::vector<Tri> T = gi->second.tris;
                bool flat = true;
                if (V.size() > 2) {  // a flat part: its smallest extent under 8% of its largest
                    double mean[3] = {0, 0, 0}, C[3][3] = {};
                    for (auto& v : V) for (int k = 0; k < 3; ++k) mean[k] += v.p[k] / V.size();
                    for (auto& v : V)
                        for (int r = 0; r < 3; ++r)
                            for (int c = 0; c < 3; ++c) C[r][c] += (v.p[r] - mean[r]) * (v.p[c] - mean[c]);
                    double e[3];  // eigenvalues of C (Jacobi), the squared singular values
                    double A[3][3];
                    memcpy(A, C, sizeof A);
                    for (int sweep = 0; sweep < 50; ++sweep) {
                        double off = A[0][1] * A[0][1] + A[0][2] * A[0][2] + A[1][2] * A[1][2];
                        if (off < 1e-30) break;
                        for (int p = 0; p < 2; ++p)
                            for (int q = p + 1; q < 3; ++q) {
                                if (std::fabs(A[p][q]) < 1e-300) continue;
                                double th = (A[q][q] - A[p][p]) / (2 * A[p][q]);
                                double t = (th >= 0 ? 1 : -1) / (std::fabs(th) + std::sqrt(th * th + 1));
                                double c = 1 / std::sqrt(t * t + 1), s = t * c;
                                for (int k = 0; k < 3; ++k) {
                                    double akp = A[k][p], akq = A[k][q];
                                    A[k][p] = c * akp - s * akq, A[k][q] = s * akp + c * akq;
                                }
                                for (int k = 0; k < 3; ++k) {
                                    double apk = A[p][k], aqk = A[q][k];
                                    A[p][k] = c * apk - s * aqk, A[q][k] = s * apk + c * aqk;
                                }
                            }
                    }
                    for (int k = 0; k < 3; ++k) e[k] = std::sqrt(std::max(0.0, A[k][k]));
                    flat = *std::min_element(e, e + 3) < 0.08 * *std::max_element(e, e + 3);
                } else
                    flat = false;  // [1, 1, 1]
                for (uint32_t q : {0x02424655u, 0x02424656u, 0x02424657u}) {
                    uint32_t k;
                    Mask m;
                    if (lodKey(L, q, k) && lods.count(k) && MaskOf(lods[k], m) && flat) {
                        Cut(V, T, m);
                        break;
                    }
                }
                if (V.size() > 65000)
                    V.clear(), T.clear();
                uint32_t k56, k57;
                Bytes shaded;
                bool hasTex = lodKey(L, 0x02424656, k56) && lodKey(L, 0x02424657, k57) && lods.count(k56) && lods.count(k57) &&
                              Shade(lods[k56], lods[k57], shaded);
                counts["textured"] += hasTex;
                items.push_back({Key{mt, mg, mi}, Part(tmpl, V, T, hasTex ? &shaded : nullptr)});
                counts["maxis"]++;
                continue;
            }
            if (kSegments.count(name)) {  // trunk segments: limbs like fe_muscle_04 (0xe6b1310a), with their own place
                auto donor = got.find(0xe6b1310a);
                if (donor == got.end())
                    Throw("the game has no fe_muscle_04");
                RawEntries mine = Entries(raw), es = Entries(donor->second);
                std::map<uint32_t, Bytes> mineMap;
                for (auto& e : mine) mineMap[e.first] = e.second;
                for (auto& e : es) {
                    static const std::set<uint32_t> own = {0x00b2ccca, 0x3061e2b3, 0x3061e2b8, 0x02424655, 0x02424656, 0x02424657};
                    if (own.count(e.first) && mineMap.count(e.first))
                        e.second = mineMap[e.first];
                }
                Bytes b = BuildProps(es);
                SetKey(b, 0x00f9efbb, kLimb, kRw4, 0x40606000);
                items.push_back({Key{kProp, 0x40666000, inst}, b});
                counts["limb"]++;
                continue;
            }
            Geom made;
            if (Make(name, L, byName, made)) {
                items.push_back({Key{mt, mg, mi}, Part(tmpl, made.verts, made.tris)});
                counts["made"]++;
                continue;
            }
            Geom c = Cube();
            items.push_back({Key{mt, mg, mi}, Part(tmpl, c.verts, c.tris)});
            counts["cube"]++;
            continue;
        }
        Bytes b = raw;
        SetKey(b, 0x00f9efbb, root ? kRootKey : kLimb, kRw4, 0x40606000);
        items.push_back({Key{kProp, 0x40666000, inst}, b});
        counts[muscle ? "muscle" : "root"]++;
    }
    Geom dome = Dome();
    items.push_back({Key{kRw4, 0x40606000, kRootKey}, Part(tmpl, dome.verts, dome.tris)});  // the root's base
    // the start plant: the editor's own template, renamed, with the setup's skin effects; and a name record
    Bytes t = game.Need(0x438f6347, 0x40666200, 0xde727fa9);
    std::string s(t.begin(), t.end());
    Replace(s, "<name>paintBuddy</name>", "<name>Untitled Plant</name>");
    for (auto& se : kSkinEffects) {
        char from[16], to[16];
        snprintf(from, sizeof from, "0x%08x", se[0]), snprintf(to, sizeof to, "0x%08x", se[1]);
        Replace(s, from, to);
    }
    // one per size, the size in the model's type (the editor gives a new plant the start plant's): small (the
    // template's own), medium, large
    if (s.find("<modeltype>0xbcd73e89</modeltype>") == std::string::npos)
        Throw("the editor's plant template isn't the one this build knows");
    Bytes name = game.Need(0x030bdee3, 0x40666200, 0x0695f435);
    if (name.size() < 0x18)
        Throw("the game's plant name record is too short");
    // A bigger plant starts with a longer stalk: its length handle's setting and where its end is, as
    // Maxis's plants have them (2.37 and 3.32 long; the template's is 1.55).
    const std::string kLength = "\">0.209074</weight>", kEnd = "<position>0,0,2.146149</position>";
    if (s.find(kLength) == std::string::npos || s.find(kEnd) == std::string::npos)
        Throw("the editor's plant template isn't the one this build knows");
    const struct { uint32_t inst; const char *type, *length, *end; } kStarts[] = {
        {0xf10a0001, "0xbcd73e89", "0.209074", "2.146149"},
        {0xf10a0005, "0xb8669ec9", "0.355032", "2.972536"},
        {0xf10a0006, "0x37148141", "0.5", "3.922359"}};
    for (auto& [inst, type, length, end] : kStarts) {
        std::string sized = s;
        Replace(sized, "<modeltype>0xbcd73e89</modeltype>", std::string("<modeltype>") + type + "</modeltype>");
        Replace(sized, kLength, std::string("\">") + length + "</weight>");
        Replace(sized, kEnd, std::string("<position>0,0,") + end + "</position>");
        items.push_back({Key{0x438f6347, 0x40666200, inst}, Bytes(sized.begin(), sized.end())});
        Bytes nm = name;
        Put32(nm, 0x14, (inst >> 24) | ((inst >> 8) & 0xff00) | ((inst << 8) & 0xff0000) | (inst << 24));
        items.push_back({Key{0x030bdee3, 0x40666200, inst}, nm});
    }
    items.push_back({Key{kProp, 0x40600100, 0x1c7eca95}, Setup(game)});
    items.push_back({Key{kProp, 0x40410100, 0xef076725}, Camera(game)});
    for (auto& [k, b] : Effects(game)) items.push_back({Key{kEffectText, kEffectGroup, k}, b});
    items.push_back({Key{0x250fe9a2, 0x40464200, 0x52c07413}, CreateMenu(game.Need(0x250fe9a2, 0x40464200, 0x52c07413))});
    auto swatches = SwatchColors(game);
    for (auto& [k, b] : SwatchPictures(game, swatches)) items.push_back({Key{0x2f7d0004, 0xf13d3d23, k}, b});
    for (auto& [k, b] : swatches) items.push_back({Key{kProp, 0x406a0200, k}, b});
    for (auto& [k, b] : PaintPalette(game)) items.push_back({k, b});
    for (auto& [k, b] : Filters(game)) items.push_back({Key{kProp, kFilters, k}, b});
    for (auto& [k, b] : PartPictures(game, order)) items.push_back({Key{kPicture, kPartPictures, k}, b}), counts["pictured"]++;
    std::string line = "parts:";
    for (auto& [k, n] : counts) line += " " + k + " " + std::to_string(n);
    log(line);
    return items;
}

}  // namespace

std::vector<uint8_t> Build(const OpenFn& open, const LogFn& log)
{
    try {
        Game game;
        for (const char* n : kOrder) {
            auto p = std::make_unique<Package>();
            p->name = n;
            p->f = open(n);
            if (!p->f)
                Throw(std::string("the game's ") + n + " can't be opened");
            p->ReadIndex();
            game.packages.push_back(std::move(p));
        }
        for (auto& p : game.packages)
            for (const Entry& e : p->index) game.keys.emplace(Key{e.type, e.group, e.inst}, std::make_pair(p.get(), &e));
        if (FILE* f = open(kAdventures)) {
            game.adventures = std::make_unique<Package>();
            game.adventures->name = kAdventures;
            game.adventures->f = f;
            game.adventures->ReadIndex();
        }
        std::vector<std::pair<Key, Bytes>> items = Items(game, log);
        return WritePackage(items);
    } catch (const Fail& f) {
        log("not built: " + f.why);
    } catch (const std::exception& e) {
        log(std::string("not built: ") + e.what());
    }
    return {};
}

}  // namespace flora
