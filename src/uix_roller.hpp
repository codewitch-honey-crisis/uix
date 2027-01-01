#ifndef UIX_ROLLER_HPP
#define UIX_ROLLER_HPP
/// @file uix_roller.hpp
/// Wheels to choose from.
#include "uix_scroll.hpp"

namespace uix {
/// @brief One of several things, on a wheel that turns under a finger and comes to rest on a row. The one in the middle is what's chosen.
///
/// value_changed is sent once it's been let go of and is on its way to where it'll rest, and not for the rows that it goes by.
/// As with a list, only the rows that show are drawn or asked for.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class roller : public control<SurfaceType>, public scroll_area {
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
    int16_t m_row;
    int32_t m_selected, m_to;

    int top() const { return (this->dimensions().height - row_height()) / 2; }
    void place() {
        snap(0, row_height());
        scroll_to(0, m_selected < 0 ? 0 : m_selected * row_height(), false);
        this->invalidate();
    }
    void items_changed() {
        m_selected = m_count == 0 ? -1 : m_selected < 0 ? 0 : m_selected >= int32_t(m_count) ? int32_t(m_count) - 1 : m_selected;
        place();
    }
    void choose(int32_t row, const event& e) {
        scroll_to(0, row * row_height());
        if (row == m_selected) return;
        m_selected = row;
        event changed = e;
        changed.type = event_type::value_changed;
        changed.target = this;
        (void)this->raise(changed);
    }

   protected:
    scroll_area* scrolled_area() override { return this; }
    control_base& scrolled_control() override { return *this; }
    // (there's room before the first and after the last, for them to be in the middle)
    void content_dimensions(int32_t* out_width, int32_t* out_height) override {
        *out_width = this->dimensions().width;
        *out_height = (m_count == 0 ? 0 : int32_t(int64_t(m_count - 1) * row_height())) + this->dimensions().height;
    }
    void on_scroll() override { this->invalidate(); }
    void on_resize() override { place(); }
    bool settle(int32_t* x, int32_t* y) override {
        (void)scroll_area::settle(x, y);
        m_to = *y / row_height();
        return true;
    }
    void on_settle() override {
        if (m_count == 0) return;
        event e = {};
        if (this->display() != nullptr) e.time = this->display()->now();
        choose(m_to, e);
    }
    bool edited_by(edit_keys* out_keys) const override {
        *out_keys = edit_keys{key_code::up, key_code::down};
        return m_count != 0;
    }
    const box_style* shadowed() const override { return &this->style(); }
    bool on_event(const event& e) override {
        if (e.type == event_type::click && e.pointer != nullptr) {
            const int32_t y = this->to_local(e.location).y - top() + scroll_y();
            if (y >= 0 && y / row_height() < int32_t(m_count)) choose(y / row_height(), e);
            return false;
        }
        if (e.type != event_type::key_press || m_count == 0) return false;
        const int32_t last = int32_t(m_count) - 1, page = this->dimensions().height / row_height() < 2 ? 1 : this->dimensions().height / row_height() - 1;
        int32_t to = m_selected;
        switch (e.key) {
            case key_code::up: to = to - 1; break;
            case key_code::down: to = to + 1; break;
            case key_code::page_up: to = to - page < 0 ? 0 : to - page; break;
            case key_code::page_down: to = to + page > last ? last : to + page; break;
            case key_code::home: to = 0; break;
            case key_code::end: to = last; break;
            default: return false;
        }
        // (past an end it's for the focus, as with a list)
        if (to < 0 || to > last) return false;
        choose(to, e);
        return true;
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style();
        const srect16 all(spoint16(0, 0), this->dimensions());
        const int w = this->dimensions().width, h = this->dimensions().height, high = row_height(), middle = top(), edge = s.border_width;
        helpers::box(destination, all, s, context.scratch(), context.clip);
        const srect16 in = all.inflate(int16_t(-edge), int16_t(-edge));
        if (in.x2 < in.x1 || in.y2 < in.y1 || !in.intersects(context.clip) || m_count == 0) return;
        paint_context inner = context;
        inner.clip = in.crop(context.clip);
        const srect16 band(int16_t(edge + 2), int16_t(middle), int16_t(w - edge - 3), int16_t(middle + high - 1));
        helpers::box(destination, band, s.accent, uix_paint(), 0, s.radius, context.scratch(), inner.clip);
        if (m_font != nullptr) {
            // (a surface that's only the inside, so that the rows are cut off at the outline)
            const srect16 target = destination.target_bounds();
            SurfaceType inside(destination.target(), target, inner.clip.offset(target.x1, target.y1));
            const default_text_layout layout(text_justify::center, text_wrap::none);
            const int32_t y0 = middle - scroll_y();
            int32_t row = (inner.clip.y1 - y0) / high - 1;
            for (row = row < 0 ? 0 : row; row < int32_t(m_count); ++row) {
                const int32_t y = y0 + row * high;
                if (y > inner.clip.y2) break;
                const char* const text = item(size_t(row));
                if (text == nullptr) continue;
                // the further from the middle, the fainter
                const int32_t off = y > middle ? y - middle : middle - y;
                const int32_t alpha = 255 - off * 190 / (h / 2 + high / 2);
                text_info info(text, *m_font);
                info.font_size = m_font_size;
                helpers::text(inside, srect16(int16_t(edge + 4), int16_t(y), int16_t(w - edge - 5), int16_t(y + high - 1)), info, layout, helpers::faded(s.foreground, alpha < 50 ? 50 : int(alpha)), all, inner);
            }
        }
    }

   public:
    /// @brief An empty one.
    roller() : m_strings(nullptr), m_on_item(nullptr), m_on_item_state(nullptr), m_count(0), m_font(nullptr), m_font_size(16), m_row(0), m_selected(-1), m_to(0) {
        scroll_ways(false, true);
        snap(0, row_height());
        this->focusable(true);
    }
    bool opaque() const override { return this->style().background.opaque() && this->style().radius == 0; }
    /// @brief Sets the rows. The first is chosen, if there was nothing before.
    /// @param strings their text, in UTF-8. **Neither it nor the array's copied**
    /// @param count how many there are
    void items(const char* const* strings, size_t count) {
        m_strings = strings;
        m_on_item = nullptr;
        m_count = strings != nullptr ? count : 0;
        items_changed();
    }
    /// @brief Sets the rows.
    /// @param strings their text, in UTF-8. **Neither it nor the array's copied**
    template <size_t Count>
    void items(const char* const (&strings)[Count]) { items(&strings[0], Count); }
    /// @brief Not a temporary array: it's pointed at, and would be gone. Give it a name, and make it static.
    /// @param strings the array
    template <size_t Count>
    void items(const char* const (&&strings)[Count]) = delete;
    /// @brief Sets what says the rows' text, as each is drawn: for the hours, say, or the years.
    /// @param callback the callback
    /// @param count how many rows there are
    /// @param state something for the callback, or null
    void items(on_item_callback_type callback, size_t count, void* state = nullptr) {
        m_strings = nullptr;
        m_on_item = callback;
        m_on_item_state = state;
        m_count = callback != nullptr ? count : 0;
        items_changed();
    }
    /// @brief The number of rows.
    /// @return the number of rows
    size_t count() const { return m_count; }
    /// @brief A row's text.
    /// @param index which row
    /// @return the text, or null
    const char* item(size_t index) const { return index >= m_count ? nullptr : m_strings != nullptr ? m_strings[index] : m_on_item(index, m_on_item_state); }
    /// @brief The row that's chosen.
    /// @return the row, or -1 if there are none
    int32_t selected() const { return m_selected; }
    /// @brief Chooses a row. There's no value_changed for that: it's for when the user does.
    /// @param value the row
    /// @param smooth whether to go there gradually
    void selected(int32_t value, bool smooth = false) {
        if (value < 0 || value >= int32_t(m_count)) return;
        m_selected = value;
        scroll_to(0, value * row_height(), smooth);
    }
    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_font; }
    /// @brief Sets the font.
    /// @param value the font (it must outlive the roller)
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
        place();
    }
    /// @brief How high a row is.
    /// @return the height in pixels
    int row_height() const { return m_row > 0 ? m_row : int(m_font_size.raw >> 8) * 2 < 8 ? 8 : int(m_font_size.raw >> 8) * 2; }
    /// @brief Sets how high a row is.
    /// @param value the height in pixels, or 0 for twice the font's
    void row_height(int value) {
        m_row = int16_t(value < 0 ? 0 : value);
        place();
    }
};
}  // namespace uix
#endif
