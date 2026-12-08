// Spore's baked models and rasters to glTF 2.0 (gltf.h).
//
// GMDL (type 0x00e6bce5), the baked model of a creation, in the order of the file (little-endian unless said):
//   u32 version (9); u32 big-endian count, then that many big-endian keys (instance, group, type) of files it uses
//   u32 meshes; float bounding box min, max; float radius
//   u32 index buffers, each: u32 primitive type (4: triangle list), u32 count, u32 bits (16 or 32), u32 bytes, data
//   u32 vertex formats, each: u32 elements, each 12 bytes: u16 stream, u16 offset, u8 type (D3DDECLTYPE), u8
//     method, u8 usage (D3DDECLUSAGE), u8 usage index, u32 RenderWare element type
//   u32 vertex buffers, each: u32 format, u32 count, u32 bytes, data
//   per mesh: u32 index buffer, u32 vertex buffer; then per mesh: u32 material id
//   u32 0, u32 materials, each: (version 9 only: u32 big-endian flag; 0 ends the material) u32 shader data
//     entries, each u32 kind: 0x20d
//     textures (u32 count, each 16 bytes of sampler state, u32 instance, u32 group), 0x210 (20 bytes), 0x218 (none)
//   u32 skeletons, each: u32, u32 bones; then the parts (transforms and bones: not read yet)
// The creatures' vertices: float3 position, UBYTE4 normal ((b - 127.5) / 127.5), float2 texture coordinates,
// UBYTE4 tangent, UBYTE4 bone indices (3 per bone: they index rows of the bone matrices), UBYTE4N weights.
// Triangles are counter-clockwise in Spore's Z-up, right-handed space.
//
// A creation's normal map (group 0x40622901, the color's half size, A8R8G8B8) is in tangent space with X along +u
// and Y along +v: its gradients are curl-free that way in all 97 of Spore's creatures and in the game's own bakes
// (+0.85 to +0.97 correlation; flipping one axis makes it -). The model's tangents (UBYTE4, usage 6) follow +u but
// carry no handedness, so the .glb has none: a viewer derives them from the texture coordinates (MikkTSpace).
//
// Raster (type 0x2f4e681c): u32 version, u32 width, u32 height, u32 mip levels, u32 bits, u32 format (a FourCC
// such as DXT5, or a D3DFORMAT number such as 21, A8R8G8B8); then each level: u32 bytes, data.
#include "gltf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace ribosome {

namespace {

struct Reader {
    const std::vector<uint8_t>& d;
    size_t p = 0;
    bool ok = true;
    explicit Reader(const std::vector<uint8_t>& data) : d(data) {}
    bool Has(size_t n) { return ok && (ok = p + n <= d.size() && p + n >= p); }
    uint32_t U32()
    {
        if (!Has(4))
            return 0;
        uint32_t v;
        memcpy(&v, &d[p], 4);
        p += 4;
        return v;
    }
    uint32_t U32Big()
    {
        uint32_t v = U32();
        return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24);
    }
    float F32()
    {
        uint32_t v = U32();
        float f;
        memcpy(&f, &v, 4);
        return f;
    }
    const uint8_t* Bytes(size_t n)
    {
        if (!Has(n))
            return nullptr;
        const uint8_t* b = &d[p];
        p += n;
        return b;
    }
    bool Skip(size_t n) { return Bytes(n) != nullptr || n == 0; }
};

constexpr uint8_t kUsagePosition = 0, kUsageBlendWeight = 1, kUsageBlendIndices = 2, kUsageNormal = 3,
                  kUsageTexCoord = 5;
constexpr uint8_t kDeclFloat2 = 1, kDeclFloat3 = 2, kDeclColor = 4, kDeclUbyte4 = 5, kDeclUbyte4N = 8;

struct Element {
    uint16_t offset;
    uint8_t type, usage, index;
};
struct IndexBuffer {
    uint32_t primitive, count, bits;
    const uint8_t* data;
};
struct VertexBuffer {
    uint32_t format, count, stride;
    const uint8_t* data;
};
struct Model {
    std::vector<IndexBuffer> indexBuffers;
    std::vector<std::vector<Element>> formats;
    std::vector<VertexBuffer> vertexBuffers;
    struct Mesh {
        uint32_t indexBuffer, vertexBuffer;
    };
    std::vector<Mesh> meshes;
    std::vector<TextureKey> textures;
    uint32_t bones = 0;
};

bool ParseModel(const std::vector<uint8_t>& d, Model& m, std::string& error)
{
    Reader r(d);
    uint32_t version = r.U32();
    if (!r.ok || version < 8 || version > 10)
        return error = "not a baked model (GMDL version " + std::to_string(version) + ")", false;
    uint32_t refs = r.U32Big();
    if (refs > 4096 || !r.Skip(size_t(refs) * 12))
        return error = "the model's file list is cut short", false;
    uint32_t meshCount = r.U32();
    r.Skip(7 * 4);  // bounding box and radius
    uint32_t n = r.U32();
    if (n > 4096)
        return error = "the model has " + std::to_string(n) + " index buffers", false;
    for (uint32_t i = 0; i < n && r.ok; ++i) {
        IndexBuffer b;
        b.primitive = r.U32();
        b.count = r.U32();
        b.bits = r.U32();
        uint32_t bytes = r.U32();
        b.data = r.Bytes(bytes);
        if (b.data && ((b.bits != 16 && b.bits != 32) || uint64_t(b.count) * (b.bits / 8) > bytes))
            return error = "an index buffer of the model is malformed", false;
        m.indexBuffers.push_back(b);
    }
    n = r.U32();
    if (n > 256)
        return error = "the model has " + std::to_string(n) + " vertex formats", false;
    for (uint32_t i = 0; i < n && r.ok; ++i) {
        uint32_t count = r.U32();
        if (count > 64)
            return error = "a vertex format of the model has " + std::to_string(count) + " elements", false;
        std::vector<Element> f;
        for (uint32_t k = 0; k < count && r.ok; ++k) {
            const uint8_t* e = r.Bytes(12);
            if (!e)
                break;
            Element el;
            memcpy(&el.offset, e + 2, 2);
            el.type = e[4];
            el.usage = e[6];
            el.index = e[7];
            f.push_back(el);
        }
        m.formats.push_back(f);
    }
    n = r.U32();
    if (n > 4096)
        return error = "the model has " + std::to_string(n) + " vertex buffers", false;
    for (uint32_t i = 0; i < n && r.ok; ++i) {
        VertexBuffer b;
        b.format = r.U32();
        b.count = r.U32();
        uint32_t bytes = r.U32();
        b.data = r.Bytes(bytes);
        b.stride = b.count ? bytes / b.count : 0;
        if (b.data && (b.format >= m.formats.size() || (b.count && bytes % b.count)))
            return error = "a vertex buffer of the model is malformed", false;
        m.vertexBuffers.push_back(b);
    }
    if (meshCount > 4096)
        return error = "the model has " + std::to_string(meshCount) + " meshes", false;
    for (uint32_t i = 0; i < meshCount && r.ok; ++i) {
        Model::Mesh mesh;
        mesh.indexBuffer = r.U32();
        mesh.vertexBuffer = r.U32();
        if (r.ok && (mesh.indexBuffer >= m.indexBuffers.size() || mesh.vertexBuffer >= m.vertexBuffers.size()))
            return error = "a mesh of the model names a buffer it doesn't have", false;
        m.meshes.push_back(mesh);
    }
    r.Skip(size_t(meshCount) * 4);  // material ids
    if (!r.ok)
        return error = "the model is cut short", false;
    // Materials and the skeleton's size: what isn't understood ends the reading, not the export.
    r.U32();
    uint32_t materials = r.U32();
    bool known = r.ok && materials < 256;
    for (uint32_t i = 0; known && i < materials; ++i) {
        if (version >= 9 && r.U32Big() == 0)  // version 9 (the game's own bakes) flags each material
            continue;
        uint32_t entries = r.U32();
        if (entries > 64)
            known = false;
        for (uint32_t k = 0; known && k < entries && r.ok; ++k) {
            uint32_t kind = r.U32();
            if (kind == 0x20d) {
                uint32_t count = r.U32();
                for (uint32_t t = 0; t < count && t < 64 && r.Skip(16); ++t) {
                    TextureKey key;
                    key.instance = r.U32();
                    key.group = r.U32();
                    if (r.ok)
                        m.textures.push_back(key);
                }
            } else if (kind == 0x210) {
                r.Skip(20);
            } else if (kind != 0x218) {
                known = false;
            }
        }
    }
    if (known && r.ok) {
        uint32_t skeletons = r.U32();
        for (uint32_t i = 0; i < skeletons && i < 16 && r.ok; ++i) {
            r.U32();
            uint32_t bones = r.U32();
            if (r.ok && bones < 1024)
                m.bones = std::max(m.bones, bones);
        }
    }
    return true;
}

const Element* Find(const std::vector<Element>& f, uint8_t usage)
{
    for (const Element& e : f)
        if (e.usage == usage && e.index == 0)
            return &e;
    return nullptr;
}

// ---- rasters ----

void Rgb565(uint16_t c, uint8_t* out)
{
    out[0] = uint8_t(((c >> 11) & 31) * 255 / 31);
    out[1] = uint8_t(((c >> 5) & 63) * 255 / 63);
    out[2] = uint8_t((c & 31) * 255 / 31);
    out[3] = 255;
}

// One 4x4 block's colours (the 8 bytes of DXT1's block, or the colour half of DXT3's and DXT5's).
void ColorBlock(const uint8_t* b, uint8_t px[16][4], bool dxt1)
{
    uint16_t c0 = uint16_t(b[0] | b[1] << 8), c1 = uint16_t(b[2] | b[3] << 8);
    uint8_t pal[4][4];
    Rgb565(c0, pal[0]);
    Rgb565(c1, pal[1]);
    for (int k = 0; k < 3; ++k) {
        if (c0 > c1 || !dxt1) {
            pal[2][k] = uint8_t((2 * pal[0][k] + pal[1][k]) / 3);
            pal[3][k] = uint8_t((pal[0][k] + 2 * pal[1][k]) / 3);
        } else {
            pal[2][k] = uint8_t((pal[0][k] + pal[1][k]) / 2);
            pal[3][k] = 0;
        }
    }
    pal[2][3] = 255;
    pal[3][3] = c0 > c1 || !dxt1 ? 255 : 0;
    uint32_t bits = uint32_t(b[4] | b[5] << 8 | b[6] << 16 | uint32_t(b[7]) << 24);
    for (int i = 0; i < 16; ++i)
        memcpy(px[i], pal[(bits >> (2 * i)) & 3], 4);
}

void Dxt5Alpha(const uint8_t* b, uint8_t px[16][4])
{
    uint8_t a[8];
    a[0] = b[0];
    a[1] = b[1];
    if (a[0] > a[1]) {
        for (int i = 1; i < 7; ++i)
            a[i + 1] = uint8_t(((7 - i) * a[0] + i * a[1]) / 7);
    } else {
        for (int i = 1; i < 5; ++i)
            a[i + 1] = uint8_t(((5 - i) * a[0] + i * a[1]) / 5);
        a[6] = 0;
        a[7] = 255;
    }
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i)
        bits |= uint64_t(b[2 + i]) << (8 * i);
    for (int i = 0; i < 16; ++i)
        px[i][3] = a[(bits >> (3 * i)) & 7];
}

// ---- PNG (stored deflate blocks) ----

uint32_t Crc(const uint8_t* p, size_t n, uint32_t c = 0xffffffff)
{
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t v = i;
            for (int k = 0; k < 8; ++k)
                v = v & 1 ? 0xedb88320 ^ (v >> 1) : v >> 1;
            table[i] = v;
        }
    for (size_t i = 0; i < n; ++i)
        c = table[(c ^ p[i]) & 0xff] ^ (c >> 8);
    return c;
}

void Big32(std::vector<uint8_t>& o, uint32_t v)
{
    o.push_back(uint8_t(v >> 24));
    o.push_back(uint8_t(v >> 16));
    o.push_back(uint8_t(v >> 8));
    o.push_back(uint8_t(v));
}

void Chunk(std::vector<uint8_t>& o, const char* type, const std::vector<uint8_t>& data)
{
    Big32(o, uint32_t(data.size()));
    size_t start = o.size();
    o.insert(o.end(), type, type + 4);
    o.insert(o.end(), data.begin(), data.end());
    Big32(o, Crc(&o[start], o.size() - start) ^ 0xffffffff);
}

// ---- glTF ----

void Pad4(std::vector<uint8_t>& b, uint8_t with = 0)
{
    while (b.size() % 4)
        b.push_back(with);
}

template <class T> size_t Append(std::vector<uint8_t>& bin, const std::vector<T>& v)
{
    Pad4(bin);
    size_t at = bin.size();
    const uint8_t* p = reinterpret_cast<const uint8_t*>(v.data());
    bin.insert(bin.end(), p, p + v.size() * sizeof(T));
    return at;
}

std::string JsonString(const std::string& s)
{
    std::string o = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\')
            o += '\\', o += char(c);
        else if (c < 0x20)
            o += ' ';
        else
            o += char(c);
    }
    return o + "\"";
}

std::string Num(double v)
{
    char b[32];
    snprintf(b, sizeof b, "%.9g", v);
    return b;
}

// ---- the skeleton, estimated from the weights ----
//
// A baked model has the bones' weights but not where the bones are: the game builds the skinning skeleton when it
// animates the creature. Until Ribosome reads that, the skeleton is estimated: a bone's head is where its
// vertices blend with its parent's (the weighted mean of the vertices both move), the root is the bone that moves
// the most, and the tree joins the bones that share the most weight (a maximum spanning tree); a bone that shares
// none (a rigid part: a foot, a mouth) hangs from the bone nearest its centre. Good enough to
// pose and re-rig; the glTF says it is estimated (the skin's extras).
struct Rig {
    std::vector<double> weight;
    std::vector<std::array<double, 3>> sum;
    std::map<std::pair<int, int>, std::pair<double, std::array<double, 3>>> shared;

    void Add(const float* pos, const uint8_t* joint, const float* w)
    {
        for (int k = 0; k < 4; ++k) {
            if (w[k] <= 0)
                continue;
            size_t j = joint[k];
            if (weight.size() <= j) {
                weight.resize(j + 1, 0.0);
                sum.resize(j + 1, {0, 0, 0});
            }
            weight[j] += w[k];
            for (int c = 0; c < 3; ++c)
                sum[j][c] += w[k] * pos[c];
        }
        for (int a = 0; a < 4; ++a)
            for (int b = a + 1; b < 4; ++b) {
                if (w[a] < 0.1f || w[b] < 0.1f || joint[a] == joint[b])
                    continue;
                auto key = std::make_pair(std::min<int>(joint[a], joint[b]), std::max<int>(joint[a], joint[b]));
                auto& e = shared[key];
                double m = std::min(w[a], w[b]);
                e.first += m;
                for (int c = 0; c < 3; ++c)
                    e.second[c] += m * pos[c];
            }
    }

    // Each bone's head (glTF space) and parent (-1 for the root).
    void Solve(uint32_t joints, std::vector<std::array<float, 3>>& head, std::vector<int>& parent) const
    {
        head.assign(joints, {0, 0, 0});
        parent.assign(joints, -1);
        auto centroid = [&](uint32_t j) {
            std::array<float, 3> c = {0, 0, 0};
            if (j < weight.size() && weight[j] > 0)
                for (int k = 0; k < 3; ++k)
                    c[k] = float(sum[j][k] / weight[j]);
            return c;
        };
        uint32_t root = 0;
        for (uint32_t j = 0; j < joints && j < weight.size(); ++j)
            if (weight[j] > weight[root])
                root = j;
        head[root] = centroid(root);
        std::vector<bool> in(joints, false);
        in[root] = true;
        for (;;) {  // Prim: the heaviest shared edge from the tree to a bone outside it
            double best = 0;
            int from = -1, to = -1;
            for (const auto& e : shared) {
                int a = e.first.first, b = e.first.second;
                if (a >= int(joints) || b >= int(joints) || in[a] == in[b] || e.second.first <= best)
                    continue;
                best = e.second.first;
                from = in[a] ? a : b;
                to = in[a] ? b : a;
            }
            if (to < 0)
                break;
            const auto& e = shared.at(std::make_pair(std::min(from, to), std::max(from, to)));
            for (int k = 0; k < 3; ++k)
                head[to][k] = float(e.second[k] / e.first);
            parent[to] = from;
            in[to] = true;
        }
        // Bones that share no weight with the tree (the rigid parts: feet, hands, mouths, eyes), nearest first: at
        // their own centre, under the bone whose head is nearest; bones with no weight at all, under the root.
        for (;;) {
            float best = 1e30f;
            int pick = -1, to = -1;
            for (uint32_t j = 0; j < joints; ++j) {
                if (in[j] || j >= weight.size() || weight[j] <= 0)
                    continue;
                std::array<float, 3> c = centroid(j);
                for (uint32_t t = 0; t < joints; ++t) {
                    if (!in[t])
                        continue;
                    float d = 0;
                    for (int k = 0; k < 3; ++k)
                        d += (c[k] - head[t][k]) * (c[k] - head[t][k]);
                    if (d < best) {
                        best = d;
                        pick = int(j);
                        to = int(t);
                    }
                }
            }
            if (pick < 0)
                break;
            head[pick] = centroid(uint32_t(pick));
            parent[pick] = to;
            in[pick] = true;
        }
        for (uint32_t j = 0; j < joints; ++j)
            if (!in[j]) {
                parent[j] = int(root);
                head[j] = head[root];
            }
    }
};

}  // namespace

bool DecodeRaster(const std::vector<uint8_t>& raster, Image& out, std::string& error)
{
    Reader r(raster);
    r.U32();  // version
    uint32_t w = r.U32(), h = r.U32();
    r.U32();  // mip levels
    r.U32();  // bits
    uint32_t format = r.U32();
    uint32_t bytes = r.U32();
    if (!r.ok || !w || !h || w > 8192 || h > 8192)
        return error = "not a raster", false;
    const uint8_t* d = r.Bytes(bytes);
    if (!d)
        return error = "the raster is cut short", false;
    out.width = w;
    out.height = h;
    out.rgba.assign(size_t(w) * h * 4, 0);
    const uint32_t kDxt1 = 0x31545844, kDxt3 = 0x33545844, kDxt5 = 0x35545844, kArgb = 21;
    if (format == kArgb) {
        if (bytes < size_t(w) * h * 4)
            return error = "the raster is cut short", false;
        for (size_t i = 0; i < size_t(w) * h; ++i) {  // B, G, R, A in memory
            out.rgba[i * 4] = d[i * 4 + 2];
            out.rgba[i * 4 + 1] = d[i * 4 + 1];
            out.rgba[i * 4 + 2] = d[i * 4];
            out.rgba[i * 4 + 3] = d[i * 4 + 3];
        }
        return true;
    }
    if (format != kDxt1 && format != kDxt3 && format != kDxt5) {
        char f[16];
        snprintf(f, sizeof f, "0x%08x", format);
        return error = std::string("the raster's format ") + f + " isn't read yet", false;
    }
    size_t block = format == kDxt1 ? 8 : 16;
    uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4;
    if (bytes < size_t(bw) * bh * block)
        return error = "the raster is cut short", false;
    for (uint32_t by = 0; by < bh; ++by)
        for (uint32_t bx = 0; bx < bw; ++bx) {
            const uint8_t* b = d + (size_t(by) * bw + bx) * block;
            uint8_t px[16][4];
            if (format == kDxt1) {
                ColorBlock(b, px, true);
            } else {
                ColorBlock(b + 8, px, false);
                if (format == kDxt5) {
                    Dxt5Alpha(b, px);
                } else {
                    for (int i = 0; i < 16; ++i)
                        px[i][3] = uint8_t(((b[i / 2] >> (4 * (i & 1))) & 15) * 17);
                }
            }
            for (int i = 0; i < 16; ++i) {
                uint32_t x = bx * 4 + i % 4, y = by * 4 + i / 4;
                if (x < w && y < h)
                    memcpy(&out.rgba[(size_t(y) * w + x) * 4], px[i], 4);
            }
        }
    return true;
}

std::vector<uint8_t> EncodePng(const Image& im)
{
    std::vector<uint8_t> raw;  // each row: filter 0, then RGBA
    raw.reserve((size_t(im.width) * 4 + 1) * im.height);
    for (uint32_t y = 0; y < im.height; ++y) {
        raw.push_back(0);
        const uint8_t* row = &im.rgba[size_t(y) * im.width * 4];
        raw.insert(raw.end(), row, row + size_t(im.width) * 4);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    for (size_t i = 0; i < raw.size() || i == 0; i += 65535) {
        size_t n = std::min<size_t>(65535, raw.size() - i);
        z.push_back(i + n >= raw.size() ? 1 : 0);
        z.push_back(uint8_t(n));
        z.push_back(uint8_t(n >> 8));
        z.push_back(uint8_t(~n));
        z.push_back(uint8_t(~n >> 8));
        z.insert(z.end(), raw.begin() + i, raw.begin() + i + n);
        if (raw.empty())
            break;
    }
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    Big32(z, (b << 16) | a);
    std::vector<uint8_t> o = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    std::vector<uint8_t> ihdr;
    Big32(ihdr, im.width);
    Big32(ihdr, im.height);
    ihdr.insert(ihdr.end(), {8, 6, 0, 0, 0});
    Chunk(o, "IHDR", ihdr);
    Chunk(o, "IDAT", z);
    Chunk(o, "IEND", {});
    return o;
}

bool ReadModelInfo(const std::vector<uint8_t>& gmdl, ModelInfo& out, std::string& error)
{
    Model m;
    if (!ParseModel(gmdl, m, error))
        return false;
    out = ModelInfo();
    for (const Model::Mesh& mesh : m.meshes) {
        out.vertices += m.vertexBuffers[mesh.vertexBuffer].count;
        out.triangles += m.indexBuffers[mesh.indexBuffer].count / 3;
    }
    out.bones = m.bones;
    out.textures = m.textures;
    return true;
}

bool ParseSkeleton(const std::string& text, Skeleton& out, std::string& error)
{
    out = Skeleton();
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        at = end == std::string::npos ? text.size() : end + 1;
        if (line.empty() || line[0] == '#')
            continue;
        int index = 0, parent = 0;
        char x[32], y[32], z[32];
        if (sscanf(line.c_str(), "%d %d %31s %31s %31s", &index, &parent, x, y, z) != 5 || index != int(out.parent.size()))
            return error = "skeleton line " + std::to_string(out.parent.size()) + " isn't \"index parent x y z\"", false;
        out.parent.push_back(parent);
        out.head.push_back({float(atof(x)), float(atof(y)), float(atof(z))});
    }
    if (out.parent.empty())
        return error = "the skeleton has no bones", false;
    return true;
}

bool WriteGlb(const std::vector<uint8_t>& gmdl, const Image* texture, const Image* normal, const std::string& name,
              std::vector<uint8_t>& glb, std::string& error, const Skeleton* skeleton)
{
    if (texture && texture->rgba.empty())
        texture = nullptr;
    if (normal && normal->rgba.empty())
        normal = nullptr;
    Model m;
    if (!ParseModel(gmdl, m, error))
        return false;
    if (m.meshes.empty())
        return error = "the model has no meshes", false;
    std::vector<uint8_t> bin;
    std::string accessors, views, primitives;
    int nAccessors = 0, nViews = 0;
    auto view = [&](size_t offset, size_t length, int target) {
        if (nViews++)
            views += ",";
        views += "{\"buffer\":0,\"byteOffset\":" + std::to_string(offset) + ",\"byteLength\":" +
                 std::to_string(length) + (target ? ",\"target\":" + std::to_string(target) : "") + "}";
        return nViews - 1;
    };
    auto accessor = [&](int v, int componentType, size_t count, const char* type, const std::string& extra) {
        if (nAccessors++)
            accessors += ",";
        accessors += "{\"bufferView\":" + std::to_string(v) + ",\"componentType\":" + std::to_string(componentType) +
                     ",\"count\":" + std::to_string(count) + ",\"type\":\"" + type + "\"" + extra + "}";
        return nAccessors - 1;
    };
    uint32_t joints = 0;
    Rig rig;
    for (const Model::Mesh& mesh : m.meshes) {
        const VertexBuffer& vb = m.vertexBuffers[mesh.vertexBuffer];
        const IndexBuffer& ib = m.indexBuffers[mesh.indexBuffer];
        if (ib.primitive != 4)
            return error = "the model has a primitive type other than triangle lists (" +
                           std::to_string(ib.primitive) + ")", false;
        const std::vector<Element>& f = m.formats[vb.format];
        const Element* pos = Find(f, kUsagePosition);
        const Element* nrm = Find(f, kUsageNormal);
        const Element* uv = Find(f, kUsageTexCoord);
        const Element* bi = Find(f, kUsageBlendIndices);
        const Element* bw = Find(f, kUsageBlendWeight);
        if (!pos || pos->type != kDeclFloat3 || pos->offset + 12u > vb.stride)
            return error = "the model's vertices have no float3 position", false;
        size_t n = vb.count;
        std::vector<float> P(n * 3), N, T;
        std::vector<uint8_t> J;
        std::vector<float> W;
        float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
        for (size_t i = 0; i < n; ++i) {
            const uint8_t* v = vb.data + i * vb.stride;
            float x, y, z;
            memcpy(&x, v + pos->offset, 4);
            memcpy(&y, v + pos->offset + 4, 4);
            memcpy(&z, v + pos->offset + 8, 4);
            float g[3] = {x, z, -y};  // Z-up to Y-up
            for (int k = 0; k < 3; ++k) {
                P[i * 3 + k] = g[k];
                lo[k] = std::min(lo[k], g[k]);
                hi[k] = std::max(hi[k], g[k]);
            }
        }
        if (nrm && (nrm->type == kDeclFloat3 || nrm->type == kDeclUbyte4 || nrm->type == kDeclColor ||
                    nrm->type == kDeclUbyte4N) &&
            nrm->offset + (nrm->type == kDeclFloat3 ? 12u : 4u) <= vb.stride) {
            N.resize(n * 3);
            for (size_t i = 0; i < n; ++i) {
                const uint8_t* v = vb.data + i * vb.stride + nrm->offset;
                float a[3];
                if (nrm->type == kDeclFloat3)
                    memcpy(a, v, 12);
                else
                    for (int k = 0; k < 3; ++k)
                        a[k] = (v[k] - 127.5f) / 127.5f;
                float g[3] = {a[0], a[2], -a[1]};
                float l = std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
                for (int k = 0; k < 3; ++k)
                    N[i * 3 + k] = l > 0 ? g[k] / l : (k == 1 ? 1.0f : 0.0f);
            }
        }
        if (uv && uv->type == kDeclFloat2 && uv->offset + 8u <= vb.stride) {
            T.resize(n * 2);
            for (size_t i = 0; i < n; ++i)
                memcpy(&T[i * 2], vb.data + i * vb.stride + uv->offset, 8);
        }
        if (bi && bw && bi->type == kDeclUbyte4 && (bw->type == kDeclUbyte4N || bw->type == kDeclUbyte4) &&
            bi->offset + 4u <= vb.stride && bw->offset + 4u <= vb.stride) {
            J.resize(n * 4);
            W.resize(n * 4);
            for (size_t i = 0; i < n; ++i) {
                const uint8_t* v = vb.data + i * vb.stride;
                float sum = 0;
                for (int k = 0; k < 4; ++k) {
                    J[i * 4 + k] = uint8_t(v[bi->offset + k] / 3);
                    W[i * 4 + k] = v[bw->offset + k] / 255.0f;
                    if (W[i * 4 + k] == 0)
                        J[i * 4 + k] = 0;
                    sum += W[i * 4 + k];
                    if (W[i * 4 + k] > 0)
                        joints = std::max<uint32_t>(joints, J[i * 4 + k] + 1u);
                }
                if (sum <= 0) {
                    W[i * 4] = 1;
                    sum = 1;
                }
                for (int k = 0; k < 4; ++k)
                    W[i * 4 + k] /= sum;
                rig.Add(&P[i * 3], &J[i * 4], &W[i * 4]);
            }
        }
        std::string attrs;
        std::string mm = ",\"min\":[" + Num(lo[0]) + "," + Num(lo[1]) + "," + Num(lo[2]) + "],\"max\":[" +
                         Num(hi[0]) + "," + Num(hi[1]) + "," + Num(hi[2]) + "]";
        attrs += "\"POSITION\":" +
                 std::to_string(accessor(view(Append(bin, P), P.size() * 4, 34962), 5126, n, "VEC3", mm));
        if (!N.empty())
            attrs += ",\"NORMAL\":" +
                     std::to_string(accessor(view(Append(bin, N), N.size() * 4, 34962), 5126, n, "VEC3", ""));
        if (!T.empty())
            attrs += ",\"TEXCOORD_0\":" +
                     std::to_string(accessor(view(Append(bin, T), T.size() * 4, 34962), 5126, n, "VEC2", ""));
        if (!J.empty()) {
            attrs += ",\"JOINTS_0\":" +
                     std::to_string(accessor(view(Append(bin, J), J.size(), 34962), 5121, n, "VEC4", ""));
            attrs += ",\"WEIGHTS_0\":" +
                     std::to_string(accessor(view(Append(bin, W), W.size() * 4, 34962), 5126, n, "VEC4", ""));
        }
        int indices;
        size_t isz = ib.bits / 8;
        if (ib.bits == 16) {
            std::vector<uint16_t> I(ib.count);
            memcpy(I.data(), ib.data, ib.count * isz);
            for (uint16_t i : I)
                if (i >= n)
                    return error = "an index is past the model's vertices", false;
            indices = accessor(view(Append(bin, I), I.size() * 2, 34963), 5123, I.size(), "SCALAR", "");
        } else {
            std::vector<uint32_t> I(ib.count);
            memcpy(I.data(), ib.data, ib.count * isz);
            for (uint32_t i : I)
                if (i >= n)
                    return error = "an index is past the model's vertices", false;
            indices = accessor(view(Append(bin, I), I.size() * 4, 34963), 5125, I.size(), "SCALAR", "");
        }
        if (!primitives.empty())
            primitives += ",";
        primitives += "{\"attributes\":{" + attrs + "},\"indices\":" + std::to_string(indices) +
                      (texture || normal ? ",\"material\":0" : "") + "}";
    }
    joints = std::max(joints, m.bones);
    std::string images, extra;
    if (texture || normal) {
        // Images and textures in the same order: the color, then the normal map.
        std::string imageList, textureList, color, bumps, extensions;
        auto add = [&](const Image& image) {
            std::vector<uint8_t> png = EncodePng(image);
            int v = view(Append(bin, png), png.size(), 0);
            int index = imageList.empty() ? 0 : 1;
            imageList += std::string(index ? "," : "") + "{\"bufferView\":" + std::to_string(v) +
                         ",\"mimeType\":\"image/png\"}";
            textureList += std::string(index ? "," : "") + "{\"source\":" + std::to_string(index) + ",\"sampler\":0}";
            return std::to_string(index);
        };
        if (texture)
            color = ",\"baseColorTexture\":{\"index\":" + add(*texture) + "}";
        if (normal) {
            // Spore's Y runs along +v (down the image), glTF's up it: green is flipped. The alpha is the specular
            // strength (the baked creatures' shader multiplies its specular strength and gloss by it), which
            // KHR_materials_specular reads from a texture's alpha: the same image serves both.
            Image n = *normal;
            for (size_t i = 0; i + 3 < n.rgba.size(); i += 4)
                n.rgba[i + 1] = uint8_t(255 - n.rgba[i + 1]);
            std::string index = add(n);
            bumps = ",\"normalTexture\":{\"index\":" + index + "}";
            extensions = ",\"extensions\":{\"KHR_materials_specular\":{\"specularTexture\":{\"index\":" + index + "}}}";
        }
        images = ",\"images\":[" + imageList + "]" +
                 ",\"samplers\":[{\"magFilter\":9729,\"minFilter\":9987}],\"textures\":[" + textureList + "]" +
                 ",\"materials\":[{\"name\":" + JsonString(name) + ",\"pbrMetallicRoughness\":{\"metallicFactor\":0," +
                 "\"roughnessFactor\":0.8" + color + "}" + bumps + extensions +
                 ",\"extras\":{\"sporeBaseColorAlpha\":\"tint mask: where the skin's markings are, which the editor recolors\"," +
                 "\"sporeNormalAlpha\":\"specular strength and gloss\"}}]";
    }
    // Nodes: 0 the model (mesh and skin), 1 the skeleton's root, then one per bone (node 2 + j) in the estimated
    // tree (Rig), each placed relative to its parent.
    std::string nodes = "{\"name\":" + JsonString(name) + ",\"mesh\":0";
    std::string skins;
    if (joints) {
        std::vector<std::array<float, 3>> head;
        std::vector<int> parent;
        rig.Solve(joints, head, parent);
        // A real skeleton, when given, replaces the estimate (a root's unknown joint keeps the estimated one).
        bool real = skeleton && skeleton->parent.size() >= joints;
        if (real)
            for (uint32_t j = 0; j < joints; ++j) {
                int p = skeleton->parent[j];
                parent[j] = p >= 0 && uint32_t(p) < joints && uint32_t(p) != j ? p : -1;
                const std::array<float, 3>& h = skeleton->head[j];
                if (std::isfinite(h[0]) && std::isfinite(h[1]) && std::isfinite(h[2]))
                    head[j] = {h[0], h[2], -h[1]};  // Z-up to Y-up
            }
        std::vector<std::vector<uint32_t>> children(joints);
        std::vector<uint32_t> roots;
        for (uint32_t j = 0; j < joints; ++j)
            (parent[j] < 0 ? roots : children[parent[j]]).push_back(j);
        auto list = [](const std::vector<uint32_t>& v) {
            std::string o;
            for (size_t i = 0; i < v.size(); ++i)
                o += (i ? "," : "") + std::to_string(2 + v[i]);
            return o;
        };
        nodes += ",\"skin\":0},{\"name\":\"skeleton\",\"children\":[" + list(roots) + "]}";
        for (uint32_t j = 0; j < joints; ++j) {
            std::array<float, 3> at = head[j];
            if (parent[j] >= 0)
                for (int k = 0; k < 3; ++k)
                    at[k] -= head[parent[j]][k];
            nodes += ",{\"name\":\"bone-" + std::to_string(j) + "\",\"translation\":[" + Num(at[0]) + "," +
                     Num(at[1]) + "," + Num(at[2]) + "]";
            if (!children[j].empty())
                nodes += ",\"children\":[" + list(children[j]) + "]";
            nodes += "}";
        }
        std::vector<float> ibm(size_t(joints) * 16, 0.0f);
        for (uint32_t j = 0; j < joints; ++j) {
            for (int k = 0; k < 4; ++k)
                ibm[j * 16 + k * 5] = 1.0f;
            for (int k = 0; k < 3; ++k)
                ibm[j * 16 + 12 + k] = -head[j][k];
        }
        int a = accessor(view(Append(bin, ibm), ibm.size() * 4, 0), 5126, joints, "MAT4", "");
        std::vector<uint32_t> all(joints);
        for (uint32_t j = 0; j < joints; ++j)
            all[j] = j;
        skins = ",\"skins\":[{\"name\":\"skeleton\",\"skeleton\":1,\"inverseBindMatrices\":" + std::to_string(a) +
                ",\"joints\":[" + list(all) + "],\"extras\":{\"bindPose\":\"" + std::string(real ? "solved from the game's bone matrices" : "estimated from the weights") + "\"}}]";
    } else {
        nodes += "}";
    }
    Pad4(bin);
    std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"Ribosome\"}," +
                       std::string(normal ? "\"extensionsUsed\":[\"KHR_materials_specular\"]," : "") + "\"scene\":0,\"scenes\":[{\"nodes\":[0" +
                       std::string(joints ? ",1" : "") + "]}],\"nodes\":[" + nodes + "],\"meshes\":[{\"name\":" +
                       JsonString(name) + ",\"primitives\":[" + primitives + "]}],\"accessors\":[" + accessors +
                       "],\"bufferViews\":[" + views + "],\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) +
                       "}]" + images + skins + "}";
    std::vector<uint8_t> js(json.begin(), json.end());
    Pad4(js, ' ');
    glb.clear();
    auto le = [&](uint32_t v) {
        for (int k = 0; k < 4; ++k)
            glb.push_back(uint8_t(v >> (8 * k)));
    };
    le(0x46546c67);  // "glTF"
    le(2);
    le(uint32_t(12 + 8 + js.size() + 8 + bin.size()));
    le(uint32_t(js.size()));
    le(0x4e4f534a);  // "JSON"
    glb.insert(glb.end(), js.begin(), js.end());
    le(uint32_t(bin.size()));
    le(0x004e4942);  // "BIN"
    glb.insert(glb.end(), bin.begin(), bin.end());
    return true;
}

}  // namespace ribosome
