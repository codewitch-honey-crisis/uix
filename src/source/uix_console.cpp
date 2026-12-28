#include <string.h>

#include <uix_console.hpp>

namespace uix {
namespace helpers {
namespace {
constexpr uint32_t k_character = 0x1FFFF;  // (17 bits: every plane of Unicode that has letters or symbols in it)
// What an ANSI.SYS or a BBS shows for the codes below 32 that aren't newlines and the like. The encoder says whether it has them
const uint16_t k_symbols[31] = {0x263A, 0x263B, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25D8, 0x25CB, 0x25D9, 0x2642, 0x2640, 0x266A, 0x266B, 0x263C, 0x25BA,
                                0x25C4, 0x2195, 0x203C, 0x00B6, 0x00A7, 0x25AC, 0x21A8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221F, 0x2194, 0x25B2, 0x25BC};
// A VT100's line drawing set, from 0x5F to 0x7E
const uint16_t k_lines[32] = {0x00A0, 0x25C6, 0x2592, 0x2409, 0x240C, 0x240D, 0x240A, 0x00B0, 0x00B1, 0x2424, 0x240B, 0x2518, 0x2510, 0x250C, 0x2514, 0x253C,
                              0x23BA, 0x23BB, 0x2500, 0x23BC, 0x23BD, 0x251C, 0x2524, 0x2534, 0x252C, 0x2502, 0x2264, 0x2265, 0x03C0, 0x2260, 0x00A3, 0x00B7};
// Boxes from U+2500: 2 bits each for up, right, down and left, of 0 for none, 1 light, 2 heavy and 3 double. 0 is for the font to draw.
// (Made from their names in Unicode's data)
const uint8_t k_boxes[128] = {
    0x44, 0x88, 0x11, 0x22, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x18, 0x24, 0x28,
    0x50, 0x90, 0x60, 0xA0, 0x05, 0x09, 0x06, 0x0A, 0x41, 0x81, 0x42, 0x82, 0x15, 0x19, 0x16, 0x25,
    0x26, 0x1A, 0x29, 0x2A, 0x51, 0x91, 0x52, 0x61, 0x62, 0x92, 0xA1, 0xA2, 0x54, 0x94, 0x58, 0x98,
    0x64, 0xA4, 0x68, 0xA8, 0x45, 0x85, 0x49, 0x89, 0x46, 0x86, 0x4A, 0x8A, 0x55, 0x95, 0x59, 0x99,
    0x56, 0x65, 0x66, 0x96, 0x5A, 0xA5, 0x69, 0x9A, 0xA9, 0xA6, 0x6A, 0xAA, 0x00, 0x00, 0x00, 0x00,
    0xCC, 0x33, 0x1C, 0x34, 0x3C, 0xD0, 0x70, 0xF0, 0x0D, 0x07, 0x0F, 0xC1, 0x43, 0xC3, 0x1D, 0x37,
    0x3F, 0xD1, 0x73, 0xF3, 0xDC, 0x74, 0xFC, 0xCD, 0x47, 0xCF, 0xDD, 0x77, 0xFF, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x01, 0x04, 0x10, 0x80, 0x02, 0x08, 0x20, 0x48, 0x21, 0x84, 0x12,
};
int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
// rgb:RR/GG/BB, with 1 to 4 digits in each, or #RRGGBB
bool parse_color(const char* p, uint32_t* out_rgb) {
    uint32_t rgb = 0;
    if (*p == '#') {
        int n = 0;
        for (++p; digit(*p) >= 0; ++p, ++n) rgb = rgb << 4 | uint32_t(digit(*p));
        *out_rgb = rgb & 0xFFFFFFu;
        return n == 6 && *p == 0;
    }
    if (strncmp(p, "rgb:", 4) != 0) return false;
    p += 4;
    for (int i = 0; i < 3; ++i) {
        uint32_t v = 0, most = 0;
        for (; digit(*p) >= 0 && most < 0xFFFFu; ++p) v = v << 4 | uint32_t(digit(*p)), most = most << 4 | 15u;
        if (most == 0 || *p != (i < 2 ? '/' : 0)) return false;
        rgb = rgb << 8 | (v * 255u + most / 2u) / most;
        ++p;
    }
    *out_rgb = rgb;
    return true;
}
char* number(char* p, unsigned v) {
    char d[6];
    int n = 0;
    do d[n++] = char('0' + v % 10u);
    while ((v /= 10u) != 0);
    while (n != 0) *p++ = d[--n];
    return p;
}
}  // namespace

// ---- the lines ----
// A line's characters are 32 bits each: 17 of the character, 8 of attributes, and 2 and 2 for the kinds of color. Its colors are after them
console_core::console_core(allocator& alloc, uint8_t depth)
    : m_alloc(&alloc), m_data(nullptr), m_bytes(0), m_first(0), m_used(0), m_history(0), m_dropped(0), m_columns(0), m_rows(0), m_depth(depth), m_encoding(&text_encoding::utf8), m_dialect(console_dialect::vt102),
      m_pen{' ', 0, color_type(), color_type()}, m_x(0), m_y(0), m_top(0), m_bottom(0), m_full(false), m_wrap(true), m_origin(false), m_insert(false), m_newline(false), m_reverse(false), m_cursor_keys(false),
      m_shown(true), m_ice(false), m_ended(false), m_sets{'B', 'B'}, m_set(0), m_last(0), m_saved(), m_tabs(), m_parse(parse::ground), m_waiting(), m_waiting_count(0), m_params(), m_colons(0), m_count(0), m_prefix(0),
      m_between(0), m_text(), m_text_size(0) {
    soft_reset();
    memset(m_tabs, 1, sizeof(m_tabs));
}
console_core::~console_core() {
    if (m_data != nullptr) gfx::deallocate_array(*m_alloc, m_data, m_bytes);
}
void console_core::put(uint8_t* line, int x, const cell_type& c) {
    const uint32_t v = (c.character & k_character) | uint32_t(c.attributes) << 17 | uint32_t(c.fore.kind) << 25 | uint32_t(c.back.kind) << 27;
    memcpy(line + size_t(x) * 4, &v, 4);
    uint8_t* const p = line + size_t(m_columns) * 4 + size_t(x) * color_bytes();
    const uint32_t f = c.fore.value, b = c.back.value;
    const auto rgb565 = [](const color_type& k) { return uint16_t(k.kind == color_kind::rgb ? (k.value >> 8 & 0xF800u) | (k.value >> 5 & 0x7E0u) | (k.value >> 3 & 0x1Fu) : k.value); };
    if (m_depth == 4) {
        p[0] = uint8_t((f & 15u) | (b & 15u) << 4);
    } else if (m_depth == 8) {
        p[0] = uint8_t(f);
        p[1] = uint8_t(b);
    } else if (m_depth == 16) {
        const uint16_t w[2] = {rgb565(c.fore), rgb565(c.back)};
        memcpy(p, w, 4);
    } else {
        for (int i = 0; i < 3; ++i) p[i] = uint8_t(f >> i * 8), p[3 + i] = uint8_t(b >> i * 8);
    }
}
console_core::cell_type console_core::unpack(const uint8_t* line, int x, int columns, uint8_t depth) {
    uint32_t v;
    memcpy(&v, line + size_t(x) * 4, 4);
    cell_type c;
    c.character = v & k_character;
    c.attributes = uint8_t(v >> 17);
    c.fore.kind = color_kind(v >> 25 & 3u);
    c.back.kind = color_kind(v >> 27 & 3u);
    const uint8_t* const p = line + size_t(columns) * 4 + size_t(x) * (depth == 4 ? 1u : depth / 4u);
    const auto rgb = [](color_type& k, uint32_t w) { k.value = k.kind == color_kind::rgb ? ((w >> 11) * 255u + 15u) / 31u << 16 | ((w >> 5 & 63u) * 255u + 31u) / 63u << 8 | ((w & 31u) * 255u + 15u) / 31u : w; };
    if (depth == 4) {
        c.fore.value = p[0] & 15u;
        c.back.value = p[0] >> 4;
    } else if (depth == 8) {
        c.fore.value = p[0];
        c.back.value = p[1];
    } else if (depth == 16) {
        uint16_t w[2];
        memcpy(w, p, 4);
        rgb(c.fore, w[0]);
        rgb(c.back, w[1]);
    } else {
        c.fore.value = uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16;
        c.back.value = uint32_t(p[3]) | uint32_t(p[4]) << 8 | uint32_t(p[5]) << 16;
    }
    return c;
}
console_core::cell_type console_core::cell(uint32_t line, int x) const { return unpack(row(line), x, m_columns, m_depth); }
// (what's erased is in the color that's behind text now, as xterm and ANSI.SYS have it)
console_core::cell_type console_core::blank() const { return cell_type{' ', 0, color_type(), m_pen.back}; }
void console_core::erase(int y, int x1, int x2) {
    if (x2 < x1) return;
    uint8_t* const line = screen_row(y);
    const cell_type b = blank();
    for (int x = x1; x <= x2; ++x) put(line, x, b);
    damage(x1, y, x2, y);
}
void console_core::erase_rows(int y1, int y2) {
    if (y2 < y1) return;
    const cell_type b = blank();
    for (int y = y1; y <= y2; ++y) {
        uint8_t* const line = screen_row(y);
        for (int x = 0; x < m_columns; ++x) put(line, x, b);
    }
    damage(0, y1, m_columns - 1, y2);
}
uix_result console_core::resize(uint16_t columns, uint16_t rows, uint32_t history) {
    if (m_data != nullptr && columns == m_columns && rows == m_rows && history == m_history) return uix_result::success;
    const uint64_t line = (uint64_t(columns) * (4 + color_bytes()) + 3) & ~uint64_t(3), bytes = line * (uint64_t(rows) + history);
    if (bytes > uint64_t(size_t(-1) / 2)) return uix_result::out_of_memory;
    uint8_t* const data = gfx::allocate_array<uint8_t>(*m_alloc, size_t(bytes));
    if (data == nullptr) return uix_result::out_of_memory;
    uint8_t* const old = m_data;
    const size_t old_bytes = m_bytes, old_stride = stride();
    const uint32_t old_first = m_first, old_total = uint32_t(m_rows) + m_history;
    const int old_columns = m_columns, old_rows = m_rows;
    // The top of the screen stays where it is, unless the cursor wouldn't be on it. What's above it goes to the history
    const uint32_t off = old != nullptr && m_y >= rows ? uint32_t(m_y) - rows + 1u : 0;
    const uint32_t above = old != nullptr ? m_used + off : 0, keep = above < history ? above : history;
    m_data = data;
    m_bytes = size_t(bytes);
    m_columns = columns;
    m_rows = rows;
    m_history = history;
    m_first = 0;
    m_used = keep;
    const cell_type b = {' ', 0, color_type(), color_type()};
    for (uint32_t i = 0; i < keep + rows; ++i) {
        uint8_t* const to = row(i);
        const uint32_t from = above - keep + i;
        const uint8_t* const p = old != nullptr && from < above - off + uint32_t(old_rows) ? old + size_t((old_first + from) % old_total) * old_stride : nullptr;
        for (int x = 0; x < columns; ++x) put(to, x, p != nullptr && x < old_columns ? unpack(p, x, old_columns, m_depth) : b);
    }
    if (old != nullptr) gfx::deallocate_array(*m_alloc, old, old_bytes);
    m_y = uint16_t(m_y - off);
    if (m_y >= rows) m_y = uint16_t(rows - 1);
    if (m_x >= columns) m_x = uint16_t(columns - 1);
    if (m_saved.x >= columns) m_saved.x = uint16_t(columns - 1);
    if (m_saved.y >= rows) m_saved.y = uint16_t(rows - 1);
    m_full = m_saved.full = false;
    m_top = 0;
    m_bottom = uint16_t(rows - 1);
    return uix_result::success;
}
void console_core::forget_history() {
    m_first = (m_first + m_used) % (m_rows + m_history);
    m_used = 0;
}
void console_core::scroll_up(int top, int bottom, int count) {
    const int rows = bottom - top + 1;
    if (count <= 0) return;
    if (count > rows) count = rows;
    if (top == 0 && bottom == m_rows - 1) {
        // the whole screen: nothing's moved but where it starts
        before_scroll();
        for (int i = 0; i < count; ++i) {
            if (m_used < m_history) {
                ++m_used;
            } else {
                m_first = (m_first + 1) % (m_rows + m_history);
                if (m_history != 0) ++m_dropped;
            }
        }
    } else {
        for (int y = top; y + count <= bottom; ++y) memcpy(screen_row(y), screen_row(y + count), stride());
        damage(0, top, m_columns - 1, bottom);
    }
    erase_rows(bottom - count + 1, bottom);
    if (top == 0 && bottom == m_rows - 1) damage(0, top, m_columns - 1, bottom);
}
void console_core::scroll_down(int top, int bottom, int count) {
    if (count <= 0) return;
    if (count > bottom - top + 1) count = bottom - top + 1;
    for (int y = bottom; y - count >= top; --y) memcpy(screen_row(y), screen_row(y - count), stride());
    damage(0, top, m_columns - 1, bottom);
    erase_rows(top, top + count - 1);
}
void console_core::insert_cells(int count) {
    if (count > m_columns - m_x) count = m_columns - m_x;
    uint8_t* const line = screen_row(m_y);
    for (int x = m_columns - 1; x - count >= m_x; --x) put(line, x, unpack(line, x - count, m_columns, m_depth));
    erase(m_y, m_x, m_x + count - 1);
    damage(m_x, m_y, m_columns - 1, m_y);
}
void console_core::delete_cells(int count) {
    if (count > m_columns - m_x) count = m_columns - m_x;
    uint8_t* const line = screen_row(m_y);
    for (int x = m_x; x + count < m_columns; ++x) put(line, x, unpack(line, x + count, m_columns, m_depth));
    erase(m_y, m_columns - count, m_columns - 1);
    damage(m_x, m_y, m_columns - 1, m_y);
}

// ---- the cursor ----
void console_core::line_down() {
    m_full = false;
    if (m_y == m_bottom) scroll_up(m_top, m_bottom, 1);
    else if (m_y < m_rows - 1) ++m_y;
}
void console_core::line_up() {
    m_full = false;
    if (m_y == m_top) scroll_down(m_top, m_bottom, 1);
    else if (m_y > 0) --m_y;
}
void console_core::go(int x, int y) {
    m_full = false;
    m_x = uint16_t(x < 0 ? 0 : x >= m_columns ? m_columns - 1 : x);
    m_y = uint16_t(y < 0 ? 0 : y >= m_rows ? m_rows - 1 : y);
}
void console_core::go_origin(int x, int y) {
    if (!m_origin) return go(x, y);
    y += m_top;
    go(x, y > m_bottom ? m_bottom : y);
}
void console_core::tab(int count) {
    m_full = false;
    int x = m_x;
    const auto stop = [this](int at) { return at >= int(sizeof(m_tabs)) * 8 ? (at & 7) == 0 : (m_tabs[at >> 3] >> (at & 7) & 1u) != 0; };
    for (; count > 0 && x < m_columns - 1; --count)
        do ++x;
        while (x < m_columns - 1 && !stop(x));
    for (; count < 0 && x > 0; ++count)
        do --x;
        while (x > 0 && !stop(x));
    m_x = uint16_t(x);
}
void console_core::save() {
    m_saved = saved_type{m_x, m_y, m_pen, {m_sets[0], m_sets[1]}, m_set, m_origin, m_full};
}
void console_core::restore() {
    m_pen = m_saved.pen;
    m_sets[0] = m_saved.sets[0];
    m_sets[1] = m_saved.sets[1];
    m_set = m_saved.set;
    m_origin = m_saved.origin;
    go(m_saved.x, m_saved.y);
    m_full = m_saved.full;
}
void console_core::soft_reset() {
    m_pen = cell_type{' ', 0, color_type(), color_type()};
    m_top = 0;
    m_bottom = uint16_t(m_rows == 0 ? 0 : m_rows - 1);
    m_wrap = m_shown = true;
    m_origin = m_insert = m_reverse = m_cursor_keys = m_full = false;
    m_sets[0] = m_sets[1] = 'B';
    m_set = 0;
    m_saved = saved_type{0, 0, m_pen, {'B', 'B'}, 0, false, false};
}
void console_core::full_reset() {
    soft_reset();
    m_newline = m_ice = m_ended = false;
    m_x = m_y = 0;
    m_last = 0;
    m_parse = parse::ground;
    m_waiting_count = 0;
    memset(m_tabs, 1, sizeof(m_tabs));
    forget_history();
    erase_rows(0, m_rows - 1);
    damage_all();
}
void console_core::type(uint32_t c) {
    // (what goes on top of the letter before has no place of its own)
    if ((c >= 0x300 && c <= 0x36F) || (c >= 0x200B && c <= 0x200F) || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF) return;
    const uint8_t set = m_sets[m_set];
    if (set == '0' && c >= 0x5F && c <= 0x7E) c = k_lines[c - 0x5F];
    else if (set == 'A' && c == '#') c = 0xA3;
    if (c > k_character) c = 0xFFFD;
    if (c == 0xA0) c = ' ';
    if (m_full && m_wrap) {
        m_x = 0;
        line_down();
    }
    if (m_insert) insert_cells(1);
    uint8_t* const line = screen_row(m_y);
    cell_type n = m_pen;
    n.character = c;
    const cell_type was = unpack(line, m_x, m_columns, m_depth);
    put(line, m_x, n);
    const cell_type is = unpack(line, m_x, m_columns, m_depth);
    // (writing what's there already draws nothing)
    if (was.character != is.character || was.attributes != is.attributes || was.fore.kind != is.fore.kind || was.fore.value != is.fore.value || was.back.kind != is.back.kind || was.back.value != is.back.value) damage(m_x, m_y, m_x, m_y);
    m_last = c;
    if (m_x < m_columns - 1) {
        ++m_x;
        m_full = false;
    } else if (m_wrap && m_dialect == console_dialect::ansi_sys) {
        m_x = 0;
        line_down();
    } else {
        m_full = true;
    }
}

// ---- reading ----
uint32_t console_core::symbol(uint8_t c) const {
    if (m_encoding->min_length() != 1) return 0;
    const uint32_t s = c >= 1 && c <= 31 ? k_symbols[c - 1] : c == 127 ? 0x2302u : 0u;
    uint8_t b = 0;
    size_t n = 1;
    return s != 0 && m_encoding->from_utf32(int32_t(s), &b, &n) == gfx::text_result::success && n == 1 && b == c ? s : 0;
}
void console_core::feed(const uint8_t* data, size_t size) {
    // (an encoder of an app's own is always asked)
    const bool ascii = m_encoding == &text_encoding::utf8 || m_encoding == &text_encoding::latin1 || m_encoding == &text_encoding::cp437 || m_encoding == &text_encoding::cp1252 || m_encoding == &text_encoding::ascii;
    while (size != 0) {
        if (m_waiting_count == 0 && ascii && *data < 0x80) {
            step(*data);
            ++data;
            --size;
            continue;
        }
        // a character that was cut, with some of this, or one from here
        int32_t c = 0;
        if (m_waiting_count == 0) {
            size_t n = size;
            const gfx::text_result r = m_encoding->to_utf32(data, &c, &n);
            if (r != gfx::text_result::incomplete) {
                if (n == 0) n = m_encoding->min_length();
                if (n > size) n = size;
                step(r == gfx::text_result::success ? uint32_t(c) : 0xFFFDu);
                data += n;
                size -= n;
                continue;
            }
        }
        const uint8_t before = m_waiting_count;
        while (size != 0 && m_waiting_count < sizeof(m_waiting)) {
            m_waiting[m_waiting_count++] = *data++;
            --size;
            size_t n = m_waiting_count;
            const gfx::text_result r = m_encoding->to_utf32(m_waiting, &c, &n);
            if (r == gfx::text_result::incomplete) continue;
            if (n == 0) n = m_waiting_count;
            step(r == gfx::text_result::success ? uint32_t(c) : 0xFFFDu);
            // (if it wasn't a character, what comes after what was wrong with it is read again)
            size_t back = m_waiting_count - n;
            if (back > size_t(m_waiting_count - before)) back = size_t(m_waiting_count - before);
            data -= back;
            size += back;
            m_waiting_count = 0;
            break;
        }
        if (m_waiting_count == sizeof(m_waiting)) m_waiting_count = 0;
    }
}
// Does what a control code does. false if it isn't one
bool console_core::control(uint32_t c) {
    const bool dos = c < 32 && c != 0 && c != 7 && c != 8 && c != 9 && c != 10 && c != 13 && c != 27;
    if (dos && m_parse == parse::ground) {
        if (c == 26 && m_dialect == console_dialect::ansi_sys) return m_ended = true;
        if (symbol(uint8_t(c)) != 0) return false;
    }
    switch (c) {
        case 8:
            // (the last column's still the last column)
            if (m_x > 0) --m_x;
            m_full = false;
            return true;
        case 9: return tab(1), true;
        case 10:
        case 11:
        case 12:
            line_down();
            if (m_newline) m_x = 0;
            return true;
        case 13:
            m_x = 0;
            m_full = false;
            return true;
        case 14: m_set = 1; return true;
        case 15: m_set = 0; return true;
        case 24:
        case 26: m_parse = parse::ground; return true;
        case 27:
            m_parse = parse::escape;
            m_between = 0;
            return true;
        default: return c < 32;
    }
}
void console_core::step(uint32_t c) {
    if (m_ended) return;
    // the ones that end with a bell, or with escape and a backslash
    if (m_parse == parse::osc || m_parse == parse::text) {
        if (c == 7 || c == 24 || c == 26 || c == 0x9C) {
            const bool done = m_parse == parse::osc && (c == 7 || c == 0x9C);
            m_parse = parse::ground;
            if (done) osc();
        } else if (c == 27) {
            m_parse = m_parse == parse::osc ? parse::osc_end : parse::text_end;
        } else if (m_parse == parse::osc) {
            if (m_text_size == 0 && c == 'P') {  // Linux's: a digit for which, and 6 for the color, and nothing after them
                m_parse = parse::linux_color;
                return;
            }
            if (m_text_size == 0 && c == 'R') {
                m_parse = parse::ground;
                reset_colors(-1);
                return;
            }
            // (one that's too long isn't one of ours)
            if (m_text_size < sizeof(m_text) - 1) m_text[m_text_size++] = char(c < 0x80 ? c : '?');
        }
        return;
    }
    if (m_parse == parse::osc_end || m_parse == parse::text_end) {
        const bool done = m_parse == parse::osc_end;
        m_parse = parse::ground;
        if (done) osc();
        if (c == '\\') return;
        m_parse = parse::escape;
        m_between = 0;
    }
    if (m_parse == parse::linux_color) {
        if (c >= 0x80 || digit(char(c)) < 0) {
            m_parse = parse::ground;
        } else {
            m_text[m_text_size++] = char(c);
            if (m_text_size < 7) return;
            m_parse = parse::ground;
            uint32_t rgb = 0;
            for (int i = 1; i < 7; ++i) rgb = rgb << 4 | uint32_t(digit(m_text[i]));
            set_color(uint32_t(digit(m_text[0])), rgb);
            return;
        }
    }
    if (c < 32 && control(c)) return;
    if (c >= 0x80 && c < 0xA0) {
        // 8-bit control codes are what escape and a letter are
        m_parse = parse::escape;
        m_between = 0;
        c -= 0x40;
    }
    switch (m_parse) {
        case parse::escape:
        case parse::escape_more: return escape(c);
        case parse::csi: return csi(c);
        default: break;
    }
    if (c < 32 || c == 127) c = symbol(uint8_t(c));
    if (c != 0) type(c);
}
void console_core::escape(uint32_t c) {
    if (c >= 0x20 && c <= 0x2F) {
        m_between = char(c);
        m_parse = parse::escape_more;
        return;
    }
    m_parse = parse::ground;
    if (m_between != 0) {
        const char b = m_between;
        m_between = 0;
        if (b == '(' || b == ')') {
            m_sets[b == '(' ? 0 : 1] = uint8_t(c == '0' || c == '2' ? '0' : c == 'A' ? 'A' : 'B');
        } else if (b == '#' && c == '8') {
            // a screen full of E, to line a tube up by
            const cell_type pen = m_pen;
            m_pen = cell_type{' ', 0, color_type(), color_type()};
            cell_type e = m_pen;
            e.character = 'E';
            m_top = 0;
            m_bottom = uint16_t(m_rows - 1);
            for (int y = 0; y < m_rows; ++y)
                for (int x = 0; x < m_columns; ++x) put(screen_row(y), x, e);
            damage(0, 0, m_columns - 1, m_rows - 1);
            m_pen = pen;
            go(0, 0);
        } else if (b == '%' && (c == 'G' || c == '8' || c == '@')) {
            // (choosing UTF-8 or not is for encoding() to say)
        }
        return;
    }
    switch (c) {
        case '[':
            m_parse = parse::csi;
            m_count = 0;
            m_colons = 0;
            m_prefix = m_between = 0;
            memset(m_params, 0, sizeof(m_params));
            break;
        case ']':
            m_parse = parse::osc;
            m_text_size = 0;
            break;
        case 'P':
        case 'X':
        case '^':
        case '_': m_parse = parse::text; break;
        case '7': save(); break;
        case '8': restore(); break;
        case 'D': line_down(); break;
        case 'E':
            m_x = 0;
            line_down();
            break;
        case 'M': line_up(); break;
        case 'H':
            if (m_x < sizeof(m_tabs) * 8) m_tabs[m_x >> 3] = uint8_t(m_tabs[m_x >> 3] | 1u << (m_x & 7));
            break;
        case 'Z': reply("\x1b[?6c", 5); break;
        case 'c': full_reset(); break;
        default: break;  // (= and > are for a keypad that there isn't)
    }
}
void console_core::csi(uint32_t c) {
    if (c >= '0' && c <= '9') {
        if (m_count == 0) m_count = 1;
        uint16_t& p = m_params[m_count - 1];
        p = uint16_t(p > 6552 ? 65535 : p * 10 + (c - '0'));
        return;
    }
    if (c == ';' || c == ':') {
        if (m_count == 0) m_count = 1;
        if (m_count < sizeof(m_params) / sizeof(m_params[0])) {
            if (c == ':') m_colons |= uint32_t(1) << m_count;
            m_params[m_count++] = 0;
        }
        return;
    }
    if (c >= '<' && c <= '?') {
        m_prefix = char(c);
        return;
    }
    if (c >= 0x20 && c <= 0x2F) {
        m_between = char(c);
        return;
    }
    m_parse = parse::ground;
    if (c < 0x40 || c > 0x7E) return;
    if (m_between != 0) {
        if (m_between == ' ' && c == 'q') {
            const int p = m_params[0];
            set_cursor(p >= 5 ? console_cursor::bar : p >= 3 ? console_cursor::underline : console_cursor::block, p == 0 || (p & 1) != 0);
        } else if (m_between == '!' && c == 'p') {
            soft_reset();
            damage_all();
        }
        return;
    }
    if (m_prefix != 0) {
        if (m_prefix == '?' && (c == 'h' || c == 'l'))
            for (int i = 0; i < m_count; ++i) mode(m_params[i] | 0x10000, c == 'h');
        if (m_prefix != '?' || (c != 'J' && c != 'K')) return;
    }
    const int n = param(0, 1), x = m_x, y = m_y;
    // (up and down stop at the margins, if they begin inside them)
    const int highest = y >= m_top ? m_top : 0, lowest = y <= m_bottom ? m_bottom : m_rows - 1;
    switch (c) {
        case '@': m_full = false; insert_cells(n); break;
        case 'A': go(x, y - n < highest ? highest : y - n); break;
        case 'B':
        case 'e': go(x, y + n > lowest ? lowest : y + n); break;
        case 'C':
        case 'a': go(x + n, y); break;
        case 'D': go(x - n, y); break;
        case 'E': go(0, y + n > lowest ? lowest : y + n); break;
        case 'F': go(0, y - n < highest ? highest : y - n); break;
        case 'G':
        case '`': go(n - 1, y); break;
        case 'H':
        case 'f': go_origin(param(1, 1) - 1, n - 1); break;
        case 'I': tab(n); break;
        case 'Z': tab(-n); break;
        case 'J':
            m_full = false;
            switch (m_params[0]) {
                case 0:
                    erase(y, x, m_columns - 1);
                    erase_rows(y + 1, m_rows - 1);
                    break;
                case 1:
                    erase_rows(0, y - 1);
                    erase(y, 0, x);
                    break;
                case 2:
                    erase_rows(0, m_rows - 1);
                    if (m_dialect == console_dialect::ansi_sys) go(0, 0);
                    break;
                case 3:
                    if (m_used != 0) {
                        forget_history();
                        damage_all();
                    }
                    break;
                default: break;
            }
            break;
        case 'K':
            m_full = false;
            if (m_params[0] == 0) erase(y, x, m_columns - 1);
            else if (m_params[0] == 1) erase(y, 0, x);
            else if (m_params[0] == 2) erase(y, 0, m_columns - 1);
            break;
        case 'L':
        case 'M':
            if (y < m_top || y > m_bottom) break;
            if (c == 'L') scroll_down(y, m_bottom, n);
            else if (y == 0 && m_bottom == m_rows - 1) {
                // (what's deleted doesn't go to the history)
                const int k = n > m_rows ? m_rows : n;
                for (int i = 0; i + k < m_rows; ++i) memcpy(screen_row(i), screen_row(i + k), stride());
                erase_rows(m_rows - k, m_rows - 1);
                damage(0, 0, m_columns - 1, m_rows - 1);
            } else scroll_up(y, m_bottom, n);
            go(0, y);
            break;
        case 'P': m_full = false; delete_cells(n); break;
        case 'S': scroll_up(m_top, m_bottom, n); break;
        case 'T': scroll_down(m_top, m_bottom, n); break;
        case 'X': m_full = false; erase(y, x, x + n > m_columns ? m_columns - 1 : x + n - 1); break;
        case 'b':
            if (m_last != 0) {
                // (it's been through the character set already)
                const uint8_t set = m_sets[m_set];
                m_sets[m_set] = 'B';
                const uint32_t most = uint32_t(m_columns) * m_rows;
                const uint32_t last = m_last;
                for (uint32_t i = 0; i < uint32_t(n) && i < most; ++i) type(last);
                m_sets[m_set] = set;
            }
            break;
        case 'c':
            if (m_params[0] == 0) reply("\x1b[?6c", 5);
            break;
        case 'd': go_origin(x, n - 1); break;
        case 'g':
            if (m_params[0] == 0 && m_x < sizeof(m_tabs) * 8) m_tabs[m_x >> 3] = uint8_t(m_tabs[m_x >> 3] & ~(1u << (m_x & 7)));
            else if (m_params[0] == 3) memset(m_tabs, 0, sizeof(m_tabs));
            break;
        case 'h':
        case 'l':
            for (int i = 0; i < m_count; ++i) mode(m_params[i], c == 'h');
            break;
        case 'm': pen(); break;
        case 'n':
            if (m_params[0] == 5) {
                reply("\x1b[0n", 4);
            } else if (m_params[0] == 6) {
                char text[20] = "\x1b[";
                char* p = number(text + 2, unsigned(m_y - (m_origin ? m_top : 0)) + 1u);
                *p++ = ';';
                p = number(p, unsigned(m_x) + 1u);
                *p++ = 'R';
                reply(text, size_t(p - text));
            }
            break;
        case 'r': {
            const int top = param(0, 1) - 1, bottom = param(1, m_rows) - 1;
            const int low = bottom >= m_rows ? m_rows - 1 : bottom;
            if (top >= low) break;
            m_top = uint16_t(top);
            m_bottom = uint16_t(low);
            go_origin(0, 0);
            break;
        }
        case 's': save(); break;
        case 'u': restore(); break;
        case 't':
            // PabloDraw's 24-bit colors: 0 for behind and 1 for the text, and then red, green and blue
            if (m_count == 4 && m_params[0] < 2) (m_params[0] == 0 ? m_pen.back : m_pen.fore) = fitted(uint32_t(m_params[1] & 255u) << 16 | uint32_t(m_params[2] & 255u) << 8 | (m_params[3] & 255u));
            break;
        default: break;
    }
}
void console_core::mode(int which, bool on) {
    switch (which) {
        case 4: m_insert = on; break;
        case 20: m_newline = on; break;
        case 0x10001: m_cursor_keys = on; break;
        case 0x10005:
            if (m_reverse == on) break;
            m_reverse = on;
            damage_all();
            break;
        case 0x10006:
            m_origin = on;
            go_origin(0, 0);
            break;
        case 0x10007:
            m_wrap = on;
            m_full = false;
            break;
        case 0x10019: m_shown = on; break;  // 25
        case 0x10021:                       // 33
            m_ice = on;
            damage_all();
            break;
        // The other screen, 47, 1047 and 1049. There isn't one, but what uses it gets one that's clear, and leaves one that is
        case 0x1002F:
        case 0x10417:
        case 0x10419: {
            if (on) save();
            const cell_type was = m_pen;
            m_pen = cell_type{' ', 0, color_type(), color_type()};
            erase_rows(0, m_rows - 1);
            m_pen = was;
            if (on) go(0, 0);
            else restore();
            break;
        }
        default: break;
    }
}
// a color, as it can be kept
console_core::color_type console_core::fitted(uint32_t rgb) const { return m_depth <= 8 ? color_type(color_kind::index, nearest(rgb)) : color_type(color_kind::rgb, rgb); }
void console_core::pen() {
    if (m_count == 0) m_count = 1;
    for (int i = 0; i < m_count; ++i) {
        const int p = m_params[i];
        // (what's after a colon says more about the one before)
        const bool more = i + 1 < m_count && (m_colons >> (i + 1) & 1u) != 0;
        int next = i;
        while (next + 1 < m_count && (m_colons >> (next + 1) & 1u) != 0) ++next;
        uint8_t& a = m_pen.attributes;
        if (p == 38 || p == 48) {
            color_type& to = p == 38 ? m_pen.fore : m_pen.back;
            const int kind = i + 1 < m_count ? m_params[i + 1] : 0, last = more ? next : m_count - 1;
            if (kind == 5 && i + 2 <= last) {
                const uint32_t index = m_params[i + 2] & 255u;
                to = m_depth == 4 && index >= 16 ? fitted(xterm_color(index)) : color_type(color_kind::index, index);
                next = more ? next : i + 2;
            } else if (kind == 2 && i + 4 <= last) {
                // (with colons there can be a color space first)
                const int at = more && next - i >= 5 ? i + 3 : i + 2;
                to = fitted(uint32_t(m_params[at] & 255u) << 16 | uint32_t(m_params[at + 1] & 255u) << 8 | (m_params[at + 2] & 255u));
                next = more ? next : i + 4;
            } else if (!more) {
                return;
            }
            i = next;
            continue;
        }
        const auto off = [&a](unsigned bits) { a = uint8_t(a & ~bits); };
        switch (p) {
            case 0: m_pen = cell_type{' ', 0, color_type(), color_type()}; break;
            case 1: a |= console_bold; break;
            case 2: a |= console_faint; break;
            case 3: a |= console_italic; break;
            case 4:
                if (more && m_params[i + 1] == 0) off(console_underline);
                else a |= console_underline;
                break;
            case 21: a |= console_underline; break;
            case 5:
            case 6: a |= console_blink; break;
            case 7: a |= console_inverse; break;
            case 8: a |= console_hidden; break;
            case 9: a |= console_strike; break;
            case 22: off(console_bold | console_faint); break;
            case 23: off(console_italic); break;
            case 24: off(console_underline); break;
            case 25: off(console_blink); break;
            case 27: off(console_inverse); break;
            case 28: off(console_hidden); break;
            case 29: off(console_strike); break;
            case 39: m_pen.fore = color_type(); break;
            case 49: m_pen.back = color_type(); break;
            default:
                if (p >= 30 && p <= 37) m_pen.fore = color_type(color_kind::index, uint32_t(p - 30));
                else if (p >= 40 && p <= 47) m_pen.back = color_type(color_kind::index, uint32_t(p - 40));
                else if (p >= 90 && p <= 97) m_pen.fore = color_type(color_kind::index, uint32_t(p - 90 + 8));
                else if (p >= 100 && p <= 107) m_pen.back = color_type(color_kind::index, uint32_t(p - 100 + 8));
                break;
        }
        i = next;
    }
}
void console_core::osc() {
    m_text[m_text_size] = 0;
    char* p = m_text;
    int which = 0, digits = 0;
    for (; *p >= '0' && *p <= '9' && digits < 5; ++p, ++digits) which = which * 10 + (*p - '0');
    if (digits == 0 || (*p != 0 && *p != ';')) return;
    const bool more = *p == ';';
    if (more) ++p;
    uint32_t rgb;
    const auto index = [&p]() {
        int v = 0, n = 0;
        for (; *p >= '0' && *p <= '9' && n < 4; ++p, ++n) v = v * 10 + (*p - '0');
        return n == 0 || v > 255 ? -1 : v;
    };
    if (which == 4) {
        const int i = index();
        if (i >= 0 && *p == ';' && parse_color(p + 1, &rgb)) set_color(uint32_t(i), rgb);
    } else if (which == 10 || which == 11) {
        if (parse_color(p, &rgb)) set_default(which == 10, rgb);
    } else if (which == 104) {
        const int i = more ? index() : -1;
        if (!more || i >= 0) reset_colors(i);
    }
}
uint32_t console_core::xterm_color(uint32_t index) {
    if (index < 16) {
        // a PC's, which count from blue where these count from red
        gfx::rgb_pixel<24> c;
        (void)gfx::ega_palette<gfx::rgb_pixel<24>>().map(gfx::indexed_pixel<4>(uint8_t((index & 10u) | (index & 1u) << 2 | (index >> 2 & 1u))), &c);
        return uint32_t(c.channel<channel_name::R>()) << 16 | uint32_t(c.channel<channel_name::G>()) << 8 | uint32_t(c.channel<channel_name::B>());
    }
    if (index >= 232) return (index - 232u) * 0x0A0A0Au + 0x080808u;
    index -= 16;
    const auto level = [](uint32_t v) { return v == 0 ? 0u : v * 40u + 55u; };
    return level(index / 36u) << 16 | level(index / 6u % 6u) << 8 | level(index % 6u);
}
size_t console_core::key(const event& e, uint8_t (&out)[16]) const {
    size_t n = 0;
    const bool shift = (e.modifiers & modifier_shift) != 0, alt = (e.modifiers & modifier_alt) != 0, control = (e.modifiers & modifier_control) != 0;
    const unsigned held = 1u + (shift ? 1u : 0u) + (alt ? 2u : 0u) + (control ? 4u : 0u);
    char text[16];
    char* p = text;
    const auto done = [&]() {
        // (the codes are ASCII, but they still have to be in its encoding)
        for (const char* c = text; c != p; ++c) {
            size_t size = sizeof(out) - n;
            if (m_encoding->from_utf32(int32_t(uint8_t(*c)), out + n, &size) != gfx::text_result::success) return size_t(0);
            n += size;
        }
        return n;
    };
    const auto letter = [&](char c, bool other) {  // ESC [ A, or ESC [ 1 ; 5 A
        *p++ = '\x1b';
        *p++ = held == 1 && other ? 'O' : '[';
        if (held != 1) {
            *p++ = '1';
            *p++ = ';';
            p = number(p, held);
        }
        *p++ = c;
        return done();
    };
    const auto numbered = [&](unsigned v) {  // ESC [ 5 ~, or ESC [ 5 ; 2 ~
        *p++ = '\x1b';
        *p++ = '[';
        p = number(p, v);
        if (held != 1) {
            *p++ = ';';
            p = number(p, held);
        }
        *p++ = '~';
        return done();
    };
    switch (e.key) {
        case key_code::up: return letter('A', m_cursor_keys);
        case key_code::down: return letter('B', m_cursor_keys);
        case key_code::right: return letter('C', m_cursor_keys);
        case key_code::left: return letter('D', m_cursor_keys);
        case key_code::home: return letter('H', m_cursor_keys);
        case key_code::end: return letter('F', m_cursor_keys);
        case key_code::insert: return numbered(2);
        case key_code::del: return numbered(3);
        case key_code::page_up: return numbered(5);
        case key_code::page_down: return numbered(6);
        case key_code::escape: *p++ = '\x1b'; return done();
        case key_code::enter:
            *p++ = '\r';
            if (m_newline) *p++ = '\n';
            return done();
        case key_code::backspace:
            if (alt) *p++ = '\x1b';
            *p++ = m_dialect == console_dialect::ansi_sys ? '\b' : '\x7f';
            return done();
        case key_code::tab:
            if (shift) {
                *p++ = '\x1b';
                *p++ = '[';
                *p++ = 'Z';
            } else {
                *p++ = '\t';
            }
            return done();
        case key_code::character: {
            uint32_t c = e.character;
            if (c == 0) return 0;
            const bool typed = control && alt;  // (AltGr)
            if (control && !typed) {
                if (c >= 'a' && c <= 'z') c -= 32;
                if (c >= '@' && c <= '_') c &= 31u;
                else if (c == ' ' || c == '2') c = 0;
                else if (c == '?') c = 127;
                else if (c == '/') c = 31;
            }
            if (alt && !typed) {
                *p++ = '\x1b';
                if (done() == 0) return 0;
            }
            size_t size = sizeof(out) - n;
            if (m_encoding->from_utf32(int32_t(c), out + n, &size) != gfx::text_result::success) return 0;
            return n + size;
        }
        default: break;
    }
    if (e.key >= key_code::f1 && e.key <= key_code::f12) {
        static const uint8_t after[8] = {15, 17, 18, 19, 20, 21, 23, 24};
        const int i = int(e.key) - int(key_code::f1);
        return i < 4 ? letter(char('P' + i), true) : numbered(after[i - 4]);
    }
    return 0;
}

// ---- what it's drawn with ----
bool console_font::measure(const font& value, fixed24_8 at) {
    gfx::font_metrics m;
    gfx::font_glyph g;
    face = nullptr;
    if (at.raw <= 0 || value.metrics(at, &m) != uix_result::success || value.glyph(at, 'M', 0, &g) != uix_result::success) return false;
    width = (g.advance.raw + 128) >> 8;
    height = (m.ascent.raw + m.descent.raw + 128) >> 8;
    ascent = (m.ascent.raw + 128) >> 8;
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    face = &value;
    size = at;
    return true;
}
bool console_font::fit(const font& value, int columns, int rows, int room_width, int room_height) {
    const auto fits = [&](fixed24_8 at) { return measure(value, at) && int32_t(width) * columns <= room_width && int32_t(height) * rows <= room_height; };
    // the biggest of its own sizes, if it has any
    fixed24_8 best;
    for (size_t i = 0; i < value.sizes(); ++i) {
        const fixed24_8 s = value.size_at(i);
        if (s > best && fits(s)) best = s;
    }
    // or of any
    if (best.raw == 0) {
        int low = 1, high = room_height / rows + 1;
        while (low < high) {
            const int middle = (low + high + 1) / 2;
            if (fits(fixed24_8(int32_t(middle)))) low = middle;
            else high = middle - 1;
        }
        best = fixed24_8(int32_t(low));
    }
    return measure(value, best);
}
uix_result console_layout::layout(const text_info& info, const srect16& bounds, gfx::text_glyph_callback callback, void* state) const {
    (void)bounds;
    for (int i = from; i < to; ++i) {
        uint32_t c;
        memcpy(&c, line + size_t(i) * 4, 4);
        c &= k_character;
        if (c <= ' ' || (shapes && console_has_shape(c))) continue;
        gfx::text_glyph g{};
        const uix_result r = cache != nullptr ? cache->glyph(*info.text_font, cells->size, int32_t(c), 0, &g.glyph) : info.text_font->glyph(cells->size, int32_t(c), 0, &g.glyph);
        if (r != uix_result::success) return r;
        g.codepoint = int32_t(c);
        g.position = size_t(i);
        g.turned = rotation::none;
        // (in the middle, if it's narrower or wider than its place)
        g.location = spoint16(int16_t(x + i * cells->width + (cells->width - ((g.glyph.advance.raw + 128) >> 8)) / 2 + g.glyph.offset.x), int16_t(y + cells->ascent + g.glyph.offset.y));
        const uix_result done = callback(g, state);
        if (done != uix_result::success) return done;
    }
    return uix_result::success;
}
uix_result console_layout::measure(const text_info& info, const srect16& bounds, srect16* out_area, fixed24_8* out_font_size) const {
    (void)info, (void)bounds;
    if (out_area == nullptr) return uix_result::invalid_argument;
    *out_area = srect16(int16_t(x + from * cells->width), int16_t(y), int16_t(x + to * cells->width - 1), int16_t(y + cells->height - 1));
    if (out_font_size != nullptr) *out_font_size = cells->size;
    return uix_result::success;
}
bool console_has_shape(uint32_t c) {
    if (c < 0x2500) return false;
    return c < 0x2580 ? k_boxes[c - 0x2500] != 0 : c < 0x25A0 || (c >= 0x1FB00 && c < 0x1FB3C);
}
bool console_shape(uint32_t c, int w, int h, console_shape_callback callback, void* state) {
    if (!console_has_shape(c)) return false;
    const auto fill = [&](int x1, int y1, int x2, int y2, uint8_t alpha = 255) {
        x1 = x1 < 0 ? 0 : x1;
        y1 = y1 < 0 ? 0 : y1;
        x2 = x2 >= w ? w - 1 : x2;
        y2 = y2 >= h ? h - 1 : y2;
        if (x2 >= x1 && y2 >= y1) callback(x1, y1, x2, y2, alpha, state);
    };
    if (c >= 0x1FB00) {
        // two by three blocks. The ones that there are characters for already are left out
        int bits = int(c - 0x1FB00) + 1;
        if (bits >= 21) ++bits;
        if (bits >= 42) ++bits;
        for (int i = 0; i < 6; ++i)
            if (bits >> i & 1) fill(i % 2 ? w / 2 : 0, h * (i / 2) / 3, i % 2 ? w - 1 : w / 2 - 1, h * (i / 2 + 1) / 3 - 1);
        return true;
    }
    if (c >= 0x2580) {
        const int half_x = w / 2, half_y = h / 2;
        const auto eighth = [](int size, int n) {
            const int v = (size * n + 4) / 8;
            return v < 1 ? 1 : v;
        };
        if (c == 0x2580) fill(0, 0, w - 1, half_y - 1);
        else if (c == 0x2584) fill(0, half_y, w - 1, h - 1);
        else if (c <= 0x2588) fill(0, h - eighth(h, int(c - 0x2580)), w - 1, h - 1);
        else if (c == 0x258C) fill(0, 0, half_x - 1, h - 1);
        else if (c <= 0x258F) fill(0, 0, eighth(w, int(0x2590 - c)) - 1, h - 1);
        else if (c == 0x2590) fill(half_x, 0, w - 1, h - 1);
        else if (c <= 0x2593) fill(0, 0, w - 1, h - 1, uint8_t(64u * (c - 0x2590)));
        else if (c == 0x2594) fill(0, 0, w - 1, eighth(h, 1) - 1);
        else if (c == 0x2595) fill(w - eighth(w, 1), 0, w - 1, h - 1);
        else {
            // quarters: 1 for the upper left, 2 upper right, 4 lower left and 8 lower right
            static const uint8_t quarters[10] = {4, 8, 1, 13, 9, 7, 11, 2, 6, 14};
            const int q = quarters[c - 0x2596];
            if (q & 1) fill(0, 0, half_x - 1, half_y - 1);
            if (q & 2) fill(half_x, 0, w - 1, half_y - 1);
            if (q & 4) fill(0, half_y, half_x - 1, h - 1);
            if (q & 8) fill(half_x, half_y, w - 1, h - 1);
        }
        return true;
    }
    // Lines, out from the middle. They're worked out as if each went up, and turned
    const uint8_t arms = k_boxes[c - 0x2500];
    const int least = w < h ? w : h, light = least < 12 ? 1 : (least + 4) / 10, heavy = light * 2 + (light == 1 ? 1 : 0);
    // (a double line's two are as far apart as they're wide, or 1 pixel)
    const int apart = light, cx = (w - light) / 2, cy = (h - light) / 2;
    const auto arm = [arms](int i) { return arms >> (i & 3) * 2 & 3; };
    for (int i = 0; i < 4; ++i) {
        const int kind = arm(i), across = arm(i + 1), other = arm(i + 3), opposite = arm(i + 2);
        if (kind == 0) continue;
        // From the edge in to so far past the light line in the middle, toward the opposite edge, for a line that's off to one side of it.
        // "side" is -1 for the side that arm i + 3 is on, and 1 for i + 1
        const auto line = [&](int from, int thick, int past) {
            // from: how far to the i + 1 side of the middle line's edge it begins
            switch (i) {
                case 0: return fill(cx + from, 0, cx + from + thick - 1, cy + light - 1 + past);
                case 1: return fill(cx - past, cy + from, w - 1, cy + from + thick - 1);
                case 2: return fill(cx + light - from - thick, cy - past, cx + light - from - 1, h - 1);
                default: return fill(0, cy + light - from - thick, cx + light - 1 + past, cy + light - from - 1);
            }
        };
        if (kind != 3) {
            const int thick = kind == 2 ? heavy : light, from = -((thick - light) / 2) - (i >= 2 ? (thick - light) % 2 : 0);
            int past = 0;
            if (across == 3 || other == 3) {
                // to the nearer of the two lines if they go by, or to the further one at a corner
                past = across == 3 && other == 3 ? (opposite != 0 ? 0 : -apart) : apart;
            } else if (across == 2 || other == 2) {
                past = (heavy - light + 1) / 2;
            }
            line(from, thick, past);
            continue;
        }
        for (int side = -1; side <= 1; side += 2) {
            const int near = side < 0 ? other : across, far = side < 0 ? across : other;
            // up to the line that turns off at this side, or round the outside of a corner
            const int past = near == 3 ? -apart : near != 0 || opposite != 0 ? 0 : far == 3 ? apart : 0;
            line(side * apart, light, past);
        }
    }
    return true;
}
}  // namespace helpers
}  // namespace uix
