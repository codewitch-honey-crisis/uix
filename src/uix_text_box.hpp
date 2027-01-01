#ifndef UIX_TEXT_BOX_HPP
#define UIX_TEXT_BOX_HPP
/// @file uix_text_box.hpp
/// Text that can be edited.
#include "uix_scroll.hpp"

namespace uix {
namespace helpers {
// Text that changes: in a buffer that it's given, or in one that grows. There's always a terminator after it, as long as its
// encoding's shortest character
class text_store final {
    allocator* m_alloc;
    char* m_data;
    size_t m_size, m_capacity;
    uint8_t m_end;  // the terminator's length
    bool m_owned;

    void release();

   public:
    explicit text_store(allocator& alloc) : m_alloc(&alloc), m_data(nullptr), m_size(0), m_capacity(0), m_end(1), m_owned(true) {}
    text_store(const text_store&) = delete;
    text_store& operator=(const text_store&) = delete;
    ~text_store() { release(); }
    const char* data() const { return m_data; }
    size_t size() const { return m_size; }
    size_t capacity() const { return m_capacity; }
    bool owned() const { return m_owned; }
    void use(char* data, size_t capacity, const text_encoder& encoding);
    void grow(allocator* alloc);
    void take(text_store& from);
    bool reserve(size_t size);
    // puts something in place of something else. false if there's no room for it, and nothing's changed then
    bool replace(size_t at, size_t removed, const void* bytes, size_t count);
    void encoding(const text_encoder& value);
};
// Another encoding, with every character decoded as the same one. So a password is laid out, and drawn, as what hides it, and
// its positions are still its own
class mask_encoder final : public text_encoder {
   public:
    const text_encoder* from;
    int32_t mask;
    mask_encoder() : from(&text_encoding::utf8), mask(0) {}
    gfx::text_result to_utf32(const void* in, int32_t* out_codepoint, size_t* in_out_length) const override;
    gfx::text_result from_utf32(int32_t codepoint, void* out, size_t* in_out_length) const override { return from->from_utf32(codepoint, out, in_out_length); }
    size_t sequence_length(const void* in) const override { return from->sequence_length(in); }
    size_t min_length() const override { return from->min_length(); }
    size_t max_length() const override { return from->max_length(); }
    const char* name() const override { return from->name(); }
};
// The text in a text_box, its caret, its selection and where its lines are, whatever it's drawn on
class text_editor final {
    text_store m_store;
    mask_encoder m_mask;
    const text_encoder* m_encoding;
    default_text_layout m_layout;
    const uix::font* m_font;
    fixed24_8 m_size;
    const char* m_accepted;
    size_t m_most;           // characters, or 0
    size_t m_caret, m_from;  // and where the selection was begun: the same if there's none
    bool m_before;           // the caret's at the end of a line that was broken there, and not at the start of the next
    bool m_multiline;
    bool m_dirty;            // it has to be measured
    bool m_moved;            // only the caret has
    int32_t m_wanted_x;      // where up and down go to, or -1
    int16_t m_width;         // to lay it out in
    // what's been measured
    size_t m_count;
    int32_t m_widest, m_high;
    text_line m_line;        // the caret's
    text_line m_top;         // one that's been found, to begin from

    text_info info(size_t from = 0) const;
    srect16 room() const { return srect16(0, 0, int16_t(m_width - 1), 255); }
    bool accepts(int32_t codepoint) const;
    size_t word(size_t at, bool forward) const;
    void move(size_t to, bool selecting, bool before = false);
    bool move_lines(int32_t by, bool selecting);
    text_line shifted(const text_line& line) const;
    // goes over the lines from one that's known: visit(line) says whether to go on
    template <typename Visit>
    void search(const text_line& from, const Visit& visit) const {
        struct pass final {
            const Visit& visit;
            const text_line& from;
        } p{visit, from};
        (void)m_layout.lines(info(from.start), room(), [](const text_line& l, void* s) {
            const pass& q = *(const pass*)s;
            text_line at = l;
            at.index += q.from.index;
            at.start += q.from.start;
            at.end += q.from.start;
            at.next += q.from.start;
            return q.visit(at) ? uix_result::success : uix_result::canceled;
        }, &p);
    }
    void find_caret();

   public:
    explicit text_editor(allocator& alloc);
    text_store& store() { return m_store; }
    const text_store& store() const { return m_store; }
    const text_encoder& encoding() const { return *m_encoding; }
    void encoding(const text_encoder& value);
    const uix::font* font() const { return m_font; }
    fixed24_8 size() const { return m_size; }
    uix::text_wrap wrap() const { return m_layout.wrap; }
    int32_t mask() const { return m_mask.mask; }
    bool multiline() const { return m_multiline; }
    size_t most() const { return m_most; }
    const char* accepted() const { return m_accepted; }
    void font(const uix::font& value) { m_font = &value, m_dirty = true; }
    void size(fixed24_8 value) { m_size = value.raw < 256 ? fixed24_8(1) : value, m_dirty = true; }
    void wrap(uix::text_wrap value) { m_layout.wrap = value, m_dirty = true; }
    void cache(text_layout_cache* value) { m_layout.cache = value; }
    void mask(int32_t value) { m_mask.mask = value, m_dirty = true; }
    void multiline(bool value) { m_multiline = value, m_dirty = true; }
    void most(size_t value) { m_most = value; }
    void accepted(const char* value) { m_accepted = value; }
    void width(int value);
    void dirty() { m_dirty = true; }
    void loaded();  // the store has other text in it

    // measures it, if that's to do
    void fit();
    size_t lines() { return fit(), m_count; }
    int32_t widest() { return fit(), m_widest; }
    int32_t line_height() { return fit(), m_high; }
    const text_line& caret_line() { return fit(), m_line; }
    // where the caret is along its line, before it's justified
    int32_t caret_x() { return fit(), offset(m_line, m_caret); }
    // a line. false if there aren't that many. To keep it is to look for others from there, the next time
    bool line(size_t index, text_line* out_line, bool keep = false);
    // goes over the lines from one of them: visit(line) says whether to go on
    template <typename Visit>
    void each_line(size_t from, const Visit& visit) {
        text_line begin;
        if (line(from, &begin)) search(begin, visit);
    }
    int32_t offset(const text_line& line, size_t position) const;
    // what's written on a line
    text_info info(const text_line& line) const;

    size_t caret() const { return m_caret; }
    size_t first() const { return m_from < m_caret ? m_from : m_caret; }
    size_t last() const { return m_from < m_caret ? m_caret : m_from; }
    bool selected() const { return m_from != m_caret; }
    size_t next(size_t at) const;
    size_t previous(size_t at) const;
    size_t snap(size_t at) const;
    void caret(size_t at) { move(snap(at), false); }
    void select(size_t from, size_t to) { m_from = snap(from), move(snap(to), true); }
    // puts the caret at what's nearest to a point: a line, and how far along it
    void point(int32_t line, int32_t x, bool selecting);
    // in place of what's selected. out_changed says whether anything was
    uix_result insert(const void* bytes, size_t count, bool* out_changed);
    uix_result set(const void* bytes, size_t count);
    bool erase(size_t from, size_t to);
    // what a key does. false if it's of no use here
    bool key(const event& e, int32_t page, bool read_only, bool* out_changed);
};
}  // namespace helpers

/// @brief Text that can be edited, on one line or on several, by a keyboard, the onscreen keyboard or code.
///
/// It takes keys while it has the focus, and a touch puts the caret where it is. The user changing the text sends value_changed.
///
/// **It keeps the text itself**, and there are two ways for it to: in an array of yours, and then it's full when that is, or
/// in memory from an allocator, that grows as it's needed. The second is what it does until it's given an array.
///
///     static char name[33];
///     static uix::text_box<surface_type> name_box, notes_box;
///     name_box.buffer(name);                      // 32 bytes, and the terminator
///     notes_box.multiline(true);                  // on the heap
///
/// Enter goes on a new line if it's multiline(). If it isn't, uix has no use for it: look for it in your handler, to take what's been typed.
///
/// Lines are broken by gfx's text_layout, so they're broken where a label's would be.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class text_box : public control<SurfaceType>, public scroll_area {
    helpers::text_editor m_text;
    helpers::blinker m_blink;
    const char* m_hint;
    smargins16 m_margins;
    uix::text_justify m_justify;
    bool m_justified, m_read_only;

    int area_width() const { return this->dimensions().width - m_margins.x1 - m_margins.x2; }
    int area_height() const { return this->dimensions().height - m_margins.y1 - m_margins.y2; }
    int caret_width() { return m_text.line_height() < 28 ? 1 : 2; }
    // where the text begins, scrolled or not, and a line of it
    int32_t top() {
        const int32_t spare = area_height() - int32_t(m_text.lines()) * m_text.line_height();
        const int down = int(text_justify()) / 3;
        return m_margins.y1 - scroll_y() + (spare <= 0 || down == 0 ? 0 : down == 1 ? spare / 2 : spare);
    }
    int32_t left(const text_line& line) const {
        const int32_t spare = area_width() - ((line.width.raw + 255) >> 8);
        const int across = int(text_justify()) % 3;
        return m_margins.x1 - scroll_x() + (spare <= 0 || across == 0 ? 0 : across == 1 ? spare / 2 : spare);
    }
    srect16 caret_bounds() {
        const text_line& line = m_text.caret_line();
        const int wide = caret_width();
        int32_t x = left(line) + m_text.caret_x(), y = top() + int32_t(line.index) * m_text.line_height();
        // (spaces at the end of a line that's wrapped can go past it)
        if (m_text.wrap() != text_wrap::none && x > m_margins.x1 + area_width() - wide) x = m_margins.x1 + area_width() - wide;
        x = x < -16384 ? -16384 : x > 16383 ? 16383 : x;
        y = y < -16384 ? -16384 : y > 16383 ? 16383 : y;
        return srect16(int16_t(x), int16_t(y), int16_t(x + wide - 1), int16_t(y + m_text.line_height() - 1));
    }
    void invalidate_caret() {
        if (font() != nullptr) this->invalidate(caret_bounds());
    }
    // from a line to the bottom
    void invalidate_from(size_t line) {
        const int32_t y = top() + int32_t(line) * m_text.line_height();
        if (y < this->dimensions().height) this->invalidate(srect16(0, int16_t(y < 0 ? 0 : y), int16_t(this->dimensions().width - 1), int16_t(this->dimensions().height - 1)));
    }
    // as many of the ways that it can go as there are
    void show_caret() {
        if (font() == nullptr) return;
        const srect16 r = caret_bounds();
        const int w = this->dimensions().width, h = this->dimensions().height;
        int32_t x = scroll_x(), y = scroll_y();
        const int low = h - 1 - m_margins.y2, right = w - 1 - m_margins.x2;
        if (r.y2 > low) y += r.y2 - low;
        if (r.y1 < m_margins.y1) y = scroll_y() + r.y1 - m_margins.y1;
        if (r.x2 > right) x += r.x2 - right;
        if (r.x1 < m_margins.x1) x = scroll_x() + r.x1 - m_margins.x1;
        if (x != scroll_x() || y != scroll_y()) scroll_to(x, y, false);
    }
    // the whole of it looks different
    void changed() {
        m_text.width(area_width());
        content_changed();
        this->invalidate();
    }
    // what's typed changes the least that it can
    template <typename Edit>
    void edit(const Edit& todo) {
        if (font() == nullptr) {
            todo();
            return;
        }
        invalidate_caret();
        const size_t was = m_text.lines(), at = m_text.caret_line().index;
        const bool selected = m_text.selected();
        const bool text_changed = todo();
        const size_t now = m_text.caret_line().index, first = at < now ? at : now;
        const bool lines_changed = was != m_text.lines();
        if (selected || m_text.selected() || (lines_changed && int(text_justify()) >= 3)) this->invalidate();
        else if (text_changed && (lines_changed || m_text.wrap() != text_wrap::none || at != now)) invalidate_from(first > 0 ? first - 1 : 0);  // (a word can go back to the line before)
        else if (text_changed) {
            const int32_t y = top() + int32_t(now) * m_text.line_height();
            if (y < this->dimensions().height && y > -m_text.line_height()) this->invalidate(srect16(0, int16_t(y), int16_t(this->dimensions().width - 1), int16_t(y + m_text.line_height() - 1)));
        }
        if (text_changed) content_changed();
        show_caret();
        m_blink.restart();
        invalidate_caret();
    }
    void tell(const event& from) {
        event e = from;
        e.type = event_type::value_changed;
        e.target = this;
        (void)this->raise(e);
    }

   protected:
    scroll_area* scrolled_area() override { return this; }
    control_base& scrolled_control() override { return *this; }
    const box_style* shadowed() const override { return &this->style(); }
    void content_dimensions(int32_t* out_width, int32_t* out_height) override {
        *out_width = m_text.wrap() != text_wrap::none || font() == nullptr ? 0 : m_text.widest() + m_margins.x1 + m_margins.x2 + caret_width();
        *out_height = font() == nullptr ? 0 : int32_t(m_text.lines()) * m_text.line_height() + m_margins.y1 + m_margins.y2;
    }
    void on_scroll() override { this->invalidate(); }
    // (there's nothing to type with, so that's to go through the lines. On one line, a press is enter)
    bool edited_by(edit_keys* out_keys) const override {
        *out_keys = edit_keys{key_code::up, key_code::down};
        return multiline();
    }
    void on_resize() override {
        changed();
        if (this->focused()) show_caret();
    }
    bool on_event(const event& e) override {
        if (e.target != this) return false;
        switch (e.type) {
            case event_type::focus:
                m_blink.want(true);
                m_blink.restart();
                this->invalidate();
                return false;
            case event_type::blur:
                m_blink.want(false);
                this->invalidate();
                return false;
            case event_type::click: {
                if (e.pointer == nullptr || font() == nullptr) return false;
                const spoint16 p = this->to_local(e.location);
                const int32_t y = p.y - top();
                const int32_t row = y < 0 ? 0 : y / m_text.line_height();
                text_line line;
                const size_t last = m_text.lines() - 1, index = size_t(row) > last ? last : size_t(row);
                if (!m_text.line(index, &line)) return false;
                edit([&]() {
                    m_text.point(int32_t(index), p.x - left(line), false);
                    return false;
                });
                return false;
            }
            case event_type::key_press: {
                bool different = false, used = false;
                const int32_t high = font() != nullptr ? m_text.line_height() : 1, rows = area_height() / (high < 1 ? 1 : high);
                edit([&]() {
                    used = m_text.key(e, rows < 2 ? 1 : rows - 1, m_read_only, &different);
                    return different;
                });
                if (different) tell(e);
                return used;
            }
            default: return false;
        }
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style();
        const srect16 all(spoint16(0, 0), this->dimensions());
        helpers::box(destination, all, s, context.scratch(), context.clip);
        const srect16 in = all.inflate(int16_t(-s.border_width), int16_t(-s.border_width));
        if (font() == nullptr || in.x2 < in.x1 || in.y2 < in.y1 || !in.intersects(context.clip) || area_width() < 1) return;
        const srect16 clip = in.crop(context.clip);
        const int32_t high = m_text.line_height(), y0 = top();
        paint_context inner = context;
        inner.clip = clip;
        const default_text_layout plain(text_justify::top_left, text_wrap::none);
        // (a line's letters can go a little outside of it)
        const auto write = [&](const text_info& info, int32_t x, int32_t y, const uix_paint& color) {
            if (x > clip.x2 || x < -30000) return;
            const srect16 r(int16_t(x), int16_t(y), 32767, int16_t(y + high - 1));
#ifndef UIX_NO_PAINTS
            if (!color.solid()) return helpers::text(destination, r, info, plain, color, all, inner);
#endif
            if (helpers::alpha_of(color.color()) == 0) return;
            if (context.glyphs != nullptr) (void)gfx::draw::fast_text(destination, r, info, plain, color.color(), *context.glyphs, clip);
            else (void)gfx::draw::fast_text(destination, r, info, plain, color.color(), clip);
        };
        if (m_text.store().size() == 0) {
            if (m_hint != nullptr) {
                const text_info hint(m_hint, *font(), coord(m_text.size()));
                text_line line{};
                srect16 area;
                if (int(text_justify()) % 3 != 0 && plain.measure(hint, srect16(0, 0, 16383, 255), &area) == uix_result::success) line.width = fixed24_8(int32_t(area.width()));
                write(hint, left(line), y0, s.foreground.solid() ? uix_paint(s.foreground.color().template channel<channel_name::A>(uint8_t(helpers::alpha_of(s.foreground.color()) * 130 / 255))) : s.foreground);
            }
        } else {
            const int32_t from = (clip.y1 - y0) / high, top_line = -y0 / high;
            text_line first;
            // (from the top one that shows, whichever strip this is, as it's kept to find the others from)
            if (top_line > 0) (void)m_text.line(size_t(top_line), &first, true);
            m_text.each_line(size_t(from < 0 ? 0 : from), [&](const text_line& line) {
                const int32_t y = y0 + int32_t(line.index) * high;
                if (y > clip.y2) return false;
                const int32_t x = left(line);
                if (m_text.selected() && m_text.first() < line.next + (line.more ? 0u : 1u) && m_text.last() > line.start) {
                    const int32_t a = m_text.first() <= line.start ? 0 : m_text.offset(line, m_text.first());
                    int32_t b = m_text.offset(line, m_text.last() < line.next ? m_text.last() : line.next);
                    if (m_text.last() >= line.next && line.more) b += high / 4;  // (the newline)
                    const int32_t x1 = x + a < clip.x1 ? clip.x1 : x + a, x2 = x + b - 1 > clip.x2 ? clip.x2 : x + b - 1;
                    if (x2 >= x1) helpers::fill(destination, srect16(int16_t(x1), int16_t(y), int16_t(x2), int16_t(y + high - 1)).crop(clip), s.accent, all, context.scratch());
                }
                write(m_text.info(line), x, y, s.foreground);
                return true;
            });
        }
        if (this->focused()) {
            m_blink.want(true);
            m_blink.go();
            const srect16 c = caret_bounds();
            if (m_blink.on() && c.intersects(clip)) helpers::fill(destination, c.crop(clip), s.foreground, all, context.scratch());
        }
        paint_bars(destination, inner, s.foreground.color());
    }

   public:
    /// @brief One with no text in it.
    /// @param alloc where its text is kept, unless it's given a buffer() (it must outlive the control)
    explicit text_box(allocator& alloc = gfx::default_allocator())
        : m_text(alloc), m_blink(*this, [](control_base& c) { static_cast<text_box&>(c).invalidate_caret(); }), m_hint(nullptr), m_margins(8, 6, 8, 6), m_justify(uix::text_justify::center_left), m_justified(false),
          m_read_only(false) {
        this->focusable(true);
    }
    bool opaque() const override { return this->style().background.opaque() && this->style().radius == 0; }

    /// @brief Keeps the text in an array of yours, rather than in memory of its own. When it's full, nothing more can be typed.
    /// @param data the array. What's in it to begin with is the text, up to the first 0, so clear it if it could be anything. It has to outlive the control
    /// @param size its size in bytes, with the terminator in it. (UTF-8 takes 1 to 4 bytes for each character)
    void buffer(char* data, size_t size) {
        m_text.store().use(data, size, m_text.encoding());
        m_text.loaded();
        changed();
    }
    /// @brief The same.
    /// @param data the array
    template <size_t Size>
    void buffer(char (&data)[Size]) { buffer(&data[0], Size); }
    /// @brief Keeps the text in memory of its own again, that grows. What was in the array is copied.
    /// @param alloc where it comes from (it must outlive the control)
    /// @return out_of_memory if there wasn't room to copy it, and then nothing's changed
    uix_result buffer(allocator& alloc) {
        helpers::text_store copy(alloc);
        copy.encoding(m_text.encoding());
        if (!copy.replace(0, 0, m_text.store().data(), m_text.store().size())) return uix_result::out_of_memory;
        m_text.store().take(copy);
        return uix_result::success;
    }
    /// @brief The text, with a terminator after it. **It's good until the text next changes**, unless it's in an array of yours.
    /// @return the text, in encoding(). It's never null
    const char* text() const { return m_text.store().data() != nullptr ? m_text.store().data() : "\0\0\0"; }  // (a terminator in any encoding)
    /// @brief The text's length.
    /// @return the length in bytes, without the terminator
    size_t text_byte_count() const { return m_text.store().size(); }
    /// @brief Sets the text, and puts the caret after it. **It's copied**, unlike a label's. accepted() and max_length() are for what's typed, and don't matter here.
    /// @param value the text, null-terminated, in encoding(), or null for none
    /// @return out_of_memory if there isn't room for it, and then nothing's changed
    uix_result text(const char* value) { return text(value, value != nullptr ? m_text.encoding().byte_length(value) : 0); }
    /// @brief Sets the text, when its length is known.
    /// @param value the text, in encoding()
    /// @param byte_count its length in bytes
    /// @return out_of_memory if there isn't room for it, and then nothing's changed
    uix_result text(const char* value, size_t byte_count) {
        const uix_result r = m_text.set(value, byte_count);
        if (r != uix_result::success) return r;
        changed();
        show_caret();
        return r;
    }
    /// @brief Puts text where the caret is, in place of what's selected, as if it was typed. (There's no value_changed: that's for when the user does.)
    /// @param value the text, null-terminated, in encoding(). What accepted() leaves out is left out, and so are newlines if it isn't multiline()
    /// @return out_of_memory if there isn't room for all of it, and then nothing's changed
    uix_result insert(const char* value) {
        uix_result r = uix_result::success;
        edit([&]() {
            bool different = false;
            r = m_text.insert(value, value != nullptr ? m_text.encoding().byte_length(value) : 0, &different);
            return different;
        });
        return r;
    }
    /// @brief How the text is encoded.
    /// @return the encoding
    const text_encoder& encoding() const { return m_text.encoding(); }
    /// @brief Sets how the text is encoded: UTF-8 to begin with. Text that's there already isn't converted, so set this first.
    /// @param value the encoding (it must outlive the control)
    void encoding(const text_encoder& value) {
        m_text.encoding(value);
        changed();
    }

    /// @brief Whether it can have more than one line.
    /// @return true if it can
    bool multiline() const { return m_text.multiline(); }
    /// @brief Sets whether it can have more than one line. If it can, enter makes a new one, and long ones are wrapped between words.
    /// @param value true if it can
    void multiline(bool value) {
        if (value == m_text.multiline()) return;
        m_text.multiline(value);
        m_text.wrap(value ? uix::text_wrap::word : uix::text_wrap::none);
        changed();
    }
    /// @brief How long lines are broken.
    /// @return the wrapping
    uix::text_wrap text_wrap() const { return m_text.wrap(); }
    /// @brief Sets how long lines are broken. With none, they scroll across. multiline() sets this too.
    /// @param value the wrapping
    void text_wrap(uix::text_wrap value) {
        m_text.wrap(value);
        changed();
    }
    /// @brief Where the text sits.
    /// @return the justification
    uix::text_justify text_justify() const { return m_justified ? m_justify : m_text.multiline() ? uix::text_justify::top_left : uix::text_justify::center_left; }
    /// @brief Sets where the text sits, when there's room to spare. Until then it's center_left for one line, and top_left if it's multiline().
    /// @param value the justification
    void text_justify(uix::text_justify value) {
        m_justify = value;
        m_justified = true;
        this->invalidate();
    }
    /// @brief The most characters that can be typed.
    /// @return the number of characters, or 0 for as many as there's room for
    size_t max_length() const { return m_text.most(); }
    /// @brief Sets the most characters that can be typed.
    /// @param value the number of characters, or 0 for as many as there's room for
    void max_length(size_t value) { m_text.most(value); }
    /// @brief The only characters that can be typed.
    /// @return the characters, or null for any
    const char* accepted() const { return m_text.accepted(); }
    /// @brief Sets the only characters that can be typed: "0123456789.-" for a number.
    /// @param value the characters, in UTF-8, or null for any. **It isn't copied**
    void accepted(const char* value) { m_text.accepted(value); }
    /// @brief What a password's characters are drawn as.
    /// @return the character, or 0 if it isn't one
    int32_t password() const { return m_text.mask(); }
    /// @brief Hides what's typed, by drawing something else for each character. text() still has the text itself.
    /// @param value what to draw, in Unicode: '*', or 0x2022 for a bullet if the font has one. 0 shows the text again
    void password(int32_t value) {
        m_text.mask(value);
        changed();
    }
    /// @brief Whether the user can't change it.
    /// @return true if they can't
    bool read_only() const { return m_read_only; }
    /// @brief Sets whether the user can't change it. It can still be scrolled, and the caret moved.
    /// @param value true if they can't
    void read_only(bool value) { m_read_only = value; }
    /// @brief What it says when there's nothing in it.
    /// @return the text, or null
    const char* hint() const { return m_hint; }
    /// @brief Sets what it says when there's nothing in it.
    /// @param value the text, in UTF-8, or null. **It isn't copied**
    void hint(const char* value) {
        m_hint = value;
        this->invalidate();
    }

    /// @brief Where the caret is.
    /// @return the position in bytes, from the start of the text
    size_t caret() const { return m_text.caret(); }
    /// @brief Moves the caret, and scrolls to it. Nothing's selected then.
    /// @param position the position in bytes. Past the end is the end, and in the middle of a character is before it
    void caret(size_t position) {
        edit([&]() {
            m_text.caret(position);
            return false;
        });
    }
    /// @brief Where what's selected starts. The user selects by moving the caret with shift held, or with control and A.
    /// @return the position in bytes. It's the caret's if nothing's selected
    size_t selection_start() const { return m_text.first(); }
    /// @brief The end of what's selected.
    /// @return the position in bytes, past the last of it
    size_t selection_end() const { return m_text.last(); }
    /// @brief Selects some of the text. The caret goes to the end of it.
    /// @param from where it starts, in bytes
    /// @param to its end, in bytes. A number past the end of the text is the end
    void select(size_t from, size_t to) {
        edit([&]() {
            m_text.select(from, to);
            return false;
        });
        this->invalidate();
    }

    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_text.font(); }
    /// @brief Sets the font.
    /// @param value the font (it must outlive the control)
    void font(const uix::font& value) {
        m_text.font(value);
        changed();
    }
    /// @brief The font's size.
    /// @return the size in pixels
    fixed24_8 font_size() const { return m_text.size(); }
    /// @brief Sets the font's size: 16 to begin with.
    /// @param value the size in pixels. (There's no size that fits here, as the text's always changing)
    void font_size(coord value) {
        m_text.size(value);
        changed();
    }
    /// @brief The height of a line.
    /// @return the height in pixels, or 0 with no font
    int line_height() { return font() != nullptr ? int(m_text.line_height()) : 0; }
    /// @brief How many lines the text is broken into.
    /// @return the number of lines. No text at all is 1
    size_t line_count() { return font() != nullptr ? m_text.lines() : 0; }
    /// @brief The space between the control's edges and the text.
    /// @return the margins in pixels
    const smargins16& margins() const { return m_margins; }
    /// @brief Sets the space between the control's edges and the text: 8 at the sides and 6 above and below, to begin with.
    /// @param value the margins in pixels
    void margins(const smargins16& value) {
        m_margins = value;
        changed();
    }
    /// @brief Sets where the text's measurements are kept from one time to the next. **It's worth having for a long text**, as
    /// all of it is measured each time that it's changed. Several controls can share one.
    /// @param value the cache, or null
    void layout_cache(text_layout_cache* value) { m_text.cache(value); }
};
}  // namespace uix
#endif
