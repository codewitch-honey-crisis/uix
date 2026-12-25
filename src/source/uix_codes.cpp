#include <string.h>
#include <uix_codes.hpp>

namespace uix {
namespace helpers {
namespace {
// ---- QR codes (ISO/IEC 18004) ----
// Each correction's codewords, and the blocks that they're in, by version. (Tables from Project Nayuki's
// QR code generator and Richard Moore's QRCode, which are both under the MIT license)
const uint16_t k_correction[4][40] = {
    {7, 10, 15, 20, 26, 36, 40, 48, 60, 72, 80, 96, 104, 120, 132, 144, 168, 180, 196, 224, 224, 252, 270, 300, 312, 336, 360, 390, 420, 450, 480, 510, 540, 570, 570, 600, 630, 660, 720, 750},
    {10, 16, 26, 36, 48, 64, 72, 88, 110, 130, 150, 176, 198, 216, 240, 280, 308, 338, 364, 416, 442, 476, 504, 560, 588, 644, 700, 728, 784, 812, 868, 924, 980, 1036, 1064, 1120, 1204, 1260, 1316, 1372},
    {13, 22, 36, 52, 72, 96, 108, 132, 160, 192, 224, 260, 288, 320, 360, 408, 448, 504, 546, 600, 644, 690, 750, 810, 870, 952, 1020, 1050, 1140, 1200, 1290, 1350, 1440, 1530, 1590, 1680, 1770, 1860, 1950, 2040},
    {17, 28, 44, 64, 88, 112, 130, 156, 192, 224, 264, 308, 352, 384, 432, 480, 532, 588, 650, 700, 750, 816, 900, 960, 1050, 1110, 1200, 1260, 1350, 1440, 1530, 1620, 1710, 1800, 1890, 1980, 2100, 2220, 2310, 2430},
};
const uint8_t k_blocks[4][40] = {
    {1, 1, 1, 1, 1, 2, 2, 2, 2, 4, 4, 4, 4, 4, 6, 6, 6, 6, 7, 8, 8, 9, 9, 10, 12, 12, 12, 13, 14, 15, 16, 17, 18, 19, 19, 20, 21, 22, 24, 25},
    {1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35, 37, 38, 40, 43, 45, 47, 49},
    {1, 1, 2, 2, 4, 4, 6, 6, 8, 8, 8, 10, 12, 16, 12, 17, 16, 18, 21, 20, 23, 23, 25, 27, 29, 34, 34, 35, 38, 40, 43, 45, 48, 51, 53, 56, 59, 62, 65, 68},
    {1, 1, 2, 4, 4, 4, 5, 6, 8, 8, 11, 11, 16, 16, 18, 16, 19, 21, 25, 25, 25, 34, 30, 32, 35, 37, 40, 42, 45, 48, 51, 54, 57, 60, 63, 66, 70, 74, 77, 81},
};
int codewords(int version) {
    int n = (16 * version + 128) * version + 64;
    if (version >= 2) {
        const int a = version / 7 + 2;
        n -= (25 * a - 10) * a - 55;
        if (version >= 7) n -= 36;
    }
    return n / 8;
}
int alphanumeric(uint8_t c) {
    static const char k[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";
    const char* const p = c != 0 ? strchr(k, c) : nullptr;
    return p != nullptr ? int(p - k) : -1;
}
struct bit_writer {
    uint8_t* data;
    size_t bits;
    void add(uint32_t value, int count) {
        for (int i = count - 1; i >= 0; --i, ++bits) data[bits >> 3] = uint8_t(data[bits >> 3] | (value >> i & 1u) << (7 - (bits & 7)));
    }
};
uint8_t multiply(uint8_t a, uint8_t b) {
    unsigned r = 0;
    for (int i = 7; i >= 0; --i) {
        r = (r << 1) ^ ((r >> 7) * 0x11Du);
        r ^= (b >> i & 1u) * a;
    }
    return uint8_t(r);
}
struct layout {
    int version, size, aligned, positions[7];
    explicit layout(int v) : version(v), size(17 + v * 4), aligned(v < 2 ? 0 : v / 7 + 2), positions() {
        if (aligned == 0) return;
        const int step = v == 32 ? 26 : (v * 4 + aligned * 2 + 1) / (aligned * 2 - 2) * 2;
        positions[0] = 6;
        for (int i = aligned - 1, at = size - 7; i > 0; --i, at -= step) positions[i] = at;
    }
    // the middle of the alignment pattern that a square's in
    bool alignment(int x, int y, int* dx, int* dy) const {
        for (int i = 0; i < aligned; ++i)
            for (int j = 0; j < aligned; ++j) {
                if ((i == 0 && j == 0) || (i == 0 && j == aligned - 1) || (i == aligned - 1 && j == 0)) continue;
                *dx = x - positions[i], *dy = y - positions[j];
                if (*dx >= -2 && *dx <= 2 && *dy >= -2 && *dy <= 2) return true;
            }
        return false;
    }
    // whether a square is part of the pattern, rather than the text
    bool fixed(int x, int y) const {
        if (x == 6 || y == 6 || (x < 9 && y < 9) || (x >= size - 8 && y < 9) || (x < 9 && y >= size - 8)) return true;
        if (version >= 7 && ((x >= size - 11 && y < 6) || (y >= size - 11 && x < 6))) return true;
        int dx, dy;
        return alignment(x, y, &dx, &dy);
    }
};
bool masked(int mask, int x, int y) {
    switch (mask) {
        case 0: return (x + y) % 2 == 0;
        case 1: return y % 2 == 0;
        case 2: return x % 3 == 0;
        case 3: return (x + y) % 3 == 0;
        case 4: return (x / 3 + y / 2) % 2 == 0;
        case 5: return x * y % 2 + x * y % 3 == 0;
        case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
        default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}
int absolute(int v) { return v < 0 ? -v : v; }
// how hard it'd be to read
long penalty(const qr_grid& g) {
    const int n = g.size();
    long total = 0, dark = 0;
    for (int way = 0; way < 2; ++way)
        for (int a = 0; a < n; ++a) {
            int run = 0;
            bool last = false;
            unsigned seen = 0;
            for (int b = 0; b < n; ++b) {
                const bool on = way ? g.get(a, b) : g.get(b, a);
                if (!way) dark += on;
                run = b != 0 && on == last ? run + 1 : 1;
                last = on;
                if (run == 5) total += 3;
                else if (run > 5) ++total;
                // something that looks like a corner's pattern, with a margin on either side
                seen = (seen << 1 | (on ? 1u : 0u)) & 0x7FFu;
                if (b >= 10 && (seen == 0x05Du || seen == 0x5D0u)) total += 40;
            }
        }
    for (int y = 1; y < n; ++y)
        for (int x = 1; x < n; ++x) {
            const bool on = g.get(x, y);
            if (on == g.get(x - 1, y) && on == g.get(x, y - 1) && on == g.get(x - 1, y - 1)) total += 3;
        }
    return total + absolute(int(dark * 20 - long(n) * n * 10)) / (n * n) * 10;
}
}  // namespace

qr_grid::~qr_grid() {
    if (m_data != nullptr) m_alloc.deallocate(m_alloc.state, m_data, m_capacity);
}
bool qr_grid::reserve(size_t bytes) {
    if (bytes <= m_capacity) return true;
    if (m_data != nullptr) m_alloc.deallocate(m_alloc.state, m_data, m_capacity);
    m_data = (uint8_t*)m_alloc.allocate(m_alloc.state, bytes, 1);
    m_capacity = m_data != nullptr ? bytes : 0;
    return m_data != nullptr;
}
void qr_grid::set(int x, int y, bool on) {
    const size_t i = size_t(y) * m_size + size_t(x);
    const uint8_t bit = uint8_t(1u << (i & 7u));
    m_data[i >> 3] = uint8_t(on ? m_data[i >> 3] | bit : m_data[i >> 3] & ~bit);
}
uix_result qr_grid::encode(const uint8_t* text, size_t length, qr_correction correction) {
    m_size = 0;
    if (length == 0) return uix_result::success;
    // digits, a few characters, or anything
    int mode = 0;
    for (size_t i = 0; i < length && mode < 2; ++i) {
        if (text[i] >= '0' && text[i] <= '9') continue;
        const int m = alphanumeric(text[i]) >= 0 ? 1 : 2;
        if (m > mode) mode = m;
    }
    if (length > 7089) return uix_result::out_of_memory;
    const size_t bits = mode == 0 ? length / 3 * 10 + (length % 3 == 0 ? 0 : length % 3 * 3 + 1) : mode == 1 ? length / 2 * 11 + length % 2 * 6 : length * 8;
    const int level = int(correction);
    int version = 1, count_bits = 0, room = 0;
    for (;; ++version) {
        if (version > 40) return uix_result::out_of_memory;
        static const uint8_t counts[3][3] = {{10, 12, 14}, {9, 11, 13}, {8, 16, 16}};
        count_bits = counts[mode][version < 10 ? 0 : version < 27 ? 1 : 2];
        room = codewords(version) - k_correction[level][version - 1];
        if (4 + size_t(count_bits) + bits <= size_t(room) * 8) break;
    }
    const int all = codewords(version);
    uint8_t stack[512];
    const size_t working = size_t(all) * 2;
    uint8_t* const memory = working <= sizeof(stack) ? stack : (uint8_t*)m_alloc.allocate(m_alloc.state, working, 1);
    if (memory == nullptr) return uix_result::out_of_memory;
    const layout l(version);
    const bool fits = reserve((size_t(l.size) * size_t(l.size) + 7) / 8);
    if (fits) {
        // the text
        memset(memory, 0, working);
        uint8_t *const data = memory, *const out = memory + all;
        bit_writer w = {data, 0};
        w.add(1u << mode, 4);
        w.add(uint32_t(length), count_bits);
        for (size_t i = 0; i < length;) {
            if (mode == 0) {
                const int n = length - i < 3 ? int(length - i) : 3;
                uint32_t v = 0;
                for (int k = 0; k < n; ++k) v = v * 10 + uint32_t(text[i + size_t(k)] - '0');
                w.add(v, n * 3 + 1);
                i += size_t(n);
            } else if (mode == 1) {
                if (length - i > 1) w.add(uint32_t(alphanumeric(text[i]) * 45 + alphanumeric(text[i + 1])), 11);
                else w.add(uint32_t(alphanumeric(text[i])), 6);
                i += 2;
            } else {
                w.add(text[i++], 8);
            }
        }
        const size_t end = size_t(room) * 8;
        w.bits += end - w.bits < 4 ? end - w.bits : 4;
        w.bits = (w.bits + 7) / 8 * 8;
        for (uint8_t pad = 0xEC; w.bits < end; pad ^= 0xEC ^ 0x11) w.add(pad, 8);
        // in blocks, each with its correction, and all of them by turns
        const int blocks = k_blocks[level][version - 1], extra = k_correction[level][version - 1] / blocks;
        const int shorts = blocks - all % blocks, shortest = all / blocks - extra;
        uint8_t divisor[30] = {};
        divisor[extra - 1] = 1;
        uint8_t root = 1;
        for (int i = 0; i < extra; ++i) {
            for (int j = 0; j < extra; ++j) divisor[j] = uint8_t(multiply(divisor[j], root) ^ (j + 1 < extra ? divisor[j + 1] : 0));
            root = multiply(root, 2);
        }
        const uint8_t* from = data;
        for (int b = 0; b < blocks; ++b) {
            const int n = shortest + (b >= shorts ? 1 : 0);
            uint8_t rest[30] = {};
            for (int i = 0; i < n; ++i) {
                out[i < shortest ? i * blocks + b : shortest * blocks + b - shorts] = from[i];
                const uint8_t f = uint8_t(from[i] ^ rest[0]);
                memmove(rest, rest + 1, size_t(extra - 1));
                rest[extra - 1] = 0;
                for (int j = 0; j < extra; ++j) rest[j] = uint8_t(rest[j] ^ multiply(divisor[j], f));
            }
            for (int i = 0; i < extra; ++i) out[room + i * blocks + b] = rest[i];
            from += n;
        }
        // the patterns
        m_size = uint8_t(l.size);
        memset(m_data, 0, m_capacity);
        const int n = l.size;
        for (int y = 0; y < n; ++y)
            for (int x = 0; x < n; ++x) {
                int dx, dy;
                bool on = false;
                if ((x < 8 && y < 8) || (x >= n - 8 && y < 8) || (x < 8 && y >= n - 8)) {
                    dx = absolute(x - (x < 8 ? 3 : n - 4)), dy = absolute(y - (y < 8 ? 3 : n - 4));
                    const int ring = dx > dy ? dx : dy;
                    on = ring != 2 && ring != 4;
                } else if (l.alignment(x, y, &dx, &dy)) {
                    dx = absolute(dx), dy = absolute(dy);
                    on = (dx > dy ? dx : dy) != 1;
                } else if (x == 6 || y == 6) {
                    on = (x + y) % 2 == 0;
                } else {
                    continue;
                }
                set(x, y, on);
            }
        if (version >= 7) {
            uint32_t rest = uint32_t(version);
            for (int i = 0; i < 12; ++i) rest = (rest << 1) ^ ((rest >> 11) * 0x1F25u);
            const uint32_t v = uint32_t(version) << 12 | rest;
            for (int i = 0; i < 18; ++i) {
                set(n - 11 + i % 3, i / 3, (v >> i & 1u) != 0);
                set(i / 3, n - 11 + i % 3, (v >> i & 1u) != 0);
            }
        }
        // the text: up and down, two columns at a time, from the right
        size_t bit = 0;
        for (int right = n - 1; right >= 1; right -= 2) {
            if (right == 6) right = 5;
            for (int i = 0; i < n; ++i)
                for (int k = 0; k < 2; ++k) {
                    const int x = right - k, y = ((right + 1) & 2) == 0 ? n - 1 - i : i;
                    if (l.fixed(x, y)) continue;
                    if (bit < size_t(all) * 8) set(x, y, (out[bit >> 3] >> (7 - (bit & 7)) & 1) != 0);
                    ++bit;
                }
        }
        // the mask that's easiest to read
        const auto apply = [&](int mask) {
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    if (masked(mask, x, y) && !l.fixed(x, y)) set(x, y, !get(x, y));
        };
        const auto format = [&](int mask) {
            static const uint8_t names[4] = {1, 0, 3, 2};
            const uint32_t d = uint32_t(names[level] << 3 | mask);
            uint32_t rest = d;
            for (int i = 0; i < 10; ++i) rest = (rest << 1) ^ ((rest >> 9) * 0x537u);
            const uint32_t v = (d << 10 | rest) ^ 0x5412u;
            const auto on = [&](int i) { return (v >> i & 1u) != 0; };
            for (int i = 0; i < 6; ++i) set(8, i, on(i));
            set(8, 7, on(6));
            set(8, 8, on(7));
            set(7, 8, on(8));
            for (int i = 9; i < 15; ++i) set(14 - i, 8, on(i));
            for (int i = 0; i < 8; ++i) set(n - 1 - i, 8, on(i));
            for (int i = 8; i < 15; ++i) set(8, n - 15 + i, on(i));
            set(8, n - 8, true);
        };
        int best = 0;
        long least = -1;
        for (int mask = 0; mask < 8; ++mask) {
            apply(mask);
            format(mask);
            const long p = penalty(*this);
            if (least < 0 || p < least) {
                least = p;
                best = mask;
            }
            apply(mask);
        }
        apply(best);
        format(best);
    }
    if (memory != stack) m_alloc.deallocate(m_alloc.state, memory, working);
    return fits ? uix_result::success : uix_result::out_of_memory;
}

// ---- barcodes ----
void bar_row::add(unsigned value, int count) {
    for (int i = count - 1; i >= 0 && size < capacity; --i, ++size)
        if (value >> i & 1u) bits[size >> 3] = uint8_t(bits[size >> 3] | 1u << (size & 7));
}
void bar_row::add_widths(unsigned digits, int count) {
    unsigned place = 1;
    for (int i = 1; i < count; ++i) place *= 10;
    for (int i = 0; i < count; ++i, place /= 10) {
        const int n = int(digits / place % 10);
        add(i % 2 == 0 ? 0xFu : 0u, n);
    }
}
uix_result bar_row::encode(const char* text, barcode_type type) {
    size = 0;
    memset(bits, 0, sizeof(bits));
    const size_t length = text != nullptr ? strlen(text) : 0;
    if (length == 0) return uix_result::success;
    bool digits = true;
    for (size_t i = 0; i < length; ++i) digits = digits && text[i] >= '0' && text[i] <= '9';
    if (type == barcode_type::ean13) {
        if (!digits || (length != 12 && length != 13)) return uix_result::invalid_argument;
        unsigned sum = 0;
        for (int i = 0; i < 12; ++i) sum += unsigned(text[i] - '0') * (i % 2 == 0 ? 1u : 3u);
        const unsigned check = (10 - sum % 10) % 10;
        if (length == 13 && unsigned(text[12] - '0') != check) return uix_result::invalid_argument;
        static const uint8_t left[10] = {0x0D, 0x19, 0x13, 0x3D, 0x23, 0x31, 0x2F, 0x3B, 0x37, 0x0B};
        // which of the left half's digits are the other way about: that's where the first digit is
        static const uint8_t parity[10] = {0x00, 0x0B, 0x0D, 0x0E, 0x13, 0x19, 0x1C, 0x15, 0x16, 0x1A};
        const uint8_t odd = parity[text[0] - '0'];
        add(5, 3);
        for (int i = 1; i <= 6; ++i) {
            const unsigned v = left[text[i] - '0'];
            if (odd >> (6 - i) & 1) {
                // the right half's, backward
                for (int k = 0; k < 7; ++k) add(~v >> k & 1u, 1);
            } else {
                add(v, 7);
            }
        }
        add(10, 5);
        for (int i = 7; i <= 12; ++i) add(~unsigned(left[i == 12 ? check : unsigned(text[i] - '0')]) & 0x7Fu, 7);
        add(5, 3);
        return uix_result::success;
    }
    static const uint32_t widths[106] = {
        212222, 222122, 222221, 121223, 121322, 131222, 122213, 122312, 132212, 221213, 221312, 231212, 112232, 122132, 122231, 113222, 123122, 123221,
        223211, 221132, 221231, 213212, 223112, 312131, 311222, 321122, 321221, 312212, 322112, 322211, 212123, 212321, 232121, 111323, 131123, 131321,
        112313, 132113, 132311, 211313, 231113, 231311, 112133, 112331, 132131, 113123, 113321, 133121, 313121, 211331, 231131, 213113, 213311, 213131,
        311123, 311321, 331121, 312113, 312311, 332111, 314111, 221411, 431111, 111224, 111422, 121124, 121421, 141122, 141221, 112214, 112412, 122114,
        122411, 142112, 142211, 241211, 221114, 413111, 241112, 134111, 111242, 121142, 121241, 114212, 124112, 124211, 411212, 421112, 421211, 212141,
        214121, 412121, 111143, 111341, 131141, 114113, 114311, 411113, 411311, 113141, 114131, 311141, 411131, 211412, 211214, 211232};
    // set C has two digits in each, and set B has the letters. Set A has control characters
    const bool pairs = digits && length % 2 == 0;
    bool controls = false, small = false;
    for (size_t i = 0; i < length; ++i) {
        if ((unsigned char)text[i] > 127) return uix_result::invalid_argument;
        controls = controls || text[i] < 32;
        small = small || text[i] >= 96;
    }
    if (controls && small) return uix_result::invalid_argument;
    const size_t symbols = pairs ? length / 2 : length;
    if (11 * (symbols + 2) + 13 > capacity) return uix_result::out_of_memory;
    unsigned sum = pairs ? 105 : controls ? 103 : 104;
    add_widths(unsigned(widths[sum]), 6);
    for (size_t i = 0; i < symbols; ++i) {
        const unsigned v = pairs ? unsigned(text[i * 2] - '0') * 10 + unsigned(text[i * 2 + 1] - '0') : text[i] < 32 ? unsigned(text[i]) + 64 : unsigned(text[i]) - 32;
        add_widths(unsigned(widths[v]), 6);
        sum += unsigned(i + 1) * v;
    }
    add_widths(unsigned(widths[sum % 103]), 6);
    add_widths(2331112, 7);
    return uix_result::success;
}
}  // namespace helpers
}  // namespace uix
