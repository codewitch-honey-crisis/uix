#ifndef UIX_BUTTON_HPP
#define UIX_BUTTON_HPP
/// @file uix_button.hpp
/// Buttons.
#include "uix_label.hpp"

namespace uix {
/// @brief A button. Its click is event_type::click, which goes on to what it's in, so one handler can serve
/// a whole keypad of them. Enter, a space or a joypad's A does the same while it has the focus.
///
/// It can have text, and an icon to one side of it. It's also a panel, for anything more than that: labels and
/// pictures let touches through, so the whole of it is still one button.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class button : public panel<SurfaceType> {
    label_text m_text;
    helpers::any_icon<SurfaceType> m_icon;
    bool m_pressed;
    key_code m_key;  // what's pressing it, if it's a key

    void changed() {
        m_text.dirty();
        this->invalidate();
    }

   protected:
    const box_style* shadowed() const override { return &this->style(m_pressed); }
    void on_resize() override { m_text.dirty(); }
    bool on_event(const event& e) override {
        bool now = m_pressed;
        switch (e.type) {
            // (it's only shown as pressed where letting go would click it)
            case event_type::press:
            case event_type::move: now = this->hit(this->to_local(e.location)); break;
            case event_type::release:
            case event_type::cancel:
            case event_type::blur: now = false; break;
            case event_type::key_press:
                if (!e.activates()) return false;
                if (e.target == this && !e.repeat) m_key = e.key, now = true;
                break;
            case event_type::key_release:
                if (!e.activates()) return false;
                now = false;
                break;
            default: break;
        }
        if (e.target != this) return false;
        const bool click = e.type == event_type::key_release && m_pressed && m_key == e.key;
        if (!now) m_key = key_code::none;
        if (now != m_pressed) {
            this->invalidate();  // (its shadow may be bigger one way than the other)
            m_pressed = now;
            this->invalidate();
        }
        if (click) {
            event clicked = e;
            clicked.type = event_type::click;
            (void)this->raise(clicked);
        }
        return e.type == event_type::key_press || e.type == event_type::key_release;
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        control_base* const from = this->cover(context.clip);
        if (from == nullptr) {
            const control_style& s = this->style(m_pressed);
            const srect16 all(spoint16(0, 0), this->dimensions());
            helpers::box(destination, all, s, context.scratch(), context.clip);
            m_text.fit(this->dimensions());
            m_text.paint(destination, s.foreground, all, context);
            m_icon.draw(destination, m_text.icon_at(), s.foreground, all, context);
        }
        this->paint_controls(destination, context, from);
    }

   public:
    /// @brief A button with nothing on it.
    button() : m_pressed(false), m_key(key_code::none) {
        m_text.margins(smargins16(6, 3, 6, 3));
        this->focusable(true);
    }
    /// @brief Whether it's being pressed.
    /// @return true if it is
    bool pressed() const { return m_pressed; }
    bool opaque() const override { return false; }
    /// @brief The text on it.
    /// @return the text, or null
    const char* text() const { return (const char*)m_text.info().text; }
    /// @brief Sets the text on it. **It isn't copied.**
    /// @param value the text, in UTF-8, or null for none
    void text(const char* value) {
        m_text.text(value);
        changed();
    }
    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_text.info().text_font; }
    /// @brief Sets the font.
    /// @param value the font (it must outlive the button)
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
    /// @brief Which way the text runs.
    /// @return the orientation
    uix::text_orientation text_orientation() const { return m_text.orientation(); }
    /// @brief Sets which way the text runs.
    /// @param value the orientation
    void text_orientation(uix::text_orientation value) {
        m_text.orientation(value);
        changed();
    }
    /// @brief Where the text sits.
    /// @return the justification
    uix::text_justify text_justify() const { return m_text.justify(); }
    /// @brief Sets where the text sits.
    /// @param value the justification
    void text_justify(uix::text_justify value) {
        m_text.justify(value);
        changed();
    }
    /// @brief Puts an icon beside the text, in the text's color. With no text, it's in the middle.
    /// @param value a bitmap with only alpha, of any depth. Its pixels aren't copied
    /// @param side which side of the text it's on
    /// @param gap the space between them in pixels
    template <typename IconType>
    void icon(const IconType& value, icon_side side = icon_side::left, int16_t gap = 4) {
        m_icon = helpers::any_icon<SurfaceType>(value);
        m_text.icon(m_icon.dimensions(), side, gap);
        changed();
    }
    /// @brief Takes the icon away.
    void clear_icon() {
        m_icon = helpers::any_icon<SurfaceType>();
        m_text.icon(size16(0, 0), icon_side::left, 0);
        changed();
    }
    /// @brief The space around the text: 6 pixels at the sides and 3 above and below, to begin with.
    /// @return the margins in pixels
    const smargins16& margins() const { return m_text.margins(); }
    /// @brief Sets the space around the text.
    /// @param value the margins in pixels
    void margins(const smargins16& value) {
        m_text.margins(value);
        changed();
    }
};
}  // namespace uix
#endif
