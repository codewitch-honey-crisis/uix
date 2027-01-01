#ifndef UIX_TILE_VIEW_HPP
#define UIX_TILE_VIEW_HPP
/// @file uix_tile_view.hpp
/// Pages to swipe between: tile_view and tab_view.
#include "uix_scroll.hpp"

namespace uix {
/// @brief A page of a tile_view. It's a panel, that the view makes its own size.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class tile : public panel<SurfaceType> {
    uint8_t m_column, m_row;

   public:
    /// @brief One that's somewhere on the view's grid. Two can't be in the same place.
    /// @param column which column, from 0
    /// @param row which row, from 0
    explicit tile(uint8_t column = 0, uint8_t row = 0) : m_column(column), m_row(row) {}
    /// @brief Which column it's in.
    /// @return the column, from 0
    int column() const { return m_column; }
    /// @brief Which row it's in.
    /// @return the row, from 0
    int row() const { return m_row; }
    /// @brief Puts it somewhere else on the grid. Do it before the view has it.
    /// @param column which column, from 0
    /// @param row which row, from 0
    void place(uint8_t column, uint8_t row) {
        m_column = column;
        m_row = row;
    }
};

/// @brief Pages on a grid, each as big as the view, to swipe between: across, down, or both. There's one at a time, and it always comes to
/// rest on one.
///
/// Going to another sends value_changed. Only the tiles that show are visible(), which the view sees to, so the focus and the
/// touches don't go to one that isn't there. What's in a tile can scroll and be dragged as it can anywhere: a swipe that it has no use for
/// is the view's.
///
/// The view can have the focus itself. Then the arrows go to the next tile that way, and an encoder goes through them in the order
/// that they were added in. Page up and page down do that from anything in it.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class tile_view : public panel<SurfaceType>, public scroll_area {
   public:
    /// @brief What's in it.
    using tile_type = tile<SurfaceType>;

   private:
    int m_column, m_row;        // the one that's shown, or on its way
    int m_to_column, m_to_row;  // where settle() said
    bool m_moving;              // (on_scroll isn't to do anything yet)

    tile_type* tile_at(int column, int row) const {
        for (control_base* c = this->first(); c != nullptr; c = c->next()) {
            tile_type* const t = static_cast<tile_type*>(c);
            if (t->column() == column && t->row() == row) return t;
        }
        return nullptr;
    }
    // shows the ones that are in the window
    void show_tiles() {
        const int32_t w = this->dimensions().width, h = this->dimensions().height, x = scroll_x(), y = scroll_y();
        for (control_base *c = this->first(), *next; c != nullptr; c = next) {
            next = c->next();
            const tile_type& t = *static_cast<tile_type*>(c);
            const int32_t tx = t.column() * w - x, ty = t.row() * h - y;
            c->visible(tx < w && tx > -w && ty < h && ty > -h);
        }
    }
    void arrange() {
        const int w = this->dimensions().width, h = this->dimensions().height;
        if (w < 1 || h < 1) return;
        m_moving = true;
        snap(w, h);
        for (control_base* c = this->first(); c != nullptr; c = c->next()) {
            const tile_type& t = *static_cast<tile_type*>(c);
            c->bounds(srect16(spoint16(int16_t(t.column() * w), int16_t(t.row() * h)), this->dimensions()));
        }
        scroll_to(m_column * w, m_row * h, false);
        m_moving = false;
        on_scroll();
    }
    void tell(const event& e) {
        event changed = e;
        changed.type = event_type::value_changed;
        changed.target = this;
        (void)this->raise(changed);
    }

   protected:
    /// @brief Goes to a tile because the user did, and says so.
    /// @param column which column
    /// @param row which row
    /// @param e the event that did it
    /// @return false if there isn't one there
    bool go(int column, int row, const event& e) {
        if (tile_at(column, row) == nullptr) return false;
        if (column == m_column && row == m_row) return true;
        // (the focus can't stay on what's going)
        if (this->focusable()) (void)this->focus();
        m_column = column;
        m_row = row;
        scroll_to(column * this->dimensions().width, row * this->dimensions().height);
        tell(e);
        return true;
    }
    scroll_area* scrolled_area() override { return this; }
    control_base& scrolled_control() override { return *this; }
    void content_dimensions(int32_t* out_width, int32_t* out_height) override {
        int columns = 1, rows = 1;
        for (const control_base* c = this->first(); c != nullptr; c = c->next()) {
            const tile_type& t = *static_cast<const tile_type*>(c);
            if (t.column() >= columns) columns = t.column() + 1;
            if (t.row() >= rows) rows = t.row() + 1;
        }
        *out_width = int32_t(columns) * this->dimensions().width;
        *out_height = int32_t(rows) * this->dimensions().height;
    }
    void on_scroll() override {
        if (m_moving) return;
        const spoint16 was = this->offset(), to = spoint16(int16_t(scroll_x()), int16_t(scroll_y()));
        this->offset(to);
        show_tiles();
        if (to.x != was.x || to.y != was.y) this->invalidate();
    }
    void on_resize() override { arrange(); }
    bool settle(int32_t* x, int32_t* y) override {
        const int w = this->dimensions().width, h = this->dimensions().height;
        m_to_column = m_column;
        m_to_row = m_row;
        if (w < 1 || h < 1) return false;
        // the next one if it was flicked, or else the nearest. It's one at a time, however fast
        const auto pick = [](int32_t at, int32_t rest, int size, int from) {
            const int32_t flick = rest - at, least = size / 8;
            const int32_t to = flick > least ? at / size + 1 : flick < -least ? (at + size - 1) / size - 1 : (at + size / 2) / size;
            return to > from + 1 ? from + 1 : to < from - 1 ? from - 1 : int(to);
        };
        const int32_t left = scroll_x() < 0 ? 0 : scroll_x(), top = scroll_y() < 0 ? 0 : scroll_y();
        const int column = pick(left, *x, w, m_column), row = pick(top, *y, h, m_row);
        if (tile_at(column, row) != nullptr) {
            m_to_column = column;
            m_to_row = row;
        }
        *x = m_to_column * w;
        *y = m_to_row * h;
        return true;
    }
    void on_settle() override {
        if (m_to_column == m_column && m_to_row == m_row) return;
        m_column = m_to_column;
        m_row = m_to_row;
        event e = {};
        if (this->display() != nullptr) e.time = this->display()->now();
        tell(e);
    }
    bool edited_by(edit_keys* out_keys) const override {
        *out_keys = edit_keys{key_code::page_up, key_code::page_down};
        return this->focusable() && this->count() > 1;
    }
    bool on_event(const event& e) override {
        if (e.type != event_type::key_press) return false;
        if (e.key == key_code::page_up || e.key == key_code::page_down) {
            const control_base* const now = current();
            const control_base* to = nullptr;
            for (const control_base* c = this->first(); c != nullptr; c = c->next()) {
                if (e.key == key_code::page_up && c->next() == now && now != nullptr) to = c;
                if (e.key == key_code::page_down && c == now) to = c->next();
            }
            return to != nullptr && go(static_cast<const tile_type*>(to)->column(), static_cast<const tile_type*>(to)->row(), e);
        }
        if (e.target != this) return false;
        switch (e.key) {
            case key_code::left: return go(m_column - 1, m_row, e);
            case key_code::right: return go(m_column + 1, m_row, e);
            case key_code::up: return go(m_column, m_row - 1, e);
            case key_code::down: return go(m_column, m_row + 1, e);
            default: return false;
        }
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        panel<SurfaceType>::on_paint(destination, context);
        // there's nothing else to show that it has the focus
        const control_style& s = this->style();
        if (this->editing() || &s == &this->theme().focused) helpers::box(destination, srect16(spoint16(0, 0), this->dimensions()), uix_paint(), s.border, s.border_width < 2 ? 2 : s.border_width, 0, context.scratch(), context.clip);
    }

   public:
    /// @brief An empty one.
    tile_view() : m_column(0), m_row(0), m_to_column(0), m_to_row(0), m_moving(false) { this->focusable(true); }
    /// @brief Sets the tiles, in place of the ones that it had. The first is the one that shows. The array is only read here, so it
    /// can be a temporary one.
    /// @param items the tiles
    template <size_t Count>
    void tiles(tile_type* const (&items)[Count]) {
        while (this->first() != nullptr) {
            control_base& c = *this->first();
            this->unlink(c);
            c.visible(true);
        }
        for (tile_type* t : items) this->link(*this, *t);
        m_column = items[0]->column();
        m_row = items[0]->row();
        arrange();
    }
    /// @brief Adds a tile, after the others. If it's the first, it's the one that shows.
    /// @param value the tile
    void add(tile_type& value) {
        if (this->first() == nullptr) {
            m_column = value.column();
            m_row = value.row();
        }
        this->link(*this, value);
        arrange();
    }
    /// @brief Takes a tile out. If it's the one that shows, the first is shown in its place.
    /// @param value the tile
    void remove(tile_type& value) {
        if (value.parent() != this) return;
        const bool was = &value == current();
        this->unlink(value);
        value.visible(true);
        const tile_type* const other = static_cast<const tile_type*>(this->first());
        if (was && other != nullptr) {
            m_column = other->column();
            m_row = other->row();
        }
        arrange();
    }
    /// @brief The tile that's showing, or that it's on its way to.
    /// @return the tile, or null if there are none
    tile_type* current() const { return tile_at(m_column, m_row); }
    /// @brief Goes to a tile. There's no value_changed for that: it's for when the user does.
    /// @param value the tile, which has to be in this view
    /// @param smooth whether to go there gradually
    void current(const tile_type& value, bool smooth = true) {
        if (value.parent() != this) return;
        m_column = value.column();
        m_row = value.row();
        scroll_to(m_column * this->dimensions().width, m_row * this->dimensions().height, smooth);
        if (!smooth) on_scroll();
    }

   private:
    // (only tiles can be in it)
    using panel<SurfaceType>::controls;
};

/// @brief A page of a tab_view, with the name that's on its tab.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class tab_page : public tile<SurfaceType> {
    const char* m_name;

   public:
    /// @brief A page.
    /// @param name what's on its tab, in UTF-8. **It isn't copied**
    explicit tab_page(const char* name) : m_name(name) {}
    /// @brief What's on its tab.
    /// @return the text
    const char* name() const { return m_name; }
    /// @brief Sets what's on its tab. The view has to be invalidated, if it has it.
    /// @param value the text, in UTF-8. **It isn't copied**
    void name(const char* value) { m_name = value; }
};

/// @brief Pages with a row of tabs to choose them by. They can be swiped between too. Going to another sends value_changed.
///
/// The tabs are one thing to the focus: left and right go through them, and so does an encoder. They share the width evenly, so
/// there's room for a few with short names.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class tab_view final : public panel<SurfaceType> {
   public:
    /// @brief What's in it.
    using page_type = tab_page<SurfaceType>;

   private:
    class pages_view final : public tile_view<SurfaceType> {
        friend class tab_view;
    };
    class tab_bar final : public control<SurfaceType> {
        tab_view& m_owner;
        int m_pressed;

        int tab_at(const event& e) const {
            const spoint16 p = this->to_local(e.location);
            const int n = int(m_owner.page_count());
            if (!this->hit(p) || n == 0) return -1;
            int at = 0;
            while (at < n - 1 && p.x > tab(at).x2) ++at;
            return at;
        }
        srect16 tab(int index) const {
            const int n = int(m_owner.page_count()), w = this->dimensions().width;
            return srect16(int16_t(w * index / n), 0, int16_t(w * (index + 1) / n - 1), int16_t(this->dimensions().height - 1));
        }
        void press(int index) {
            if (index == m_pressed) return;
            m_pressed = index;
            this->invalidate();
        }

       protected:
        bool edited_by(edit_keys* out_keys) const override {
            *out_keys = edit_keys{key_code::left, key_code::right};
            return m_owner.page_count() > 1;
        }
        bool on_event(const event& e) override {
            switch (e.type) {
                case event_type::press:
                case event_type::move: press(tab_at(e)); return true;
                case event_type::release:
                case event_type::cancel: press(-1); return true;
                case event_type::click: (void)m_owner.choose(tab_at(e), e); return true;
                case event_type::key_press: {
                    const int last = int(m_owner.page_count()) - 1, now = m_owner.selected();
                    if (e.key == key_code::left) return m_owner.choose(now - 1, e);
                    if (e.key == key_code::right) return m_owner.choose(now + 1, e);
                    if (e.key == key_code::home) return m_owner.choose(0, e);
                    if (e.key == key_code::end) return m_owner.choose(last, e);
                    return false;
                }
                default: return false;
            }
        }
        void on_paint(SurfaceType& destination, const paint_context& context) override {
            const control_style& s = this->style();
            const control_style& pressed = this->style(true);
            const srect16 all(spoint16(0, 0), this->dimensions());
            const int h = this->dimensions().height;
            helpers::fill(destination, context.clip, s.background, all, context.scratch());
            const default_text_layout layout(text_justify::center, text_wrap::none);
            const int now = m_owner.selected();
            int i = 0;
            for (const control_base* c = m_owner.m_pages.first(); c != nullptr; c = c->next(), ++i) {
                const srect16 r = tab(i);
                if (!r.intersects(context.clip)) continue;
                const control_style& look = i == m_pressed ? pressed : s;
                if (i == m_pressed) helpers::fill(destination, r.crop(context.clip), look.background, r, context.scratch());
                // a line under the one that's chosen, on the side that the pages are
                const int thick = h / 10 < 2 ? 2 : h / 10;
                const srect16 mark = m_owner.m_bottom ? srect16(r.x1, 0, r.x2, int16_t(thick - 1)) : srect16(r.x1, int16_t(h - thick), r.x2, int16_t(h - 1));
                if (i == now && mark.intersects(context.clip)) helpers::fill(destination, mark.crop(context.clip), look.accent, r, context.scratch());
                const char* const name = static_cast<const page_type*>(c)->name();
                if (name == nullptr || m_owner.m_font == nullptr) continue;
                text_info info(name, *m_owner.m_font);
                info.font_size = m_owner.m_font_size;
                helpers::text(destination, srect16(int16_t(r.x1 + 2), 0, int16_t(r.x2 - 2), int16_t(h - 1)), info, layout, helpers::faded(look.foreground, i == now ? 255 : 160), r, context);
            }
            if (&s == &this->theme().focused) helpers::box(destination, all, uix_paint(), s.border, s.border_width, 0, context.scratch(), context.clip);
        }

       public:
        explicit tab_bar(tab_view& owner) : m_owner(owner), m_pressed(-1) { this->focusable(true); }
        bool opaque() const override { return this->style().background.opaque(); }
    };
    tab_bar m_bar;
    pages_view m_pages;
    const uix::font* m_font;
    fixed24_8 m_font_size;
    int16_t m_bar_height;
    bool m_bottom;

    void arrange() {
        const int w = this->dimensions().width, h = this->dimensions().height;
        int high = bar_height();
        if (high > h) high = h;
        if (w < 1 || h < 1) return;
        m_bar.bounds(srect16(0, int16_t(m_bottom ? h - high : 0), int16_t(w - 1), int16_t(m_bottom ? h - 1 : high - 1)));
        m_pages.bounds(srect16(0, int16_t(m_bottom ? 0 : high), int16_t(w - 1), int16_t(m_bottom ? h - high - 1 : h - 1)));
        m_bar.invalidate();
    }
    bool choose(int index, const event& e) {
        if (index < 0 || index >= int(page_count())) return false;
        if (index == selected()) return true;
        // (the pages say so, and then on_event() does)
        return m_pages.go(index, 0, e);
    }

   protected:
    void on_resize() override { arrange(); }
    bool on_event(const event& e) override {
        if (e.type != event_type::value_changed || e.target != &m_pages) return false;
        m_bar.invalidate();
        // (page up and page down, from something in a page that's going)
        if (e.device != nullptr && e.pointer == nullptr) (void)m_bar.focus();
        event changed = e;
        changed.target = this;
        (void)this->raise(changed);
        return true;
    }

   public:
    /// @brief One with no pages, and its tabs at the top.
    tab_view() : m_bar(*this), m_font(nullptr), m_font_size(16), m_bar_height(0), m_bottom(false) {
        m_pages.focusable(false);
        panel<SurfaceType>::controls().push_back(m_pages);
        panel<SurfaceType>::controls().push_back(m_bar);
    }
    /// @brief Sets the pages, in the order of their tabs, in place of the ones that it had. The first is the one that shows.
    /// @param items the pages
    template <size_t Count>
    void pages(page_type* const (&items)[Count]) {
        while (m_pages.first() != nullptr) m_pages.remove(*static_cast<page_type*>(m_pages.first()));
        for (page_type* p : items) add(*p);
        m_pages.current(*items[0], false);
    }
    /// @brief Adds a page, after the others. There can be 255.
    /// @param value the page
    void add(page_type& value) {
        value.place(uint8_t(page_count()), 0);
        m_pages.add(value);
        m_bar.invalidate();
    }
    /// @brief How many pages there are.
    /// @return the number of pages
    size_t page_count() const { return m_pages.count(); }
    /// @brief The page that's showing, or that it's on its way to.
    /// @return the page, from 0, or -1 if there are none
    int selected() const {
        const tile<SurfaceType>* const t = m_pages.current();
        return t != nullptr ? t->column() : -1;
    }
    /// @brief Goes to a page. There's no value_changed for that: it's for when the user does.
    /// @param index the page
    /// @param smooth whether to go there gradually
    void selected(int index, bool smooth = true) {
        for (const control_base* c = m_pages.first(); c != nullptr; c = c->next())
            if (static_cast<const page_type*>(c)->column() == index) m_pages.current(*static_cast<const page_type*>(c), smooth);
        m_bar.invalidate();
    }
    /// @brief The tabs' font.
    /// @return the font, or null
    const uix::font* font() const { return m_font; }
    /// @brief Sets the tabs' font. (What's in the pages has its own.)
    /// @param value the font (it must outlive the view)
    void font(const uix::font& value) {
        m_font = &value;
        m_bar.invalidate();
    }
    /// @brief The font's size.
    /// @return the size in pixels
    fixed24_8 font_size() const { return m_font_size; }
    /// @brief Sets the font's size: 16 to begin with.
    /// @param value the size in pixels
    void font_size(coord value) {
        m_font_size = value;
        arrange();
    }
    /// @brief How high the tabs are.
    /// @return the height in pixels
    int bar_height() const { return m_bar_height > 0 ? m_bar_height : int(m_font_size.raw >> 8) * 9 / 4; }
    /// @brief Sets how high the tabs are.
    /// @param value the height in pixels, or 0 for what goes with the font's size
    void bar_height(int value) {
        m_bar_height = int16_t(value < 0 ? 0 : value);
        arrange();
    }
    /// @brief Whether the tabs are at the bottom.
    /// @return true if they are
    bool at_bottom() const { return m_bottom; }
    /// @brief Sets whether the tabs are at the bottom, or the top.
    /// @param value true for the bottom
    void at_bottom(bool value) {
        m_bottom = value;
        arrange();
    }

   private:
    // (what's in it is its own)
    using panel<SurfaceType>::controls;
};
}  // namespace uix
#endif
