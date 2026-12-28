#include <string.h>

#include <uix_text_box.hpp>

namespace uix {
namespace helpers {
// ---- where it's kept ----
void text_store::release() {
    if (m_owned && m_data != nullptr) gfx::deallocate_array(*m_alloc, m_data, m_capacity);
    m_data = nullptr;
    m_size = m_capacity = 0;
}
void text_store::use(char* data, size_t capacity, const text_encoder& encoding) {
    release();
    m_owned = false;
    m_end = uint8_t(encoding.min_length());
    m_data = data;
    m_capacity = data != nullptr ? capacity : 0;
    if (m_capacity < m_end) {
        m_data = nullptr;
        m_capacity = 0;
        return;
    }
    // (there may be no terminator)
    const size_t most = (m_capacity / m_end - 1) * m_end;
    while (m_size < most) {
        bool end = true;
        for (size_t i = 0; i < m_end; ++i) end = end && m_data[m_size + i] == 0;
        if (end) break;
        m_size += m_end;
    }
    // (nor all of the last character)
    for (size_t at = 0; at < m_size;) {
        int32_t c;
        size_t n = m_size - at;
        if (encoding.to_utf32(m_data + at, &c, &n) == gfx::text_result::incomplete) {
            m_size = at;
            break;
        }
        at += n != 0 ? n : m_end;
    }
    memset(m_data + m_size, 0, m_end);
}
void text_store::grow(allocator* alloc) {
    release();
    m_owned = true;
    m_alloc = alloc;
}
void text_store::take(text_store& from) {
    release();
    m_alloc = from.m_alloc;
    m_data = from.m_data;
    m_size = from.m_size;
    m_capacity = from.m_capacity;
    m_end = from.m_end;
    m_owned = from.m_owned;
    from.m_data = nullptr;
    from.m_size = from.m_capacity = 0;
}
void text_store::encoding(const text_encoder& value) {
    const uint8_t was = m_end;
    m_end = uint8_t(value.min_length());
    if (m_data == nullptr || m_end <= was) return;
    // (a longer terminator)
    m_size -= m_size % m_end;
    if (m_size + m_end > m_capacity && !reserve(m_size)) m_size = m_capacity < m_end ? 0 : (m_capacity / m_end - 1) * m_end;
    if (m_size + m_end <= m_capacity) memset(m_data + m_size, 0, m_end);
}
bool text_store::reserve(size_t size) {
    if (size > size_t(-1) / 2 - m_end) return false;
    const size_t need = size + m_end;
    if (need <= m_capacity) return true;
    if (!m_owned) return false;
    // half as much again, or only what's needed if there isn't that
    size_t to = need + need / 2;
    if (to < 32) to = 32;
    char* p = gfx::reallocate_array(*m_alloc, m_data, m_capacity, to);
    if (p == nullptr) p = gfx::reallocate_array(*m_alloc, m_data, m_capacity, to = need);
    if (p == nullptr) return false;
    if (m_data == nullptr) memset(p, 0, m_end);
    m_data = p;
    m_capacity = to;
    return true;
}
bool text_store::replace(size_t at, size_t removed, const void* bytes, size_t count) {
    if (count == 0 && removed == 0) return true;
    if (!reserve(m_size - removed + count)) return false;
    memmove(m_data + at + count, m_data + at + removed, m_size - at - removed);
    if (count != 0) memcpy(m_data + at, bytes, count);
    m_size = m_size - removed + count;
    memset(m_data + m_size, 0, m_end);
    return true;
}
gfx::text_result mask_encoder::to_utf32(const void* in, int32_t* out_codepoint, size_t* in_out_length) const {
    const gfx::text_result r = from->to_utf32(in, out_codepoint, in_out_length);
    if (r == gfx::text_result::success && *out_codepoint >= 0x20) *out_codepoint = mask;
    return r;
}

// ---- editing it ----
namespace {
bool newline(int32_t c) { return c >= '\n' && c <= '\r'; }
bool space(int32_t c) { return c <= ' ' || c == 0xA0 || c == 0x3000; }
}  // namespace

text_editor::text_editor(allocator& alloc)
    : m_store(alloc), m_encoding(&text_encoding::utf8), m_layout(gfx::text_justify::top_left, gfx::text_wrap::none), m_font(nullptr), m_size(16), m_accepted(nullptr), m_most(0), m_caret(0), m_from(0), m_before(false),
      m_multiline(false), m_dirty(true), m_moved(false), m_wanted_x(-1), m_width(1), m_count(1), m_widest(0), m_high(1), m_line(), m_top() {}
void text_editor::encoding(const text_encoder& value) {
    m_encoding = m_mask.from = &value;
    m_store.encoding(value);
    loaded();
}
void text_editor::width(int value) {
    if (value < 1) value = 1;
    if (value == m_width) return;
    m_width = int16_t(value);
    m_dirty = true;
}
void text_editor::loaded() {
    m_caret = m_from = m_store.size();
    m_before = false;
    m_wanted_x = -1;
    m_dirty = true;
}
text_info text_editor::info(size_t from) const {
    text_info i;
    i.text = m_store.data() != nullptr ? m_store.data() + from : nullptr;
    i.text_byte_count = m_store.size() - from;
    i.text_font = m_font;
    i.font_size = m_size;
    i.encoding = m_mask.mask != 0 ? &m_mask : m_encoding;
    return i;
}
text_info text_editor::info(const text_line& line) const {
    text_info i = info(line.start);
    i.text_byte_count = line.end - line.start;
    return i;
}
text_line text_editor::shifted(const text_line& line) const {
    text_line l = line;
    l.start = 0;
    l.end -= line.start;
    l.next -= line.start;
    l.left = fixed24_8();
    return l;
}
void text_editor::fit() {
    if (m_font == nullptr) return;
    if (!m_dirty) return find_caret();
    m_dirty = false;
    gfx::font_metrics m;
    m_high = 1;
    if (m_font->metrics(m_size, &m) == uix_result::success) {
        // (whole pixels, so that a line's in the same place whichever is drawn first)
        const int32_t cell = m.ascent.raw + m.descent.raw, high = m.line_advance.raw > cell ? m.line_advance.raw : cell;
        m_high = (high + 255) >> 8;
        if (m_high < 1) m_high = 1;
    }
    m_count = 1;
    m_widest = 0;
    m_line = m_top = text_line{};
    (void)m_layout.lines(info(), room(), [](const text_line& l, void* s) {
        text_editor& e = *(text_editor*)s;
        e.m_count = l.index + 1;
        const int32_t w = (l.width.raw + 255) >> 8;
        if (w > e.m_widest) e.m_widest = w;
        if (l.index == 0) e.m_top = e.m_line = l;
        return uix_result::success;
    }, this);
    m_moved = true;
    find_caret();
}
void text_editor::find_caret() {
    if (!m_moved) return;
    m_moved = false;
    const text_line from = m_line.start < m_caret ? m_line : text_line{};
    text_line found{};
    search(from, [&](const text_line& l) {
        found = l;
        return l.more && m_caret >= l.next && !(m_before && m_caret == l.next);
    });
    m_line = found;
    // (spaces at the end aren't in a line's width, and the caret has to be able to get there)
    if (m_layout.wrap != gfx::text_wrap::none) return;
    const int32_t x = offset(m_line, m_caret);
    if (x > m_widest) m_widest = x;
}
bool text_editor::line(size_t index, text_line* out_line, bool keep) {
    fit();
    if (m_font == nullptr || index >= m_count) return false;
    // from the nearest one before it that's known
    text_line from{};
    if (m_top.index <= index) from = m_top;
    if (m_line.index <= index && m_line.index > from.index) from = m_line;
    search(from, [&](const text_line& l) {
        *out_line = l;
        return l.index < index;
    });
    if (out_line->index != index) return false;
    if (keep) m_top = *out_line;
    return true;
}
int32_t text_editor::offset(const text_line& line, size_t position) const {
    fixed24_8 x;
    if (m_font == nullptr || position <= line.start || m_layout.offset_at(info(line.start), room(), shifted(line), position - line.start, &x) != uix_result::success) return 0;
    return (x.raw + 128) >> 8;
}
size_t text_editor::next(size_t at) const {
    if (at >= m_store.size()) return m_store.size();
    int32_t c;
    size_t n = m_encoding->next(m_store.data() + at, m_store.size() - at, &c);
    if (c == '\r' && at + n < m_store.size()) {
        const size_t more = m_encoding->next(m_store.data() + at + n, m_store.size() - at - n, &c);
        if (c == '\n') n += more;
    }
    return at + n;
}
size_t text_editor::previous(size_t at) const {
    if (at == 0) return 0;
    const auto back = [this](size_t from, int32_t* out_codepoint) {
        const size_t least = m_encoding->min_length();
        // the longest character that ends here
        for (size_t n = m_encoding->max_length(); n > least; n -= least) {
            if (n > from) continue;
            size_t used = n;
            if (m_encoding->to_utf32(m_store.data() + from - n, out_codepoint, &used) == gfx::text_result::success && used == n) return from - n;
        }
        const size_t n = from < least ? from : least;
        (void)m_encoding->next(m_store.data() + from - n, n, out_codepoint);
        return from - n;
    };
    int32_t c = 0, d = 0;
    const size_t to = back(at, &c);
    if (c == '\n' && to != 0) {
        const size_t before = back(to, &d);
        if (d == '\r') return before;
    }
    return to;
}
size_t text_editor::snap(size_t at) const {
    if (at >= m_store.size()) return m_store.size();
    // (from far enough back to be sure of where the characters are)
    size_t p = at;
    for (int i = 0; i < 4 && p != 0; ++i) p = previous(p);
    if (m_encoding->max_length() == m_encoding->min_length()) p = at - at % m_encoding->min_length();
    if (p > at) p = 0;
    for (;;) {
        const size_t n = next(p);
        if (n > at || n == p) return p;
        p = n;
    }
}
void text_editor::move(size_t to, bool selecting, bool before) {
    m_caret = to;
    if (!selecting) m_from = to;
    m_before = before;
    m_wanted_x = -1;
    m_moved = true;
}
void text_editor::point(int32_t index, int32_t x, bool selecting) {
    text_line l;
    if (!line(index < 0 ? 0 : size_t(index), &l)) return;
    size_t at = l.end - l.start;
    (void)m_layout.position_at(info(l.start), room(), shifted(l), fixed24_8(x < 0 ? int32_t(0) : x), &at);
    at += l.start;
    // (the end of a line that's broken in a word is the start of the next as well)
    move(at, selecting, l.more && at == l.next);
}
bool text_editor::move_lines(int32_t by, bool selecting) {
    fit();
    const int32_t from = int32_t(m_line.index), last = int32_t(m_count) - 1;
    const int32_t to = from + by < 0 ? 0 : from + by > last ? last : from + by;
    if (to == from) return false;
    const int32_t x = m_wanted_x >= 0 ? m_wanted_x : offset(m_line, m_caret);
    point(to, x, selecting);
    m_wanted_x = x;
    return true;
}
size_t text_editor::word(size_t at, bool forward) const {
    if (m_mask.mask != 0) return forward ? m_store.size() : 0;  // (it doesn't say where a password's words are)
    const auto at_space = [this](size_t p) {
        int32_t c = 0;
        (void)m_encoding->next(m_store.data() + p, m_store.size() - p, &c);
        return space(c);
    };
    if (forward) {
        while (at < m_store.size() && !at_space(at)) at = next(at);
        while (at < m_store.size() && at_space(at)) at = next(at);
        return at;
    }
    while (at != 0 && at_space(previous(at))) at = previous(at);
    while (at != 0 && !at_space(previous(at))) at = previous(at);
    return at;
}
bool text_editor::accepts(int32_t codepoint) const {
    if (newline(codepoint)) return m_multiline;
    if (codepoint < 0x20 && codepoint != '\t') return false;
    if (m_accepted == nullptr) return true;
    const size_t size = strlen(m_accepted);
    for (size_t at = 0; at < size;) {
        int32_t c;
        at += text_encoding::utf8.next(m_accepted + at, size - at, &c);
        if (c == codepoint) return true;
    }
    return false;
}
uix_result text_editor::insert(const void* bytes, size_t count, bool* out_changed) {
    *out_changed = false;
    const char* const p = (const char*)bytes;
    const size_t from = first(), removed = last() - from;
    size_t left = size_t(-1);
    if (m_most != 0) {
        const size_t have = m_store.size() == 0 ? 0 : m_encoding->length(m_store.data(), m_store.size()) - m_encoding->length(m_store.data() + from, removed);
        left = have < m_most ? m_most - have : 0;
    }
    // how much of it there is
    const auto each = [&](const auto& take) {
        size_t room = left;
        for (size_t at = 0; at < count && room != 0;) {
            int32_t c;
            const size_t n = m_encoding->next(p + at, count - at, &c);
            if (n == 0) break;
            if (accepts(c)) {
                take(at, n);
                --room;
            }
            at += n;
        }
    };
    size_t total = 0;
    each([&](size_t, size_t n) { total += n; });
    if (total == 0) return uix_result::success;  // (and what's selected stays)
    if (!m_store.reserve(m_store.size() - removed + total)) return uix_result::out_of_memory;
    (void)m_store.replace(from, removed, nullptr, 0);
    size_t to = from, run = 0, run_size = 0;
    const auto put = [&]() {
        (void)m_store.replace(to, 0, p + run, run_size);
        to += run_size;
        run_size = 0;
    };
    each([&](size_t at, size_t n) {
        if (run_size != 0 && run + run_size != at) put();
        if (run_size == 0) run = at;
        run_size += n;
    });
    put();
    move(to, false);
    m_dirty = true;
    *out_changed = true;
    return uix_result::success;
}
uix_result text_editor::set(const void* bytes, size_t count) {
    if (bytes == nullptr) count = 0;
    // (it may be a part of what's here)
    const char* const p = (const char*)bytes;
    if (count != 0 && m_store.data() != nullptr && p >= m_store.data() && p <= m_store.data() + m_store.size()) {
        const size_t at = size_t(p - m_store.data());
        if (at + count > m_store.size()) count = m_store.size() - at;
        (void)m_store.replace(at + count, m_store.size() - at - count, nullptr, 0);
        (void)m_store.replace(0, at, nullptr, 0);
    } else if (!m_store.replace(0, m_store.size(), bytes, count)) {
        return uix_result::out_of_memory;
    }
    loaded();
    return uix_result::success;
}
bool text_editor::erase(size_t from, size_t to) {
    if (to <= from) return false;
    (void)m_store.replace(from, to - from, nullptr, 0);
    move(from, false);
    m_dirty = true;
    return true;
}
bool text_editor::key(const event& e, int32_t page, bool read_only, bool* out_changed) {
    const bool shift = (e.modifiers & modifier_shift) != 0, control = (e.modifiers & modifier_control) != 0;
    // Something that's at an end already isn't used, so that it can move the focus, unless it's a key that's held down
    const auto go = [&](size_t to) {
        if (!shift && selected() && !control && (e.key == key_code::left || e.key == key_code::right)) to = e.key == key_code::left ? first() : last();
        else if (to == m_caret && !selected()) return e.repeat || shift;
        move(to, shift);
        return true;
    };
    switch (e.key) {
        case key_code::left: return go(control ? word(m_caret, false) : previous(m_caret));
        case key_code::right: return go(control ? word(m_caret, true) : next(m_caret));
        case key_code::up: return move_lines(-1, shift) || (e.repeat && m_multiline);
        case key_code::down: return move_lines(1, shift) || (e.repeat && m_multiline);
        case key_code::page_up: return move_lines(-page, shift) || m_multiline;
        case key_code::page_down: return move_lines(page, shift) || m_multiline;
        case key_code::home:
            fit();
            move(control || m_font == nullptr ? 0 : m_line.start, shift);
            return true;
        case key_code::end:
            fit();
            if (control || m_font == nullptr) move(m_store.size(), shift);
            else move(m_line.end, shift, m_line.more && m_line.end == m_line.next);
            return true;
        case key_code::backspace:
        case key_code::del: {
            if (read_only) return false;
            const bool back = e.key == key_code::backspace;
            if (selected()) *out_changed = erase(first(), last());
            else if (back) *out_changed = erase(control ? word(m_caret, false) : previous(m_caret), m_caret);
            else *out_changed = erase(m_caret, control ? word(m_caret, true) : next(m_caret));
            return true;
        }
        case key_code::enter:
        case key_code::character: {
            if (e.key == key_code::enter && !m_multiline) return false;
            if (e.key == key_code::character && (control || (e.modifiers & (modifier_alt | modifier_gui)) != 0) && e.character < 0x80) {
                // (with both it's a key of some keyboards: AltGr)
                const bool typed = control && (e.modifiers & modifier_alt) != 0;
                if (control && !typed && (e.character == 'a' || e.character == 'A')) {
                    m_from = 0;
                    move(m_store.size(), true);
                    return true;
                }
                if (!typed) return false;
            }
            if (read_only) return false;
            char bytes[8];
            size_t n = sizeof(bytes);
            const int32_t c = e.key == key_code::enter ? int32_t('\n') : int32_t(e.character);
            if (c == 0 || m_encoding->from_utf32(c, bytes, &n) != gfx::text_result::success) return c != 0;
            (void)insert(bytes, n, out_changed);
            return true;
        }
        default: return false;
    }
}
}  // namespace helpers
}  // namespace uix
