#ifndef UIX_CONSOLE_HPP
#define UIX_CONSOLE_HPP
/// @file uix_console.hpp
/// A terminal: rows and columns of text, with VT102 and ANSI escape codes.
#include "uix_scroll.hpp"

namespace uix {
/// @brief Which terminal a console behaves as, where they differ.
enum struct console_dialect : uint8_t {
    /// @brief A VT102, and what xterm and Linux have added to it: for a shell, a serial port or a log.
    vt102,
    /// @brief DOS, with ANSI.SYS: for ANSI art, and for a BBS. A line that's full goes on to the next at once, and not when there's
    /// more to write, clearing the screen puts the cursor at its top left, and a control and Z (byte 26) is the end of what's
    /// written, so that a SAUCE record after it isn't shown. Give it an encoding() of text_encoding::cp437 too.
    ansi_sys
};
/// @brief What a console's cursor looks like.
enum struct console_cursor : uint8_t {
    /// @brief All of the cell. It's an outline while the console could have the focus, and doesn't.
    block,
    /// @brief A line under the cell.
    underline,
    /// @brief A line to the left of the cell.
    bar
};
/// @brief How a console's text is written. They're added together, in console_cell::attributes.
enum console_attributes : uint8_t {
    /// @brief Plain.
    console_plain = 0,
    /// @brief Bold: the first 8 colors are the bright ones.
    console_bold = 1,
    /// @brief Halfway to the background.
    console_faint = 2,
    /// @brief Italic. It's kept, and isn't drawn any differently.
    console_italic = 4,
    /// @brief Underlined.
    console_underline = 8,
    /// @brief Blinking.
    console_blink = 16,
    /// @brief With its two colors swapped.
    console_inverse = 32,
    /// @brief There, but not drawn.
    console_hidden = 64,
    /// @brief With a line through it.
    console_strike = 128
};
/// @brief What's in one place in a console.
struct console_cell final {
    /// @brief The character, in Unicode. It's a space where nothing's been written.
    uint32_t character;
    /// @brief The console_attributes.
    uint8_t attributes;
    /// @brief The character's color, as it's drawn.
    uix_pixel foreground;
    /// @brief The color behind it, as it's drawn.
    uix_pixel background;
};

namespace helpers {
// A console's text, and what the escape codes do to it, whatever it's drawn on
class console_core {
   public:
    enum struct color_kind : uint8_t { initial, index, rgb };
    struct color_type final {
        color_kind kind;
        uint32_t value;  // 0xRRGGBB, or an index
        constexpr color_type(color_kind k = color_kind::initial, uint32_t v = 0) : kind(k), value(v) {}
    };
    struct cell_type final {
        uint32_t character;
        uint8_t attributes;
        color_type fore, back;
    };

   private:
    enum struct parse : uint8_t { ground, escape, escape_more, csi, osc, osc_end, text, text_end, linux_color };
    struct saved_type final {
        uint16_t x, y;
        cell_type pen;
        uint8_t sets[2], set;
        bool origin, full;
    };
    allocator* m_alloc;
    uint8_t* m_data;
    size_t m_bytes;
    uint32_t m_first, m_used, m_history;  // lines: where the oldest is in the ring, how many have gone off the top, and the most that can
    uint32_t m_dropped;                   // how many were lost, since it was last asked
    uint16_t m_columns, m_rows;
    uint8_t m_depth;
    // the state
    const text_encoder* m_encoding;
    console_dialect m_dialect;
    cell_type m_pen;
    uint16_t m_x, m_y, m_top, m_bottom;
    bool m_full;  // the last column's been written in, and the next character goes on the next line
    bool m_wrap, m_origin, m_insert, m_newline, m_reverse, m_cursor_keys, m_shown, m_ice, m_ended;
    uint8_t m_sets[2], m_set;  // the character sets: 'B', 'A' or '0'
    uint32_t m_last;           // for repeating it
    saved_type m_saved;
    uint8_t m_tabs[32];
    // what's being read
    parse m_parse;
    uint8_t m_waiting[8], m_waiting_count;
    uint16_t m_params[24];
    uint32_t m_colons;
    uint8_t m_count;
    char m_prefix, m_between;
    char m_text[40];
    uint8_t m_text_size;

    size_t stride() const { return (size_t(m_columns) * (4 + color_bytes()) + 3) & ~size_t(3); }
    size_t color_bytes() const { return m_depth == 4 ? 1 : m_depth / 4u; }
    uint8_t* row(uint32_t index) const { return m_data + size_t((m_first + index) % (m_rows + m_history)) * stride(); }
    uint8_t* screen_row(int y) const { return row(m_used + uint32_t(y)); }
    void put(uint8_t* line, int x, const cell_type& c);
    cell_type blank() const;
    void erase(int y, int x1, int x2);
    void erase_rows(int y1, int y2);
    void scroll_up(int top, int bottom, int count);
    void scroll_down(int top, int bottom, int count);
    void insert_cells(int count);
    void delete_cells(int count);
    void line_down();
    void line_up();
    void go(int x, int y);
    void go_origin(int x, int y);
    void type(uint32_t c);
    void tab(int count);
    void save();
    void restore();
    void step(uint32_t c);
    bool control(uint32_t c);
    void escape(uint32_t c);
    void csi(uint32_t c);
    void osc();
    void mode(int which, bool on);
    void pen();
    void soft_reset();
    color_type fitted(uint32_t rgb) const;
    int param(int i, int otherwise) const { return i < m_count && m_params[i] != 0 ? m_params[i] : otherwise; }
    uint32_t symbol(uint8_t c) const;

   protected:
    console_core(allocator& alloc, uint8_t depth);
    ~console_core();
    // what it needs from the control. Rows are the screen's
    virtual void damage(int x1, int y1, int x2, int y2) = 0;
    virtual void damage_all() = 0;  // the history and what's around it too
    virtual void before_scroll() = 0;
    virtual uint32_t nearest(uint32_t rgb) const = 0;
    virtual void set_color(uint32_t index, uint32_t rgb) = 0;
    virtual void set_default(bool fore, uint32_t rgb) = 0;
    virtual void reset_colors(int index) = 0;  // or -1 for all of them
    virtual void reply(const char* text, size_t size) = 0;
    virtual void set_cursor(console_cursor style, bool blinks) = 0;

    bool ready() const { return m_data != nullptr; }
    uix_result resize(uint16_t columns, uint16_t rows, uint32_t history);
    void feed(const uint8_t* data, size_t size);
    void full_reset();
    // line 0 is the oldest there is
    cell_type cell(uint32_t line, int x) const;
    uint32_t used() const { return m_used; }
    uint32_t dropped() {
        const uint32_t n = m_dropped;
        m_dropped = 0;
        return n;
    }
    void forget_history();
    int core_columns() const { return m_columns; }
    int core_rows() const { return m_rows; }
    uint32_t core_history() const { return m_history; }
    int cursor_x() const { return m_x; }
    int cursor_y() const { return m_y; }
    bool shown() const { return m_shown; }
    void shown(bool value) { m_shown = value; }
    bool ice() const { return m_ice; }
    void ice(bool value) { m_ice = value; }
    bool reversed() const { return m_reverse; }
    void set_newline(bool value) { m_newline = value; }
    bool get_newline() const { return m_newline; }
    const text_encoder& encoder() const { return *m_encoding; }
    void encoder(const text_encoder& value) { m_encoding = &value, m_waiting_count = 0; }
    console_dialect get_dialect() const { return m_dialect; }
    void set_dialect(console_dialect value) { m_dialect = value, m_ended = false; }
    // the bytes that a key sends
    size_t key(const event& e, uint8_t (&out)[16]) const;

   public:
    static uint32_t xterm_color(uint32_t index);  // 0xRRGGBB
    static cell_type unpack(const uint8_t* line, int x, int columns, uint8_t depth);
    const uint8_t* line_data(uint32_t line) const { return row(line); }
};
// how big a font's cells are. false if it hasn't any
struct console_font final {
    const font* face;
    fixed24_8 size;
    int width, height, ascent;
    bool measure(const font& value, fixed24_8 at);
    // the biggest that so many of them fit at
    bool fit(const font& value, int columns, int rows, int room_width, int room_height);
};
// Boxes, blocks and the like, drawn as rectangles rather than from a font, so that they meet whatever the font is. Shades have an alpha
typedef void (*console_shape_callback)(int x1, int y1, int x2, int y2, uint8_t alpha, void* state);
bool console_shape(uint32_t character, int width, int height, console_shape_callback callback, void* state);
bool console_has_shape(uint32_t character);

// Some of a row, a cell to a character
class console_layout final : public text_layout {
   public:
    const uint8_t* line;
    int columns, from, to, x, y;
    uint8_t depth;
    bool shapes;
    const console_font* cells;
    text_layout_cache* cache;
    uix_result layout(const text_info& info, const srect16& bounds, gfx::text_glyph_callback callback, void* state) const override;
    uix_result measure(const text_info& info, const srect16& bounds, srect16* out_area, fixed24_8* out_font_size = nullptr) const override;
};
}  // namespace helpers

/// @brief A terminal. What's written to it is text, with VT102 and ANSI escape codes in it for colors, moving the cursor and the
/// rest. It draws rows and columns of a monospaced font.
///
///     static uix::console<surface_type> term;
///     term.font(mono);
///     term.font_size(14);
///     term.bounds({0, 0, 319, 239});              // as many columns and rows as fit
///     term.write("\x1b[1;32mReady\x1b[0m\r\n");
///
/// **How many columns and rows there are** depends on what's set. They're always the same for the same settings:
///
/// | grid() | font_size() | |
/// | --- | --- | --- |
/// | 0, 0 | a size | as many as fit the control. This is how it begins, with a size of 16 |
/// | 80, 25 | 0 | 80 by 25, in the largest size that fits the control |
/// | 80, 25 | a size | 80 by 25 at that size. If it's bigger than the control, it scrolls, both ways |
///
/// Lines wrap at the last column, however many there are.
///
/// **BitDepth is how the colors of each character are kept**, and so how many bytes each takes:
///
/// | BitDepth | bytes | colors |
/// | --- | --- | --- |
/// | 4 | 5 | the palette's 16. Any others that are asked for are the nearest of them |
/// | 8 | 6 | the palette's 256, which are xterm's. 24-bit ones are the nearest of them |
/// | 16 | 8 | the palette's 256, and any others in 16 bits |
/// | 24 | 10 | the palette's 256, and any others exactly |
///
/// Its memory is from an allocator: that many bytes for each column of each row, and of each line of history().
///
/// Characters are one cell wide each, so Chinese, Japanese and Korean ones overlap. A VT102's double size lines are drawn as plain ones.
/// @tparam SurfaceType what it's painted on: the display's surface_type
/// @tparam BitDepth 4, 8, 16 or 24
template <typename SurfaceType, size_t BitDepth = 24>
class console : public control<SurfaceType>, public scroll_area, protected helpers::console_core {
    static_assert(BitDepth == 4 || BitDepth == 8 || BitDepth == 16 || BitDepth == 24, "a console's BitDepth is 4, 8, 16 or 24");

   public:
    /// @brief The number of bits that a character's colors are each kept in.
    static constexpr size_t bit_depth = BitDepth;
    /// @brief The palette: one of gfx's that can be written to, with 16 colors for a BitDepth of 4, and 256 for the others.
    using palette_type = gfx::palette<gfx::indexed_pixel<BitDepth == 4 ? 4 : 8>, gfx::rgb_pixel<24>>;
    /// @brief Receives what the user types, and what the console answers when it's asked something: what a terminal sends.
    /// @param data the bytes. Keys that type nothing are escape codes
    /// @param size how many
    /// @param state what was given with the callback
    typedef void (*on_input_callback_type)(const uint8_t* data, size_t size, void* state);

   private:
    using rgb_type = gfx::rgb_pixel<24>;
    palette_type m_palette;
    helpers::console_font m_cells;
    const uix::font* m_font;
    fixed24_8 m_font_size;
    uint16_t m_want_columns, m_want_rows;
    uint32_t m_want_history;
    uix_result m_result;
    text_layout_cache* m_cache;
    on_input_callback_type m_on_input;
    void* m_on_input_state;
    uix_pixel m_fore, m_back;
    bool m_fore_set, m_back_set;
    console_cursor m_cursor_style;
    bool m_cursor_blinks, m_shapes, m_follow, m_echo, m_bold_bright;
    mutable bool m_blinking;  // there's text that is
    helpers::blinker m_blink;
    // what's changed in this write
    bool m_all;
    int m_x1, m_x2, m_y;

    static uix_pixel opaque_pixel(uint32_t rgb) { return uix_pixel(uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb), 255); }
    uix_pixel entry(uint32_t index) const {
        rgb_type c;
        (void)m_palette.map(gfx::helpers::index_pixel<typename palette_type::pixel_type>(index & (palette_type::size - 1)), &c);
        return gfx::convert<uix_pixel>(c);
    }
    static uix_pixel mix(uix_pixel a, uix_pixel b, int part) {  // part, of 256, of a
        const auto of = [&](int x, int y) { return uint8_t((x * part + y * (256 - part) + 128) >> 8); };
        return uix_pixel(of(a.template channel<channel_name::R>(), b.template channel<channel_name::R>()), of(a.template channel<channel_name::G>(), b.template channel<channel_name::G>()),
                         of(a.template channel<channel_name::B>(), b.template channel<channel_name::B>()), 255);
    }
    // the colors that a cell's drawn in. The front one's the same as the back one if it isn't to be seen
    void colors(const cell_type& c, bool blinked, uix_pixel* out_fore, uix_pixel* out_back) const {
        const bool ice = this->ice() && (c.attributes & console_blink) != 0;
        const auto pick = [&](const color_type& k, bool set, uix_pixel own, uint32_t initial, bool bright) {
            if (k.kind == color_kind::rgb) return opaque_pixel(k.value);
            if (k.kind == color_kind::initial && set) return own;
            uint32_t i = k.kind == color_kind::initial ? initial : k.value;
            if (bright && i < 8) i += 8;
            return entry(i);
        };
        uix_pixel f = pick(c.fore, m_fore_set, m_fore, 7, m_bold_bright && (c.attributes & console_bold) != 0), b = pick(c.back, m_back_set, m_back, 0, ice);
        if (((c.attributes & console_inverse) != 0) != this->reversed()) {
            const uix_pixel t = f;
            f = b;
            b = t;
        }
        if (c.attributes & console_faint) f = mix(f, b, 128);
        if ((c.attributes & console_hidden) != 0 || (blinked && !ice && (c.attributes & console_blink) != 0)) f = b;
        *out_fore = f;
        *out_back = b;
    }
    bool measured() const { return m_cells.face != nullptr && this->ready(); }
    // the space around the grid, when it's smaller than the control
    int pad_x() const {
        const int spare = this->dimensions().width - this->core_columns() * m_cells.width;
        return spare > 0 ? spare / 2 : 0;
    }
    int spare_y() const {
        const int spare = this->dimensions().height - this->core_rows() * m_cells.height;
        return spare > 0 ? spare : 0;
    }
    // (all of it's under the grid if there's a history, or some of that would show above)
    int pad_y() const { return this->core_history() == 0 ? spare_y() / 2 : 0; }
    void update_grid() {
        const int w = this->dimensions().width, h = this->dimensions().height;
        m_cells.face = nullptr;
        uint16_t columns = m_want_columns, rows = m_want_rows;
        if (m_font != nullptr && w > 0 && h > 0) {
            if (m_font_size.raw == 0) {
                if (columns == 0) columns = 80;
                if (rows == 0) rows = 24;
                (void)m_cells.fit(*m_font, columns, rows, w, h);
            } else {
                (void)m_cells.measure(*m_font, m_font_size);
            }
            if (m_cells.face != nullptr) {
                const int c = w / m_cells.width, r = h / m_cells.height;
                if (columns == 0) columns = uint16_t(c < 1 ? 1 : c);
                if (rows == 0) rows = uint16_t(r < 1 ? 1 : r);
            }
        }
        if (columns == 0 || rows == 0) return;
        const bool was = this->ready();
        m_result = this->resize(columns, rows, m_want_history);
        (void)this->dropped();
        content_changed();
        if (!was || m_follow) show_screen();
        this->invalidate();
    }
    // where the screen is, in what scrolls
    int32_t screen_top() const { return int32_t(this->used()) * m_cells.height; }
    void show_screen() {
        if (!measured()) return;
        const int w = this->dimensions().width, h = this->dimensions().height, cw = m_cells.width, ch = m_cells.height;
        const auto see = [](int32_t at, int32_t from, int32_t size, int32_t room, int32_t mark, int32_t mark_size) {
            // on the screen, and then no further than it has to go for the cursor
            const int32_t most = size > room ? from + size - room : from;
            if (at < from) at = from;
            if (at > most) at = most;
            if (mark + mark_size > at + room) at = mark + mark_size - room;
            if (mark < at) at = mark;
            return at;
        };
        const int32_t top = screen_top();
        const int32_t x = see(scroll_x(), 0, int32_t(this->core_columns()) * cw, w, int32_t(this->cursor_x()) * cw, cw), y = see(scroll_y(), top, int32_t(this->core_rows()) * ch, h, top + this->cursor_y() * ch, ch);
        if (x != scroll_x() || y != scroll_y()) scroll_to(x, y, false);
    }
    void invalidate_cells(int x1, int y1, int x2, int y2) {
        if (!measured()) return;
        // (a letter can go a little outside of its cell)
        const int32_t x = pad_x() - scroll_x(), y = pad_y() - scroll_y() + screen_top(), over = m_cells.width / 2;
        const int32_t top = y + int32_t(y1) * m_cells.height, bottom = y + (int32_t(y2) + 1) * m_cells.height - 1, left = x + int32_t(x1) * m_cells.width - over, right = x + (int32_t(x2) + 1) * m_cells.width - 1 + over;
        const int w = this->dimensions().width, h = this->dimensions().height;
        if (bottom < 0 || top >= h || right < 0 || left >= w) return;
        this->invalidate(srect16(int16_t(left < 0 ? 0 : left), int16_t(top < 0 ? 0 : top), int16_t(right >= w ? w - 1 : right), int16_t(bottom >= h ? h - 1 : bottom)));
    }
    void invalidate_cursor() { invalidate_cells(this->cursor_x(), this->cursor_y(), this->cursor_x(), this->cursor_y()); }
    void flush() {
        if (m_y >= 0) invalidate_cells(m_x1, m_y, m_x2, m_y);
        m_y = -1;
    }
    bool has_input() const { return m_on_input != nullptr; }
    static void blinked(control_base& c) {
        console& me = static_cast<console&>(c);
        me.invalidate_cursor();
        if (!me.m_blinking || !me.measured()) return;
        me.m_blinking = false;
        const int columns = me.core_columns();
        const uint32_t lines = me.used() + uint32_t(me.core_rows());
        const int32_t from = me.scroll_y() / me.m_cells.height;
        for (uint32_t line = uint32_t(from < 0 ? 0 : from); line < lines; ++line) {
            if (int32_t(line) * me.m_cells.height > me.scroll_y() + me.dimensions().height) {
                me.m_blinking = true;  // (there could be some below)
                break;
            }
            int x1 = -1, x2 = -1;
            for (int x = 0; x < columns; ++x)
                if (me.cell_at(line, x).attributes & console_blink) x1 = x1 < 0 ? x : x1, x2 = x;
            if (x1 < 0) continue;
            me.m_blinking = true;
            me.invalidate_cells(x1, int(line) - int(me.used()), x2, int(line) - int(me.used()));
        }
    }
    cell_type cell_at(uint32_t line, int x) const { return helpers::console_core::cell(line, x); }

   protected:
    void damage(int x1, int y1, int x2, int y2) override {
        if (m_all) return;
        if (y1 == y2) {
            if (y1 != m_y) {
                flush();
                m_y = y1;
                m_x1 = x1;
                m_x2 = x2;
                return;
            }
            if (x1 < m_x1) m_x1 = x1;
            if (x2 > m_x2) m_x2 = x2;
            return;
        }
        if (x1 == 0 && y1 == 0 && x2 == this->core_columns() - 1 && y2 == this->core_rows() - 1) {
            m_all = true;
            m_y = -1;
        }
        invalidate_cells(x1, y1, x2, y2);
    }
    void damage_all() override {
        m_y = -1;
        this->invalidate();
    }
    // (what's changed so far is about to be somewhere else)
    void before_scroll() override { flush(); }
    uint32_t nearest(uint32_t rgb) const override {
        typename palette_type::pixel_type i;
        (void)m_palette.nearest(rgb_type(uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)), &i);
        return uint32_t(i.template channel<channel_name::index>());
    }
    void set_color(uint32_t index, uint32_t rgb) override {
        if (index < palette_type::size) color(index, gfx::rgb_pixel<24>(uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb)));
    }
    void set_default(bool fore, uint32_t rgb) override {
        if (fore) foreground_color(opaque_pixel(rgb));
        else background_color(opaque_pixel(rgb));
    }
    void reset_colors(int index) override {
        for (size_t i = 0; i < palette_type::size; ++i)
            if (index < 0 || int(i) == index) set_color(uint32_t(i), xterm_color(uint32_t(i)));
    }
    void reply(const char* text, size_t size) override {
        if (m_on_input != nullptr) m_on_input((const uint8_t*)text, size, m_on_input_state);
    }
    void set_cursor(console_cursor style, bool blinks) override {
        m_cursor_style = style;
        m_cursor_blinks = blinks;
    }
    scroll_area* scrolled_area() override { return this; }
    control_base& scrolled_control() override { return *this; }
    void content_dimensions(int32_t* out_width, int32_t* out_height) override {
        *out_width = measured() ? int32_t(this->core_columns()) * m_cells.width : 0;
        *out_height = measured() ? int32_t(this->used() + uint32_t(this->core_rows())) * m_cells.height + spare_y() : 0;
    }
    void on_scroll() override { this->invalidate(); }
    void on_resize() override { update_grid(); }
    bool on_event(const event& e) override {
        if (e.target != this) return false;
        switch (e.type) {
            case event_type::focus:
                m_blink.restart();
                invalidate_cursor();
                return false;
            case event_type::blur: invalidate_cursor(); return false;
            case event_type::key_press: {
                if (e.key == key_code::page_up || e.key == key_code::page_down) {
                    if ((e.modifiers & modifier_shift) != 0 || !has_input()) return this->scroll_key(e) || has_input();
                }
                if (!has_input()) return false;
                uint8_t bytes[16];
                const size_t n = this->key(e, bytes);
                if (n == 0) return false;
                if (measured()) show_screen();
                m_blink.restart();
                m_on_input(bytes, n, m_on_input_state);
                if (m_echo) {
                    if (e.key == key_code::enter) (void)write("\r\n", 2);
                    else if (e.key == key_code::backspace) (void)write("\b \b", 3);
                    else if (e.key == key_code::character && e.character >= ' ' && (e.modifiers & modifier_control) == 0) (void)write(bytes, n);
                }
                return true;
            }
            default: return false;
        }
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const srect16& clip = context.clip;
        uix_pixel fore, back;
        colors(cell_type{' ', 0, color_type(), color_type()}, false, &fore, &back);
        if (!measured()) return helpers::fill(destination, clip, back);
        const int cw = m_cells.width, ch = m_cells.height, columns = this->core_columns();
        const int32_t x0 = pad_x() - scroll_x(), y0 = pad_y() - scroll_y();
        const int32_t lines = int32_t(this->used()) + this->core_rows();
        const auto down = [](int32_t a, int32_t b) { return a < 0 ? -((-a + b - 1) / b) : a / b; };
        const int32_t line1 = down(clip.y1 - y0, ch), line2 = down(clip.y2 - y0, ch);
        // (one more at each side, for letters that go outside of theirs)
        int32_t c1 = down(clip.x1 - x0, cw) - 1, c2 = down(clip.x2 - x0, cw) + 1;
        // what's around it
        const int32_t end_x = x0 + int32_t(columns) * cw, end_y = y0 + lines * ch;
        const auto outside = [&](int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
            if (x1 < clip.x1) x1 = clip.x1;
            if (y1 < clip.y1) y1 = clip.y1;
            if (x2 > clip.x2) x2 = clip.x2;
            if (y2 > clip.y2) y2 = clip.y2;
            if (x2 >= x1 && y2 >= y1) helpers::fill(destination, srect16(int16_t(x1), int16_t(y1), int16_t(x2), int16_t(y2)), back);
        };
        outside(clip.x1, clip.y1, clip.x2, y0 - 1);
        outside(clip.x1, end_y, clip.x2, clip.y2);
        outside(clip.x1, y0 < clip.y1 ? clip.y1 : y0, x0 - 1, end_y - 1);
        outside(end_x, y0 < clip.y1 ? clip.y1 : y0, clip.x2, end_y - 1);
        if (c1 < 0) c1 = 0;
        if (c2 >= columns) c2 = columns - 1;
        const bool focused = this->focused(), off = !m_blink.on();
        const bool cursor = this->shown() && !(m_cursor_blinks && focused && off), hollow = has_input() && !focused;
        const int32_t cursor_line = int32_t(this->used()) + this->cursor_y();
        helpers::console_layout layout;
        layout.columns = columns;
        layout.depth = uint8_t(BitDepth);
        layout.shapes = m_shapes;
        layout.cells = &m_cells;
        layout.cache = m_cache;
        text_info info;
        info.text_font = m_cells.face;
        info.font_size = m_cells.size;
        for (int32_t line = line1 < 0 ? 0 : line1; line <= line2 && line < lines && c2 >= c1; ++line) {
            const int32_t y = y0 + line * ch;
            const srect16 row(int16_t(x0 + c1 * cw), int16_t(y), int16_t(x0 + (c2 + 1) * cw - 1), int16_t(y + ch - 1));
            layout.line = this->line_data(uint32_t(line));
            const auto look = [&](int x, cell_type* c, uix_pixel* f, uix_pixel* b) {
                *c = unpack(layout.line, x, columns, uint8_t(BitDepth));
                if (c->attributes & console_blink) m_blinking = true;
                colors(*c, off, f, b);
                if (cursor && !hollow && m_cursor_style == console_cursor::block && line == cursor_line && x == this->cursor_x()) {
                    // (one that can be seen, if both of its colors are the same)
                    const uix_pixel t = *f;
                    *f = *b;
                    *b = t == *f ? fore : t;
                }
            };
            cell_type c, d;
            uix_pixel f, b, g, k;
            // what's behind them all first, a run at a time
            for (int i = c1; i <= c2;) {
                look(i, &c, &f, &b);
                int j = i + 1;
                for (; j <= c2; ++j) {
                    look(j, &d, &g, &k);
                    if (!(k == b)) break;
                }
                const srect16 r(int16_t(x0 + i * cw), row.y1, int16_t(x0 + j * cw - 1), row.y2);
                if (r.intersects(clip)) helpers::fill(destination, r.crop(clip), b);
                i = j;
            }
            for (int i = c1; i <= c2;) {
                look(i, &c, &f, &b);
                int j = i;
                bool letters = false;
                for (; j <= c2; ++j) {
                    look(j, &d, &g, &k);
                    if (!(g == f)) break;
                    if (g == k) continue;
                    const int32_t x = x0 + j * cw;
                    const bool shape = m_shapes && helpers::console_has_shape(d.character);
                    if (shape) paint_shape(destination, d.character, x, y, g, k, clip);
                    else if (d.character > ' ') letters = true;
                    const int thick = ch < 24 ? 1 : ch / 12;
                    if (d.attributes & console_underline) paint_line(destination, x, y, m_cells.ascent + thick < ch - thick ? m_cells.ascent + thick : ch - thick, thick, g, clip);
                    if (d.attributes & console_strike) paint_line(destination, x, y, m_cells.ascent * 2 / 3, thick, g, clip);
                }
                if (letters && !(f == b && j == i + 1)) {
                    layout.from = i;
                    layout.to = j;
                    layout.x = int(x0);
                    layout.y = int(y);
                    // (hidden ones are in a run by themselves, or are drawn in what's behind them)
                    if (context.glyphs != nullptr) (void)gfx::draw::fast_text(destination, row, info, layout, f, *context.glyphs, clip);
                    else (void)gfx::draw::fast_text(destination, row, info, layout, f, clip);
                }
                i = j;
            }
            if (cursor && line == cursor_line && (hollow || m_cursor_style != console_cursor::block)) {
                look(this->cursor_x(), &c, &f, &b);
                if (f == b) f = fore;
                const int thick = ch < 20 ? 1 : ch / 10;
                const int32_t x = x0 + this->cursor_x() * cw;
                const auto part = [&](int x1, int y1, int x2, int y2) {
                    const srect16 r(int16_t(x + x1), int16_t(y + y1), int16_t(x + x2), int16_t(y + y2));
                    if (r.intersects(clip)) helpers::fill(destination, r.crop(clip), f);
                };
                if (m_cursor_style == console_cursor::underline) {
                    part(0, ch - thick, cw - 1, ch - 1);
                } else if (m_cursor_style == console_cursor::bar) {
                    part(0, 0, thick - 1, ch - 1);
                } else {
                    part(0, 0, cw - 1, 0);
                    part(0, ch - 1, cw - 1, ch - 1);
                    part(0, 1, 0, ch - 2);
                    part(cw - 1, 1, cw - 1, ch - 2);
                }
            }
        }
        m_blink.want(m_blinking || (this->shown() && m_cursor_blinks && focused));
        m_blink.go();
        paint_bars(destination, context, fore);
    }

   private:
    static void paint_line(SurfaceType& destination, int32_t x, int32_t y, int at, int thick, uix_pixel color, const srect16& clip, int width) {
        const srect16 r(int16_t(x), int16_t(y + at), int16_t(x + width - 1), int16_t(y + at + thick - 1));
        if (r.intersects(clip)) helpers::fill(destination, r.crop(clip), color);
    }
    void paint_line(SurfaceType& destination, int32_t x, int32_t y, int at, int thick, uix_pixel color, const srect16& clip) const { paint_line(destination, x, y, at, thick, color, clip, m_cells.width); }
    void paint_shape(SurfaceType& destination, uint32_t character, int32_t x, int32_t y, uix_pixel fore, uix_pixel back, const srect16& clip) const {
        struct pass final {
            SurfaceType& to;
            int32_t x, y;
            uix_pixel fore, back;
            const srect16& clip;
        } p{destination, x, y, fore, back, clip};
        (void)helpers::console_shape(character, m_cells.width, m_cells.height, [](int x1, int y1, int x2, int y2, uint8_t alpha, void* s) {
            const pass& q = *(const pass*)s;
            const srect16 r(int16_t(q.x + x1), int16_t(q.y + y1), int16_t(q.x + x2), int16_t(q.y + y2));
            if (r.x2 >= r.x1 && r.y2 >= r.y1 && r.intersects(q.clip)) helpers::fill(q.to, r.crop(q.clip), alpha == 255 ? q.fore : mix(q.fore, q.back, alpha));
        }, &p);
    }

   public:
    /// @brief One with nothing on it, and no font. Its colors are a PC's.
    /// @param alloc where its memory comes from (it must outlive the control)
    explicit console(allocator& alloc = gfx::default_allocator())
        : helpers::console_core(alloc, uint8_t(BitDepth)), m_palette(), m_cells{nullptr, fixed24_8(), 1, 1, 0}, m_font(nullptr), m_font_size(16), m_want_columns(0), m_want_rows(0), m_want_history(0), m_result(uix_result::invalid_state),
          m_cache(nullptr), m_on_input(nullptr), m_on_input_state(nullptr), m_fore(), m_back(), m_fore_set(false), m_back_set(false), m_cursor_style(console_cursor::block), m_cursor_blinks(true), m_shapes(true),
          m_follow(true), m_echo(false), m_bold_bright(true), m_blinking(false), m_blink(*this, &console::blinked), m_all(false), m_x1(0), m_x2(0), m_y(-1) {
        for (size_t i = 0; i < palette_type::size; ++i) {
            const uint32_t c = xterm_color(uint32_t(i));
            (void)m_palette.map(gfx::helpers::index_pixel<typename palette_type::pixel_type>(i), rgb_type(uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)));
        }
    }
    bool opaque() const override { return !m_back_set || helpers::alpha_of(m_back) == 255; }

    /// @brief Writes to it, from the UI's thread. An escape code, or a character, can be cut anywhere, with the rest of it in the next write.
    /// @param data the text, in encoding(), with escape codes in it
    /// @param size its length in bytes
    /// @return out_of_memory if there wasn't the memory for its text, or invalid_state if it hasn't a size yet, as it needs a font() and bounds(), or a grid(). Nothing's written then
    uix_result write(const void* data, size_t size) {
        if (!this->ready()) return m_result;
        if (data == nullptr || size == 0) return uix_result::success;
        const bool seen = measured();
        const bool follows = m_follow && (!seen || scroll_y() >= screen_top() || scroll_dimensions().height == 0);
        if (seen) invalidate_cursor();
        m_all = false;
        m_y = -1;
        this->feed((const uint8_t*)data, size);
        flush();
        const uint32_t gone = this->dropped();
        if (!seen) return uix_result::success;
        if (follows) show_screen();
        else content_changed();
        if (gone != 0 && !follows) {
            // (so that what's being read stays where it is, for as long as there is any of it)
            scroll_to(scroll_x(), scroll_y() - int32_t(gone) * m_cells.height, false);
            this->invalidate();
        }
        invalidate_cursor();
        return uix_result::success;
    }
    /// @brief Writes to it.
    /// @param text the text, null-terminated, in encoding(), with escape codes in it
    /// @return the same as the other write()
    uix_result write(const char* text) { return write(text, text != nullptr ? this->encoder().byte_length(text) : 0); }
    /// @brief Clears the screen and the history, and puts everything that escape codes change back as it was, but for the colors and the cursor's looks.
    void reset() {
        if (!this->ready()) return;
        this->full_reset();
        m_blinking = false;
        content_changed();
        if (measured()) show_screen();
        this->invalidate();
    }

    /// @brief How many columns and rows there are now.
    /// @return the number of columns, and of rows, or 0 by 0 if it hasn't a size yet
    size16 grid() const { return this->ready() ? size16(uint16_t(this->core_columns()), uint16_t(this->core_rows())) : size16(0, 0); }
    /// @brief Sets how many columns and rows there are, whatever the size of the control. Lines wrap at the last column.
    ///
    /// What's on it stays, and isn't wrapped again.
    /// @param columns the number of columns, or 0 for as many as fit
    /// @param rows the number of rows, or 0 for as many as fit
    void grid(uint16_t columns, uint16_t rows) {
        m_want_columns = columns;
        m_want_rows = rows;
        update_grid();
    }
    /// @brief The size of each character's place.
    /// @return the size in pixels
    size16 cell_dimensions() const { return measured() ? size16(uint16_t(m_cells.width), uint16_t(m_cells.height)) : size16(0, 0); }
    /// @brief The most lines that are kept once they've gone off the top.
    /// @return the number of lines
    uint32_t history() const { return m_want_history; }
    /// @brief Sets how many lines are kept once they've gone off the top, to be scrolled back to. It's none to begin with.
    /// @param lines the number of lines. All of their memory is taken at once
    void history(uint32_t lines) {
        m_want_history = lines;
        update_grid();
    }
    /// @brief How many lines there are in the history now.
    /// @return the number of lines
    uint32_t history_size() const { return this->used(); }
    /// @brief Whether writing scrolls it to the cursor.
    /// @return true if it does
    bool follow() const { return m_follow; }
    /// @brief Sets whether writing scrolls it to the cursor. It does to begin with, unless the user's scrolled back. For a picture that's looked at from the top, turn it off.
    /// @param value true if it does
    void follow(bool value) { m_follow = value; }

    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_font; }
    /// @brief Sets the font.
    /// @param value a monospaced font (it must outlive the control). With any other, each letter is in the middle of a place as wide as an M
    void font(const uix::font& value) {
        m_font = &value;
        update_grid();
    }
    /// @brief The size that was asked for.
    /// @return the size in pixels, or 0 for the largest that the grid() fits at
    fixed24_8 font_size() const { return m_font_size; }
    /// @brief Sets the font's size: 16 to begin with.
    /// @param value the size in pixels, or 0 for the largest that the grid() fits the control at. (With no grid(), that's 80 by 24)
    void font_size(coord value) {
        const fixed24_8 v = value;
        m_font_size = v.raw < 0 ? fixed24_8() : v;
        update_grid();
    }
    /// @brief The size that it's drawn at: font_size(), or what fits.
    /// @return the size in pixels
    fixed24_8 actual_font_size() const { return m_cells.size; }
    /// @brief Whether boxes and blocks are drawn by uix, and not from the font.
    /// @return true if they are
    bool draws_boxes() const { return m_shapes; }
    /// @brief Sets whether lines, boxes, blocks and shades are drawn by uix, and not from the font. They are to begin with, so that they always
    /// meet, and the font needn't have them. Turn it off for a font that was made for this, such as a PC's 8 by 16 one at its own size.
    /// @param value true if they are
    void draws_boxes(bool value) {
        m_shapes = value;
        this->invalidate();
    }
    /// @brief Sets where the font's measurements are kept from one time to the next. Several controls can share one.
    /// @param value the cache, or null
    void layout_cache(text_layout_cache* value) { m_cache = value; }

    /// @brief How what's written is encoded.
    /// @return the encoding
    const text_encoder& encoding() const { return this->encoder(); }
    /// @brief Sets how what's written is encoded: UTF-8 to begin with. What's typed is sent in it too.
    ///
    /// If it has symbols for control codes, as text_encoding::cp437 does, then the codes that do nothing on a PC are drawn as those.
    /// @param value the encoding (it must outlive the control)
    void encoding(const text_encoder& value) { this->encoder(value); }
    /// @brief Which terminal it behaves as.
    /// @return the dialect
    console_dialect dialect() const { return this->get_dialect(); }
    /// @brief Sets which terminal it behaves as, where they differ: a VT102 to begin with.
    /// @param value the dialect
    void dialect(console_dialect value) { this->set_dialect(value); }
    /// @brief Whether a newline goes back to the first column too.
    /// @return true if it does
    bool newline_returns() const { return this->get_newline(); }
    /// @brief Sets whether a newline goes back to the first column too, for text that has "\n" at the ends of its lines, and not "\r\n". Escape codes can change this.
    /// @param value true if it does
    void newline_returns(bool value) { this->set_newline(value); }

    /// @brief The palette. To change it, use color(), or the other palette().
    /// @return the palette. The first 8 are black, red, green, yellow, blue, magenta, cyan and white, and the next 8 are those but brighter
    const palette_type& palette() const { return m_palette; }
    /// @brief Sets the whole palette. What's been written already changes too.
    /// @param value the palette. It's copied
    void palette(const palette_type& value) {
        m_palette = value;
        this->invalidate();
    }
    /// @brief One of the palette's colors.
    /// @param index which one
    /// @return the color
    gfx::rgb_pixel<24> color(size_t index) const {
        rgb_type c;
        (void)m_palette.map(gfx::helpers::index_pixel<typename palette_type::pixel_type>(index & (palette_type::size - 1)), &c);
        return c;
    }
    /// @brief Sets one of the palette's colors. What's been written in it already changes too.
    /// @param index which one
    /// @param value the color
    void color(size_t index, gfx::rgb_pixel<24> value) {
        if (index >= palette_type::size || value == color(index)) return;
        (void)m_palette.map(gfx::helpers::index_pixel<typename palette_type::pixel_type>(index), value);
        this->invalidate();
    }
    /// @brief The color of text that isn't given one.
    /// @return the color
    uix_pixel foreground_color() const { return m_fore_set ? m_fore : entry(7); }
    /// @brief Sets the color of text that isn't given one. Until then, it's number 7 in the palette.
    /// @param value the color
    void foreground_color(uix_pixel value) {
        m_fore = value;
        m_fore_set = true;
        this->invalidate();
    }
    /// @brief The color behind text that isn't given one, and around it.
    /// @return the color
    uix_pixel background_color() const { return m_back_set ? m_back : entry(0); }
    /// @brief Sets the color behind text that isn't given one, and around it. Until then, it's number 0 in the palette.
    /// @param value the color. What's behind the control shows through one that isn't opaque
    void background_color(uix_pixel value) {
        m_back = value;
        m_back_set = true;
        this->invalidate();
    }
    /// @brief Whether bold text in the first 8 colors is in the bright ones.
    /// @return true if it is
    bool bold_is_bright() const { return m_bold_bright; }
    /// @brief Sets whether bold text in the first 8 colors is in the bright ones. It is to begin with, and it's the only way that bold shows.
    /// @param value true if it is
    void bold_is_bright(bool value) {
        m_bold_bright = value;
        this->invalidate();
    }
    /// @brief Whether blinking text has a bright background, and doesn't blink.
    /// @return true if it does
    bool ice_colors() const { return this->ice(); }
    /// @brief Sets whether blinking text has a bright background instead: iCE colors, which some ANSI art is drawn in. (The flags in its SAUCE record say so.) The escape code for it is ESC [ ? 33 h.
    /// @param value true if it does
    void ice_colors(bool value) {
        this->ice(value);
        this->invalidate();
    }

    /// @brief Where the cursor is.
    /// @return the column and the row, from 0
    point16 cursor() const { return point16(uint16_t(this->cursor_x()), uint16_t(this->cursor_y())); }
    /// @brief Whether the cursor's shown.
    /// @return true if it is
    bool cursor_visible() const { return this->shown(); }
    /// @brief Sets whether the cursor's shown. Escape codes can change this.
    /// @param value true if it is
    void cursor_visible(bool value) {
        this->shown(value);
        invalidate_cursor();
    }
    /// @brief What the cursor looks like.
    /// @return the style
    console_cursor cursor_style() const { return m_cursor_style; }
    /// @brief Sets what the cursor looks like. Escape codes can change this.
    /// @param value the style
    /// @param blinks whether it blinks. It only does while the console has the focus
    void cursor_style(console_cursor value, bool blinks = true) {
        set_cursor(value, blinks);
        invalidate_cursor();
    }
    /// @brief What's in one place.
    /// @param column the column, from 0
    /// @param row the row, from 0. Less than 0 is in the history: -1 is the last line to have gone off the top
    /// @return what's there, or a space if it's outside
    console_cell cell(int column, int row) const {
        console_cell r{' ', 0, foreground_color(), background_color()};
        if (!this->ready() || column < 0 || column >= this->core_columns() || row >= this->core_rows() || row < -int(this->used())) return r;
        const cell_type c = cell_at(uint32_t(int(this->used()) + row), column);
        r.character = c.character;
        r.attributes = c.attributes;
        colors(c, false, &r.foreground, &r.background);
        return r;
    }

    /// @brief Sets what receives the keys that are typed while it has the focus, and what it answers when it's asked something (where the cursor is, say).
    /// Until then it doesn't take keys, and can't have the focus. **It doesn't show what's typed**, as what's at the other end does that, unless it's local_echo().
    /// @param callback the callback, or null
    /// @param state something for it, or null
    void on_input_callback(on_input_callback_type callback, void* state = nullptr) {
        m_on_input = callback;
        m_on_input_state = state;
        this->focusable(callback != nullptr);
        invalidate_cursor();
    }
    /// @brief Whether what's typed is written to it as well as sent.
    /// @return true if it is
    bool local_echo() const { return m_echo; }
    /// @brief Sets whether what's typed is written to it as well as sent.
    /// @param value true if it is
    void local_echo(bool value) { m_echo = value; }
};
}  // namespace uix
#endif
