#ifndef UIX_LIST_HPP
#define UIX_LIST_HPP
/// @file uix_list.hpp
/// Lists: list and drop_down.
#include "uix_scroll.hpp"

namespace uix {
/// @brief Rows of text that scroll. Only the rows that show are drawn, or asked for, so it can be as long as you
/// like.
///
/// One that's selectable() has a row that a tap changes, with a value_changed. In any list, selected() is the
/// row that was tapped last, by the time that the click is sent.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class list : public control<SurfaceType>, public scroll_area {
   public:
    /// @brief Says what a row's text is.
    /// @param index which row, from 0
    /// @param state what was given with the callback
    /// @return the text, in UTF-8. It has to be good until the next call
    typedef const char* (*on_item_callback_type)(size_t index, void* state);

   private:
    const char* const* m_strings;
    on_item_callback_type m_on_item;
    void* m_on_item_state;
    size_t m_count;
    const uix::font* m_font;
    fixed24_8 m_font_size;
    int16_t m_row, m_margin;
    int32_t m_selected, m_pressed;
    bool m_selectable, m_lines;
    struct item_at final {
        const list* rows;
        const char* operator()(size_t index) const { return rows->item(index); }
    };

    int32_t row_at(const event& e) const {
        const spoint16 p = this->to_local(e.location);
        if (!this->hit(p)) return -1;
        const int32_t y = p.y + scroll_y();
        return y < 0 || y / row_height() >= int32_t(m_count) ? -1 : y / row_height();
    }
    void invalidate_row(int32_t row) {
        if (row < 0) return;
        const int64_t y = int64_t(row) * row_height() - scroll_y();
        if (y > -row_height() && y < this->dimensions().height) this->invalidate(srect16(0, int16_t(y), int16_t(this->dimensions().width - 1), int16_t(y + row_height() - 1)));
    }
    void press(int32_t row) {
        if (row == m_pressed) return;
        invalidate_row(m_pressed);
        m_pressed = row;
        invalidate_row(row);
    }
    // up and down go through the rows, and on to the next control past the last of them. Enter's a click
    bool key(const event& e) {
        const int32_t last = int32_t(m_count) - 1, page = this->dimensions().height / row_height() < 2 ? 1 : this->dimensions().height / row_height() - 1;
        int32_t to = m_selected;
        if (e.activates()) {
            if (m_selected < 0 || e.repeat) return m_selected >= 0;
            event clicked = e;
            clicked.type = event_type::click;
            clicked.target = this;
            (void)this->raise(clicked);
            return true;
        }
        switch (e.key) {
            case key_code::up: to = to < 0 ? last : to - 1; break;
            case key_code::down: to = to + 1; break;
            case key_code::page_up: to = to - page < 0 ? 0 : to - page; break;
            case key_code::page_down: to = to + page > last ? last : to + page; break;
            case key_code::home: to = 0; break;
            case key_code::end: to = last; break;
            default: return false;
        }
        if (to < 0 || to > last) return false;
        if (to != m_selected) {
            selected(to);
            if (!m_selectable) this->invalidate();
            show(to);
            if (m_selectable) {
                event changed = e;
                changed.type = event_type::value_changed;
                changed.target = this;
                (void)this->raise(changed);
            }
        }
        return true;
    }
    void changed() {
        if (m_selected >= int32_t(m_count)) m_selected = -1;
        m_pressed = -1;
        content_changed();
        this->invalidate();
    }

   protected:
    scroll_area* scrolled_area() override { return this; }
    control_base& scrolled_control() override { return *this; }
    void content_dimensions(int32_t* out_width, int32_t* out_height) override {
        *out_width = this->dimensions().width;
        *out_height = int32_t(int64_t(m_count) * row_height());
    }
    void on_scroll() override { this->invalidate(); }
    void on_resize() override { content_changed(); }
    bool edited_by(edit_keys* out_keys) const override {
        *out_keys = edit_keys{key_code::up, key_code::down, key_code::enter};
        return m_count != 0;
    }
    bool on_event(const event& e) override {
        if (e.target != this) return false;
        switch (e.type) {
            case event_type::press:
            case event_type::move: press(row_at(e)); break;
            case event_type::release:
            case event_type::cancel: press(-1); break;
            case event_type::click: {
                if (e.pointer == nullptr) break;  // (enter, on the row that's selected already)
                const int32_t row = row_at(e);
                if (row < 0) return true;  // past the last of them
                const bool is_new = row != m_selected;
                selected(row);
                if (!m_selectable || !is_new) break;
                event changed = e;
                changed.type = event_type::value_changed;
                (void)this->raise(changed);
                break;
            }
            case event_type::key_press: return key(e);
            default: break;
        }
        return false;
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style();
        const control_style& pressed = this->style(true);
        const srect16 all(spoint16(0, 0), this->dimensions());
        const srect16& clip = context.clip;
        const int w = this->dimensions().width, h = this->dimensions().height, high = row_height();
        helpers::fill(destination, clip, s.background, all, context.scratch());
        const int32_t top = scroll_y();
        int32_t row = (clip.y1 + top) / high;
        if (row < 0 || clip.y1 + top < 0) row = 0;
        default_text_layout layout(text_justify::center_left, text_wrap::none);
        for (; row < int32_t(m_count); ++row) {
            const int32_t y = int32_t(int64_t(row) * high - top);
            if (y > clip.y2) break;
            const srect16 r(0, int16_t(y), int16_t(w - 1), int16_t(y + high - 1));
            // (with keys, there's no telling where they are without it)
            const bool on = row == m_selected && (m_selectable || this->editing() || &s == &this->theme().focused);
            const control_style& look = row == m_pressed ? pressed : s;
            if (row == m_pressed || on) helpers::fill(destination, r.crop(clip), on ? look.accent : look.background, r, context.scratch());
            if (m_lines && !on) helpers::fill(destination, srect16(0, r.y2, int16_t(w - 1), r.y2), s.border.color());
            const char* const text = m_strings != nullptr ? m_strings[row] : m_on_item != nullptr ? m_on_item(size_t(row), m_on_item_state) : nullptr;
            if (text == nullptr || m_font == nullptr) continue;
            text_info info(text, *m_font);
            info.font_size = m_font_size;
            const srect16 t(m_margin, r.y1, int16_t(w - 1 - m_margin), r.y2);
            if (t.x2 < t.x1) continue;
            helpers::text(destination, t, info, layout, look.foreground, r, context);
        }
        for (int i = 0; i < int(s.border_width) && i * 2 < w && i * 2 < h; ++i) (void)gfx::draw::fast_rectangle(destination, all.inflate(int16_t(-i), int16_t(-i)), helpers::to_pixel(destination, s.border.color()));
        paint_bars(destination, context, s.foreground.color());
    }

   public:
    /// @brief What items() returns: a range of the rows' text, that's random access.
    using items_type = gfx::range<gfx::index_iterator<item_at>>;
    /// @brief An empty one.
    list() : m_strings(nullptr), m_on_item(nullptr), m_on_item_state(nullptr), m_count(0), m_font(nullptr), m_font_size(16), m_row(0), m_margin(8), m_selected(-1), m_pressed(-1), m_selectable(false), m_lines(true) {
        scroll_ways(false, true);
        this->focusable(true);
    }
    bool opaque() const override { return this->style().background.opaque(); }
    /// @brief Sets the rows.
    /// @param strings their text, in UTF-8. **Neither it nor the array's copied**
    /// @param count how many there are
    void items(const char* const* strings, size_t count) {
        m_strings = strings;
        m_on_item = nullptr;
        m_count = strings != nullptr ? count : 0;
        changed();
    }
    /// @brief Sets the rows.
    /// @param strings their text, in UTF-8. **Neither it nor the array's copied**
    template <size_t Count>
    void items(const char* const (&strings)[Count]) { items(&strings[0], Count); }
    /// @brief Not a temporary array, as in items({"One", "Two"}): it's pointed at, and would be gone. Give it a name, and make it static.
    /// @param strings the array
    template <size_t Count>
    void items(const char* const (&&strings)[Count]) = delete;
    /// @brief Sets what says the rows' text, as each is drawn.
    /// @param callback the callback
    /// @param count how many rows there are
    /// @param state something for the callback, or null
    void items(on_item_callback_type callback, size_t count, void* state = nullptr) {
        m_strings = nullptr;
        m_on_item = callback;
        m_on_item_state = state;
        m_count = callback != nullptr ? count : 0;
        changed();
    }
    /// @brief The rows' text, to go over: for (const char* text : choices.items()) ...
    /// @return the text of each. From a callback, each is good until the next is asked for
    items_type items() const { return items_type(gfx::index_iterator<item_at>(item_at{this}, 0), gfx::index_iterator<item_at>(item_at{this}, m_count)); }
    /// @brief The number of rows.
    /// @return the number of rows
    size_t count() const { return m_count; }
    /// @brief A row's text.
    /// @param index which row
    /// @return the text, or null
    const char* item(size_t index) const { return index >= m_count ? nullptr : m_strings != nullptr ? m_strings[index] : m_on_item(index, m_on_item_state); }
    /// @brief Whether a row stays marked once it's tapped.
    /// @return true if it does
    bool selectable() const { return m_selectable; }
    /// @brief Sets whether a row stays marked once it's tapped.
    /// @param value true if it does
    void selectable(bool value) {
        m_selectable = value;
        this->invalidate();
    }
    /// @brief The row that's selected, or was tapped last.
    /// @return the row, or -1 for none
    int32_t selected() const { return m_selected; }
    /// @brief Selects a row. There's no value_changed for that: it's for when the user does.
    /// @param value the row, or -1 for none
    void selected(int32_t value) {
        if (value < 0 || value >= int32_t(m_count)) value = -1;
        if (value == m_selected) return;
        if (m_selectable) invalidate_row(m_selected);
        m_selected = value;
        if (m_selectable) invalidate_row(value);
    }
    /// @brief Scrolls just far enough for a row to show.
    /// @param index the row
    /// @param smooth whether to go there gradually
    void show(int32_t index, bool smooth = true) {
        if (index < 0 || index >= int32_t(m_count)) return;
        const int32_t top = index * row_height(), room = this->dimensions().height;
        if (top < scroll_y()) scroll_to(0, top, smooth);
        else if (top + row_height() > scroll_y() + room) scroll_to(0, top + row_height() - room, smooth);
    }
    /// @brief Whether there's a line under each row.
    /// @return true if there is
    bool lines() const { return m_lines; }
    /// @brief Sets whether there's a line under each row.
    /// @param value true if there is
    void lines(bool value) {
        m_lines = value;
        this->invalidate();
    }
    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_font; }
    /// @brief Sets the font.
    /// @param value the font (it must outlive the list)
    void font(const uix::font& value) {
        m_font = &value;
        this->invalidate();
    }
    /// @brief The font's size.
    /// @return the size in pixels
    fixed24_8 font_size() const { return m_font_size; }
    /// @brief Sets the font's size: 16 to begin with.
    /// @param value the size in pixels
    void font_size(coord value) {
        m_font_size = value;
        changed();
    }
    /// @brief How high a row is.
    /// @return the height in pixels
    int row_height() const { return m_row > 0 ? m_row : int(m_font_size.raw >> 8) * 2 < 8 ? 8 : int(m_font_size.raw >> 8) * 2; }
    /// @brief Sets how high a row is.
    /// @param value the height in pixels, or 0 for twice the font's
    void row_height(int value) {
        m_row = int16_t(value < 0 ? 0 : value);
        changed();
    }
    /// @brief Sets the space beside the text: 8 pixels to begin with.
    /// @param value the space in pixels
    void margin(int16_t value) {
        m_margin = value;
        this->invalidate();
    }
};

/// @brief One of several things, with a list to choose from that opens over everything else. Choosing
/// sends value_changed. Touching anywhere outside of the list closes it.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class drop_down : public control<SurfaceType> {
    // covers everything while it's open, so that nothing under it is touched
    struct cover final : public panel<SurfaceType> {
        drop_down& owner;
        explicit cover(drop_down& o) : owner(o) {}
        bool modal() const override { return true; }
        bool holds(bool) const override { return true; }
        bool on_event(const event& e) override {
            if (e.target == this) {
                if (e.type == event_type::press) owner.close();
                return true;
            }
            if (e.type == event_type::value_changed) {
                event changed = e;
                changed.target = &owner;
                owner.invalidate();
                (void)owner.raise(changed);
            } else if (e.type == event_type::click && owner.m_list.selected() >= 0) {
                owner.close();
            } else if (e.type == event_type::key_press && (e.key == key_code::escape || e.key == key_code::tab || e.key == key_code::next || e.key == key_code::previous)) {
                // (it has the keys until it's closed)
                owner.close();
            }
            return true;
        }
    };
    cover m_cover;
    list<SurfaceType> m_list;
    const char* m_hint;
    uint8_t m_rows;
    bool m_pressed;

   protected:
    const box_style* shadowed() const override { return &this->style(m_pressed); }
    bool on_event(const event& e) override {
        const bool was = m_pressed;
        switch (e.type) {
            case event_type::press:
            case event_type::move: m_pressed = this->hit(this->to_local(e.location)); break;
            case event_type::release:
            case event_type::cancel: m_pressed = false; break;
            case event_type::click: open(); return true;
            case event_type::key_press:
                if (!e.activates()) return false;
                if (!e.repeat) open();
                return true;
            default: return false;
        }
        if (was != m_pressed) this->invalidate();
        return true;
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style(m_pressed);
        const int w = this->dimensions().width, h = this->dimensions().height;
        const srect16 all(spoint16(0, 0), this->dimensions());
        helpers::box(destination, all, s, context.scratch(), context.clip);
        // the arrow
        const auto at = [](int32_t raw) { return fixed24_8::from_raw(raw); };  // (pixels times 256)
        const int32_t a = h * 256 / 7 < 768 ? 768 : h * 256 / 7, x = w * 256 - h * 141, y = (h - 1) * 128, half = a * 11 / 20, wide = a * 2 / 5 < 384 ? 384 : a * 2 / 5;
        const pointfx points[3] = {pointfx(at(x - a), at(y - half)), pointfx(at(x), at(y + half)), pointfx(at(x + a), at(y - half))};
        helpers::with_paint(s.foreground, all, [&](const auto& p) { (void)gfx::draw::polyline(destination, const_pathfx(points), p, coord(at(wide)), line_cap::round, line_join::round, 4, context.scratch(), context.clip); });
        const char* const text = m_list.selected() >= 0 ? m_list.item(size_t(m_list.selected())) : m_hint;
        const srect16 t(8, 0, int16_t(((x - a) >> 8) - 4), int16_t(h - 1));
        if (text == nullptr || m_list.font() == nullptr || t.x2 < t.x1) return;
        text_info info(text, *m_list.font());
        info.font_size = m_list.font_size();
        const default_text_layout layout(text_justify::center_left, text_wrap::none);
        const uix_paint color = m_list.selected() >= 0 || !s.foreground.solid() ? s.foreground : uix_paint(s.foreground.color().template channel<channel_name::A>(140));
        helpers::text(destination, t, info, layout, color, all, context);
    }

   public:
    /// @brief One with nothing to choose from.
    drop_down() : m_cover(*this), m_hint(nullptr), m_rows(5), m_pressed(false) {
        this->focusable(true);
        m_list.selectable(true);
        m_cover.controls().push_back(m_list);
    }
    /// @brief The list that opens, to set its rows and its font, which are the drop_down's too.
    /// @return the list. (uix places it, and hears of its events)
    list<SurfaceType>& items() { return m_list; }
    /// @brief What's chosen.
    /// @return the row, or -1 for nothing
    int32_t selected() const { return m_list.selected(); }
    /// @brief Chooses something. There's no value_changed for that: it's for when the user does.
    /// @param value the row, or -1 for nothing
    void selected(int32_t value) {
        m_list.selected(value);
        this->invalidate();
    }
    /// @brief What it says when nothing's chosen.
    /// @return the text, or null
    const char* hint() const { return m_hint; }
    /// @brief Sets what it says when nothing's chosen.
    /// @param value the text, in UTF-8. **It isn't copied**
    void hint(const char* value) {
        m_hint = value;
        this->invalidate();
    }
    /// @brief The most rows that show at a time.
    /// @return the number of rows
    uint8_t rows() const { return m_rows; }
    /// @brief Sets the most rows that show at a time: 5 to begin with. The rest scroll.
    /// @param value the number of rows
    void rows(uint8_t value) { m_rows = value < 1 ? uint8_t(1) : value; }
    /// @brief Whether the list's open.
    /// @return true if it is
    bool is_open() const { return m_cover.parent() != nullptr; }
    /// @brief Opens the list, under this or over it, wherever there's more room.
    void open() {
        if (is_open() || m_list.count() == 0) return;
        const spoint16 zero = this->to_local(spoint16(0, 0)), at(int16_t(-zero.x), int16_t(-zero.y));  // where it is on the display
        m_cover.theme(&this->theme());
        if (!this->show_over(m_cover)) return;
        const int high = this->dimensions().height, all = m_cover.dimensions().height;
        const size_t shown = m_list.count() < m_rows ? m_list.count() : m_rows;
        int want = int(shown) * m_list.row_height();
        const int under = all - at.y - high, over = at.y;
        const bool below = want <= under || under >= over;
        const int room = below ? under : over;
        if (want > room) want = room;
        const int y = below ? at.y + high : at.y - want;
        m_list.bounds(srect16(at.x, int16_t(y), int16_t(at.x + this->dimensions().width - 1), int16_t(y + want - 1)));
        m_list.scroll_to(0, m_list.scroll_y(), false);
        m_list.show(m_list.selected(), false);
        if (this->focused()) (void)m_list.focus();
    }
    /// @brief Closes the list.
    void close() {
        const bool had = m_list.focused();
        this->hide_over(m_cover);
        if (had) (void)this->focus();
    }
};
}  // namespace uix
#endif
