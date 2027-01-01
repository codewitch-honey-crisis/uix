#ifndef UIX_CHECK_BOX_HPP
#define UIX_CHECK_BOX_HPP
/// @file uix_check_box.hpp
/// Things to tick: check_box, and radio_button with its radio_group.
#include "uix_label.hpp"

namespace uix {
class radio_group;

/// @brief What a check_box and a radio_button have in common: something to tick, with text beside it. All of it can be touched, and not
/// only the box.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class check_control : public control<SurfaceType> {
    label_text m_text;
    int16_t m_box;
    bool m_value, m_pressed;

    // the box goes where an icon would
    void changed() {
        const int size = box_size();
        m_text.icon(size16(uint16_t(size), uint16_t(size)), icon_side::left, int16_t(size < 12 ? 4 : size / 3));
        m_text.dirty();
        this->invalidate();
    }

   protected:
    /// @brief One that isn't ticked, with no text.
    check_control() : m_box(0), m_value(false), m_pressed(false) {
        m_text.justify(uix::text_justify::center_left);
        this->focusable(true);
    }
    /// @brief Called when it's been tapped, or pressed with a key.
    /// @param e the event that did it
    virtual void on_pick(const event& e) = 0;
    /// @brief Draws the box, and what's in it.
    /// @param destination the control
    /// @param at where it goes
    /// @param s the style
    /// @param context what to paint with
    virtual void paint_box(SurfaceType& destination, const srect16& at, const control_style& s, const paint_context& context) = 0;
    /// @brief The box's outline: the accent if it's ticked, but for when that has to show that it has the focus.
    /// @param s the style
    /// @return the paint
    const uix_paint& outline(const control_style& s) const { return m_value && &s != &this->theme().focused ? s.accent : s.border; }
    /// @brief Ticks it or not.
    /// @param value true to tick it
    /// @return false if it was like that already
    bool tick(bool value) {
        if (value == m_value) return false;
        m_value = value;
        this->invalidate();
        return true;
    }
    /// @brief Says that the user's changed it.
    /// @param e the event that did it
    void tell(const event& e) {
        event changed = e;
        changed.type = event_type::value_changed;
        changed.target = this;
        (void)this->raise(changed);
    }
    void on_resize() override { changed(); }
    bool on_event(const event& e) override {
        const bool was = m_pressed;
        switch (e.type) {
            case event_type::press:
            case event_type::move: m_pressed = this->hit(this->to_local(e.location)); break;
            case event_type::release:
            case event_type::cancel: m_pressed = false; break;
            case event_type::click: on_pick(e); return true;
            case event_type::key_press:
                if (!e.activates()) return false;
                if (!e.repeat) on_pick(e);
                return true;
            default: return false;
        }
        if (was != m_pressed) this->invalidate();
        return true;
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style(m_pressed);
        const srect16 all(spoint16(0, 0), this->dimensions());
        m_text.fit(this->dimensions());
        m_text.paint(destination, s.foreground, all, context);
        const srect16 at(m_text.icon_at(), ssize16(int16_t(box_size()), int16_t(box_size())));
        if (box_size() > 0 && at.intersects(context.clip)) paint_box(destination, at, s, context);
    }

   public:
    /// @brief Whether it's ticked.
    /// @return true if it is
    bool value() const { return m_value; }
    /// @brief The text beside it.
    /// @return the text, or null
    const char* text() const { return (const char*)m_text.info().text; }
    /// @brief Sets the text beside it. **It isn't copied.**
    /// @param value the text, in UTF-8, or null for none
    void text(const char* value) {
        m_text.text(value);
        changed();
    }
    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_text.info().text_font; }
    /// @brief Sets the font.
    /// @param value the font (it must outlive the control)
    void font(const uix::font& value) {
        m_text.font(value);
        changed();
    }
    /// @brief The font's size.
    /// @return the size in pixels, or 0 for the largest that fits
    fixed24_8 font_size() const { return m_text.size(); }
    /// @brief Sets the font's size.
    /// @param value the size in pixels, or 0 for the largest that fits
    void font_size(coord value) {
        m_text.size(value);
        changed();
    }
    /// @brief How big the box is.
    /// @return the size in pixels
    int box_size() const {
        const ssize16 d = this->dimensions();
        const int want = m_box > 0 ? m_box : m_text.size().raw > 0 ? int((m_text.size().raw * 5 / 4 + 128) >> 8) : d.height * 5 / 8;
        const int room = d.height < d.width ? d.height : d.width;
        return room < 0 ? 0 : want > room ? room : want;
    }
    /// @brief Sets how big the box is.
    /// @param value the size in pixels, or 0 for one that goes with the font's size, as it is to begin with
    void box_size(int value) {
        m_box = int16_t(value < 0 ? 0 : value);
        changed();
    }
};

/// @brief Something that's ticked or isn't, with text beside it. A tap changes it, and sends value_changed.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class check_box : public check_control<SurfaceType> {
   protected:
    void on_pick(const event& e) override {
        (void)this->tick(!this->value());
        this->tell(e);
    }
    void paint_box(SurfaceType& destination, const srect16& at, const control_style& s, const paint_context& context) override {
        const int size = at.width(), round = s.radius > size / 4 ? size / 4 : s.radius;  // (a round one's a radio button)
        helpers::box(destination, at, this->value() ? s.accent : s.background, this->outline(s), s.border_width, round, context.scratch(), context.clip);
        if (!this->value() || size < 5) return;
        const auto place = [&](int x, int y) { return pointfx(fixed24_8::from_raw(at.x1 * 256 + (size - 1) * 256 * x / 100), fixed24_8::from_raw(at.y1 * 256 + (size - 1) * 256 * y / 100)); };
        const pointfx mark[3] = {place(24, 53), place(43, 72), place(78, 31)};
        const int32_t wide = size * 32 < 384 ? 384 : size * 32;
        helpers::with_paint(s.handle.background, at, [&](const auto& p) { (void)gfx::draw::polyline(destination, const_pathfx(mark), p, coord(fixed24_8::from_raw(wide)), line_cap::round, line_join::round, 4, context.scratch(), context.clip); });
    }

   public:
    using check_control<SurfaceType>::value;
    /// @brief Ticks it or not. There's no value_changed for that: it's for when the user does.
    /// @param value true to tick it
    void value(bool value) { (void)this->tick(value); }
};

namespace helpers {
// What a radio_group knows of a button
class radio_link {
    friend class uix::radio_group;
    radio_link* m_next;

   protected:
    uix::radio_group* m_group;
    radio_link() : m_next(nullptr), m_group(nullptr) {}
    ~radio_link() = default;
    virtual void mark(bool value) = 0;
};
}  // namespace helpers

/// @brief Which of some radio_buttons is the one that's chosen. The buttons can be in any panels, and it isn't a control itself.
///
///     static uix::radio_group sizes;
///     sizes.buttons({&small, &medium, &large});
///     sizes.selected(1);
class radio_group final {
    helpers::radio_link* m_first;
    helpers::radio_link* m_selected;

   public:
    /// @brief One with no buttons.
    radio_group() : m_first(nullptr), m_selected(nullptr) {}
    /// @brief Not copyable: a button is in one group.
    radio_group(const radio_group&) = delete;
    /// @brief Not copyable: a button is in one group.
    /// @return *this
    radio_group& operator=(const radio_group&) = delete;
    /// @brief Lets go of its buttons.
    ~radio_group() { clear(); }
    /// @brief Sets its buttons, in place of the ones that it had. The array is only read here, so it can be a temporary one.
    /// @param items the buttons: each is a radio_button
    template <typename ButtonType, size_t Count>
    void buttons(ButtonType* const (&items)[Count]) {
        clear();
        for (ButtonType* b : items) add(*b);
    }
    /// @brief Adds a button, after the others. It's taken out of the group that it was in, and isn't chosen until this says so.
    /// @param value the button
    void add(helpers::radio_link& value) {
        if (value.m_group != nullptr) value.m_group->remove(value);
        helpers::radio_link** p = &m_first;
        while (*p != nullptr) p = &(*p)->m_next;
        *p = &value;
        value.m_next = nullptr;
        value.m_group = this;
        value.mark(false);
    }
    /// @brief Takes a button out. It does nothing if it isn't in this one.
    /// @param value the button
    void remove(helpers::radio_link& value) {
        for (helpers::radio_link** p = &m_first; *p != nullptr; p = &(*p)->m_next) {
            if (*p != &value) continue;
            *p = value.m_next;
            value.m_next = nullptr;
            value.m_group = nullptr;
            if (m_selected == &value) m_selected = nullptr;
            return;
        }
    }
    /// @brief Takes them all out.
    void clear() {
        while (m_first != nullptr) remove(*m_first);
    }
    /// @brief How many buttons there are.
    /// @return the number of buttons
    size_t count() const {
        size_t n = 0;
        for (const helpers::radio_link* l = m_first; l != nullptr; l = l->m_next) ++n;
        return n;
    }
    /// @brief Which button's chosen.
    /// @return its index, in the order that they were added in, or -1 for none
    int32_t selected() const {
        int32_t n = 0;
        for (const helpers::radio_link* l = m_first; l != nullptr; l = l->m_next, ++n)
            if (l == m_selected) return n;
        return -1;
    }
    /// @brief Chooses a button. There's no value_changed for that: it's for when the user does.
    /// @param index the button, or -1 for none
    void selected(int32_t index) {
        helpers::radio_link* l = index < 0 ? nullptr : m_first;
        for (; l != nullptr && index > 0; --index) l = l->m_next;
        select(l);
    }
    /// @brief Chooses a button.
    /// @param value the button, which has to be in this group, or null for none
    /// @return false if it was that already
    bool select(helpers::radio_link* value) {
        if (value == m_selected || (value != nullptr && value->m_group != this)) return false;
        if (m_selected != nullptr) m_selected->mark(false);
        m_selected = value;
        if (value != nullptr) value->mark(true);
        return true;
    }
};

/// @brief One of several, with text beside it. Put them in a radio_group, and a tap on one clears the others.
///
/// Only the one that's been chosen sends a value_changed. radio_group::selected() says which it was, so one handler on the panel that
/// they're in does for all of them.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class radio_button : public check_control<SurfaceType>, public helpers::radio_link {
   protected:
    void mark(bool value) override { (void)this->tick(value); }
    void on_pick(const event& e) override {
        if (m_group != nullptr ? m_group->select(this) : this->tick(true)) this->tell(e);
    }
    void paint_box(SurfaceType& destination, const srect16& at, const control_style& s, const paint_context& context) override {
        helpers::box(destination, at, this->value() ? s.accent : s.background, this->outline(s), s.border_width, 255, context.scratch(), context.clip);
        const int in = at.width() * 3 / 10;
        if (this->value() && at.width() > 4) helpers::box(destination, at.inflate(int16_t(-in), int16_t(-in)), s.handle.background, uix_paint(), 0, 255, context.scratch(), context.clip);
    }

   public:
    /// @brief One that isn't chosen, in no group.
    radio_button() = default;
    /// @brief Takes it out of its group.
    ~radio_button() override {
        if (m_group != nullptr) m_group->remove(*this);
    }
    /// @brief The group that it's in.
    /// @return the group, or null
    radio_group* group() const { return m_group; }
    using check_control<SurfaceType>::value;
    /// @brief Chooses it, or not. The others in its group are cleared. There's no value_changed for that: it's for when the user does.
    /// @param value true to choose it
    void value(bool value) {
        if (m_group == nullptr) (void)this->tick(value);
        else if (value != this->value()) (void)m_group->select(value ? this : nullptr);
    }
};
}  // namespace uix
#endif
