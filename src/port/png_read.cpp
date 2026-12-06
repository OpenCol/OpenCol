/* png_read.cpp -- a PNG file's pixels (png_read.h): its chunks, zlib's inflate (RFC 1950/1951),
 * the rows' filters, and the colour types at 8 bits a sample or fewer. */
#define MSC_IMPL /* the native C library, not the game's */
#include "png_read.h"
#include <string.h>

namespace {
/* ---------------------------------------------------------------- inflate */

struct Bits {
    const uint8_t *p, *end;
    uint32_t buf = 0;
    int n = 0;
    bool over = false;
    int get(int k) /* k bits, least significant first */
    {
        while (n < k) {
            if (p >= end) {
                over = true;
                return 0;
            }
            buf |= (uint32_t)*p++ << n;
            n += 8;
        }
        int v = (int)(buf & ((1u << k) - 1));
        buf >>= k;
        n -= k;
        return v;
    }
};

/* a canonical Huffman code: the count of codes of each length, and the symbols in code order */
struct Huffman {
    uint16_t count[16] = {}, symbol[320] = {};
    bool build(const uint8_t *lengths, int n)
    {
        uint16_t offs[16];
        memset(count, 0, sizeof count);
        for (int i = 0; i < n; i++)
            count[lengths[i]]++;
        count[0] = 0;
        int left = 1;
        for (int len = 1; len < 16; len++) {
            left = (left << 1) - count[len];
            if (left < 0)
                return false; /* more codes than lengths allow */
        }
        offs[1] = 0;
        for (int len = 1; len < 15; len++)
            offs[len + 1] = (uint16_t)(offs[len] + count[len]);
        for (int i = 0; i < n; i++)
            if (lengths[i])
                symbol[offs[lengths[i]]++] = (uint16_t)i;
        return true;
    }
    int decode(Bits &b) const
    {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len < 16; len++) {
            code |= b.get(1);
            int c = count[len];
            if (code - c < first)
                return symbol[index + (code - first)];
            index += c;
            first = (first + c) << 1;
            code <<= 1;
            if (b.over)
                return -1;
        }
        return -1;
    }
};

const uint16_t k_len_base[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const uint8_t k_len_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const uint16_t k_dist_base[30] = {1,    2,    3,    4,    5,    7,    9,    13,    17,    25,
                                  33,   49,   65,   97,   129,  193,  257,  385,   513,   769,
                                  1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const uint8_t k_dist_extra[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                  6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool codes(Bits &b, const Huffman &lit, const Huffman &dist, std::vector<uint8_t> &out)
{
    for (;;) {
        int s = lit.decode(b);
        if (s < 0)
            return false;
        if (s < 256) {
            out.push_back((uint8_t)s);
            continue;
        }
        if (s == 256)
            return true;
        s -= 257;
        if (s >= 29)
            return false;
        int len = k_len_base[s] + b.get(k_len_extra[s]);
        int d = dist.decode(b);
        if (d < 0 || d >= 30)
            return false;
        size_t back = (size_t)(k_dist_base[d] + b.get(k_dist_extra[d]));
        if (b.over || back > out.size())
            return false;
        for (int i = 0; i < len; i++)
            out.push_back(out[out.size() - back]);
    }
}

bool inflate(const uint8_t *p, size_t n, std::vector<uint8_t> &out)
{
    if (n < 2 || (p[0] & 0x0f) != 8 || ((p[0] << 8) | p[1]) % 31 != 0 || (p[1] & 0x20))
        return false; /* zlib: deflate, no preset dictionary */
    Bits b{p + 2, p + n};
    int last;
    do {
        last = b.get(1);
        int type = b.get(2);
        if (type == 0) { /* stored: to the byte, LEN, NLEN, the bytes */
            b.buf = 0;
            b.n = 0;
            if (b.end - b.p < 4)
                return false;
            unsigned len = (unsigned)(b.p[0] | b.p[1] << 8), nlen = (unsigned)(b.p[2] | b.p[3] << 8);
            b.p += 4;
            if ((len ^ 0xffff) != nlen || (size_t)(b.end - b.p) < len)
                return false;
            out.insert(out.end(), b.p, b.p + len);
            b.p += len;
        } else if (type == 1) { /* the fixed codes */
            uint8_t l[288], d[30];
            for (int i = 0; i < 288; i++)
                l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            memset(d, 5, sizeof d);
            Huffman lit, dist;
            lit.build(l, 288);
            dist.build(d, 30);
            if (!codes(b, lit, dist, out))
                return false;
        } else if (type == 2) { /* dynamic codes, themselves coded */
            int hlit = b.get(5) + 257, hdist = b.get(5) + 1, hclen = b.get(4) + 4;
            static const uint8_t order[19] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                              11, 4,  12, 3, 13, 2, 14, 1, 15};
            uint8_t cl[19] = {}, lens[320] = {};
            for (int i = 0; i < hclen; i++)
                cl[order[i]] = (uint8_t)b.get(3);
            Huffman clh;
            if (!clh.build(cl, 19))
                return false;
            for (int i = 0; i < hlit + hdist;) {
                int s = clh.decode(b);
                if (s < 0)
                    return false;
                if (s < 16) {
                    lens[i++] = (uint8_t)s;
                    continue;
                }
                int rep, v = 0;
                if (s == 16) {
                    if (i == 0)
                        return false;
                    v = lens[i - 1];
                    rep = 3 + b.get(2);
                } else if (s == 17)
                    rep = 3 + b.get(3);
                else
                    rep = 11 + b.get(7);
                if (i + rep > hlit + hdist)
                    return false;
                while (rep--)
                    lens[i++] = (uint8_t)v;
            }
            Huffman lit, dist;
            if (!lit.build(lens, hlit) || !dist.build(lens + hlit, hdist) || !codes(b, lit, dist, out))
                return false;
        } else
            return false;
        if (b.over)
            return false;
    } while (!last);
    return true;
}

uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int paeth(int a, int b, int c)
{
    int p = a + b - c, pa = p > a ? p - a : a - p, pb = p > b ? p - b : b - p, pc = p > c ? p - c : c - p;
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}
} // namespace

bool png_read_rgba(const uint8_t *data, size_t size, int *w, int *h, std::vector<uint8_t> &rgba,
                   const char **why)
{
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    const char *dummy;
    if (!why)
        why = &dummy;
    if (size < 8 || memcmp(data, sig, 8) != 0)
        return *why = "not a PNG", false;
    int width = 0, height = 0, depth = 0, type = -1;
    uint8_t pal[256][4];
    for (int i = 0; i < 256; i++)
        pal[i][0] = pal[i][1] = pal[i][2] = 0, pal[i][3] = 255;
    std::vector<uint8_t> z;
    for (size_t at = 8; at + 12 <= size;) {
        uint32_t len = be32(data + at);
        const uint8_t *id = data + at + 4, *body = data + at + 8;
        if (len > size - at - 12)
            return *why = "a chunk runs past the file's end", false;
        if (!memcmp(id, "IHDR", 4) && len >= 13) {
            width = (int)be32(body);
            height = (int)be32(body + 4);
            depth = body[8];
            type = body[9];
            if (body[12] != 0)
                return *why = "interlaced", false;
        } else if (!memcmp(id, "PLTE", 4)) {
            for (uint32_t i = 0; i < len / 3 && i < 256; i++)
                pal[i][0] = body[3 * i], pal[i][1] = body[3 * i + 1], pal[i][2] = body[3 * i + 2];
        } else if (!memcmp(id, "tRNS", 4) && type == 3) {
            for (uint32_t i = 0; i < len && i < 256; i++)
                pal[i][3] = body[i];
        } else if (!memcmp(id, "IDAT", 4))
            z.insert(z.end(), body, body + len);
        else if (!memcmp(id, "IEND", 4))
            break;
        at += 12 + len;
    }
    int channels = type == 0 ? 1 : type == 2 ? 3 : type == 3 ? 1 : type == 4 ? 2 : type == 6 ? 4 : 0;
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096 || !channels)
        return *why = "no picture header, or a colour type this reader does not know", false;
    if (depth > 8 || (channels > 1 && depth != 8))
        return *why = "16-bit samples", false;
    std::vector<uint8_t> raw;
    if (!inflate(z.data(), z.size(), raw))
        return *why = "the compressed pixels are damaged", false;
    size_t bpp = (size_t)(channels * depth + 7) / 8, stride = ((size_t)width * channels * depth + 7) / 8;
    if (raw.size() < (stride + 1) * (size_t)height)
        return *why = "fewer pixels than the picture's size", false;
    std::vector<uint8_t> prev(stride, 0), row(stride);
    rgba.assign((size_t)width * height * 4, 0);
    for (int y = 0; y < height; y++) {
        const uint8_t *src = &raw[(stride + 1) * (size_t)y];
        int filter = src[0];
        for (size_t i = 0; i < stride; i++) {
            int a = i >= bpp ? row[i - bpp] : 0, b = prev[i], c = i >= bpp ? prev[i - bpp] : 0,
                x = src[1 + i];
            switch (filter) {
            case 0:
                break;
            case 1:
                x += a;
                break;
            case 2:
                x += b;
                break;
            case 3:
                x += (a + b) / 2;
                break;
            case 4:
                x += paeth(a, b, c);
                break;
            default:
                return *why = "an unknown row filter", false;
            }
            row[i] = (uint8_t)x;
        }
        for (int x = 0; x < width; x++) {
            uint8_t *o = &rgba[((size_t)y * width + x) * 4];
            if (depth < 8) { /* palette or grey, several pixels a byte, the first in the high bits */
                int per = 8 / depth, v = row[x / per] >> ((per - 1 - x % per) * depth) & ((1 << depth) - 1);
                if (type == 3)
                    memcpy(o, pal[v], 4);
                else {
                    uint8_t g = (uint8_t)(v * 255 / ((1 << depth) - 1));
                    o[0] = o[1] = o[2] = g, o[3] = 255;
                }
                continue;
            }
            const uint8_t *s = &row[(size_t)x * channels];
            switch (type) {
            case 0:
                o[0] = o[1] = o[2] = s[0], o[3] = 255;
                break;
            case 2:
                o[0] = s[0], o[1] = s[1], o[2] = s[2], o[3] = 255;
                break;
            case 3:
                memcpy(o, pal[s[0]], 4);
                break;
            case 4:
                o[0] = o[1] = o[2] = s[0], o[3] = s[1];
                break;
            default:
                memcpy(o, s, 4);
                break;
            }
        }
        prev.swap(row);
    }
    *w = width;
    *h = height;
    return true;
}
