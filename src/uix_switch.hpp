#ifndef UIX_SWITCH_HPP
#define UIX_SWITCH_HPP
/// @file uix_switch.hpp
/// Switches.
#include "uix_control.hpp"

namespace uix {
/// @brief On or off. A tap changes it, and sends value_changed. (switch is a word in C++.)
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class switch_control : public control<SurfaceType> {
    uix_orientation m_orientation;
    bool m_value, m_pressed;

    void turn(const event& e) {
        m_value = !m_value;
        this->invalidate();
        event changed = e;
        changed.type = event_type::value_changed;
        changed.target = this;
        (void)this->raise(changed);
    }

   protected:
    const box_style* shadowed() const override { return &this->style(m_pressed); }
    uint8_t shadow_radius(const box_style&) const override { return this->style(m_pressed).track_radius; }
    bool on_event(const event& e) override {
        switch (e.type) {
            case event_type::press:
            case event_type::release:
            case event_type::cancel:
                m_pressed = e.type == event_type::press;
                this->invalidate();
                return true;
            case event_type::move: return true;
            case event_type::click: turn(e); return true;
            case event_type::key_press:
                if (!e.activates()) return false;
                if (!e.repeat) turn(e);
                return true;
            default: return false;
        }
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style(m_pressed);
        const control_style& plain = this->style();
        const bool upright = m_orientation == uix::uix_orientation::vertical;
        const ssize16 d = this->dimensions();
        const srect16 all(spoint16(0, 0), d);
        helpers::box(destination, all, m_value ? s.accent : plain.background, m_value ? s.accent : plain.border, plain.border_width, s.track_radius, context.scratch(), context.clip);
#ifndef UIX_NO_SHADOWS
        if (s.shadow.inset) helpers::shadow(destination, all, s, s.track_radius, context.scratch(), context.clip);
#endif
        const int t = upright ? d.width : d.height, l = upright ? d.height : d.width, gap = t / 8 < 2 ? 2 : t / 8;
        const int size = (t < l ? t : l) - gap * 2;
        if (size < 1) return;
        const int at = (upright ? !m_value : m_value) ? l - gap - size : gap;
        const int side = (t - size) / 2;
        const srect16 r = upright ? srect16(int16_t(side), int16_t(at), int16_t(side + size - 1), int16_t(at + size - 1)) : srect16(int16_t(at), int16_t(side), int16_t(at + size - 1), int16_t(side + size - 1));
        box_style held = s.handle;
        held.border_width = 0;
        helpers::handle_box(destination, r, held, context.scratch(), context.clip);
    }

   public:
    /// @brief One that's off, and runs left to right.
    switch_control() : m_orientation(uix::uix_orientation::horizontal), m_value(false), m_pressed(false) { this->focusable(true); }
    /// @brief Whether it's on.
    /// @return true if it is
    bool value() const { return m_value; }
    /// @brief Turns it on or off. There's no value_changed for that: it's for when the user does.
    /// @param value true for on
    void value(bool value) {
        if (value == m_value) return;
        m_value = value;
        this->invalidate();
    }
    /// @brief Which way it runs.
    /// @return the orientation
    uix_orientation orientation() const { return m_orientation; }
    /// @brief Sets which way it runs. On is to the right, or up.
    /// @param value the orientation
    void orientation(uix_orientation value) {
        if (value == m_orientation) return;
        m_orientation = value;
        this->invalidate();
    }
};
}  // namespace uix
#endif
