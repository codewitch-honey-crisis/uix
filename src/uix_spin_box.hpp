#ifndef UIX_SPIN_BOX_HPP
#define UIX_SPIN_BOX_HPP
/// @file uix_spin_box.hpp
/// Numbers to set exactly.
#include "uix_range.hpp"
#include "uix_scroll.hpp"

namespace uix {
namespace helpers {
// A number's digits, for a spin_box
struct number_text final {
    char text[16];
    uint8_t length;
    int8_t places;  // the digits after the point

    // digits: the least that there are, whatever the value
    number_text(int32_t value, int decimals, int digits) : text(), length(0), places(int8_t(decimals)) {
        char back[12];
        int n = 0;
        uint32_t left = value < 0 ? 0u - uint32_t(value) : uint32_t(value);
        if (digits < decimals + 1) digits = decimals + 1;
        for (; left != 0 || n < digits; left /= 10) back[n++] = char('0' + left % 10);
        if (value < 0) text[length++] = '-';
        while (n > 0) {
            text[length++] = back[--n];
            if (n == decimals && n != 0) text[length++] = '.';
        }
    }
    // where the digit for a power of ten is in it
    int index_of(int power) const { return length - 1 - power - (places != 0 && power >= places ? 1 : 0); }
};
}  // namespace helpers

/// @brief A number, with a button at each end for less and more. Holding one goes on, and after a while by ten times as much.
///
/// With keys, up and down change it by a step(). Left and right choose a digit, so that they change it by ten or a hundred steps and a big
/// number doesn't take long. With an encoder, each press goes on to the next digit, and the one after the last leaves off.
///
/// Its value is a whole number, whatever decimals() says: with 1 of those, 215 is shown as 21.5.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class spin_box : public range_control<SurfaceType>, private ticker {
    const uix::font* m_font;
    fixed24_8 m_font_size;
    uint8_t m_decimals, m_digit, m_repeats;
    int8_t m_pressed;  // -1 for less, 1 for more, or 0
    uint32_t m_next;
    bool m_held;

    static int64_t power(int n) {
        int64_t v = 1;
        for (; n > 0; --n) v *= 10;
        return v;
    }
    int64_t by() const { return this->step() * power(m_digit); }
    // the furthest digit that's any use
    int last_digit() const {
        const int64_t span = int64_t(this->maximum()) - this->minimum();
        int n = 0;
        while (n < 9 && this->step() * power(n + 1) * 2 <= span) ++n;
        return n;
    }
    // the power of ten that the digit is. (Steps of 50 are for the tens)
    int digit_power() const {
        int n = m_digit;
        for (int32_t s = this->step(); s % 10 == 0; s /= 10) ++n;
        return n > 9 ? 9 : n;
    }
    bool choosing() const { return this->editing() || m_digit != 0; }
    void digit(int value) {
        if (value == m_digit) return;
        m_digit = uint8_t(value);
        this->invalidate();
    }
    void add(int64_t amount, const event& e) {
        const int64_t to = int64_t(this->value()) + amount;
        this->user_value(to < this->minimum() ? this->minimum() : to > this->maximum() ? this->maximum() : int32_t(to), e);
    }
    int button_width() const {
        const ssize16 d = this->dimensions();
        return d.height < d.width * 3 / 10 ? d.height : d.width * 3 / 10;
    }
    int side_at(const event& e) const {
        const spoint16 p = this->to_local(e.location);
        return !this->hit(p) ? 0 : p.x < button_width() ? -1 : p.x >= this->dimensions().width - button_width() ? 1 : 0;
    }
    void hold(int side) {
        if (side == m_pressed) return;
        m_pressed = int8_t(side);
        this->invalidate();
    }

   protected:
    bool on_tick(uint32_t now) override {
        if (m_pressed == 0 || this->display() == nullptr) return false;
        if (int32_t(now - m_next) < 0) return true;
        m_next = now + 80;
        m_held = true;
        if (m_repeats < 20) ++m_repeats;
        event e = {};
        e.time = now;
        e.target = this;
        int64_t amount = this->step();
        if (m_repeats == 20 && last_digit() > 0) {
            // (from a whole ten, so that they're what it goes by)
            amount *= 10;
            const int64_t off = (int64_t(this->value()) - this->minimum()) % amount;
            if (off != 0) amount = m_pressed > 0 ? amount - off : off;
        }
        add(m_pressed * amount, e);
        return m_pressed != 0;
    }
    bool edited_by(edit_keys* out_keys) const override {
        *out_keys = edit_keys{key_code::down, key_code::up, key_code::left, true};
        return true;
    }
    void on_editing() override { digit(0); }
    void on_value(int32_t was) override {
        (void)was;
        if (m_digit > last_digit()) m_digit = 0;
        this->invalidate();
    }
    const box_style* shadowed() const override { return &this->style(); }
    bool on_event(const event& e) override {
        switch (e.type) {
            case event_type::press:
                hold(side_at(e));
                m_held = false;
                if (m_pressed == 0) return false;
                m_repeats = 0;
                m_next = e.time + 500;
                if (this->display() != nullptr) this->display()->start(*this);
                return true;
            case event_type::move:
                if (m_pressed != 0 && side_at(e) != m_pressed) hold(0);
                return true;
            case event_type::release:
                // (it's done here, and not for a click, so that a finger that's slid off it is no press)
                if (const int side = m_pressed; side != 0) {
                    hold(0);
                    if (!m_held) add(int64_t(side) * this->step(), e);
                }
                return true;
            case event_type::cancel: hold(0); return true;
            case event_type::click: return true;
            case event_type::blur: digit(0); return false;
            case event_type::key_press:
                if (e.key == key_code::up || e.key == key_code::down) {
                    add(e.key == key_code::up ? by() : -by(), e);
                    return true;
                }
                if (e.key == key_code::left || e.key == key_code::right) {
                    const int to = m_digit + (e.key == key_code::left ? 1 : -1);
                    if (to < 0 || to > last_digit()) return false;
                    digit(to);
                    return true;
                }
                return this->value_key(e, key_code::none, key_code::none);
            default: return false;
        }
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style();
        const control_style& pressed = this->style(true);
        const int w = this->dimensions().width, h = this->dimensions().height, b = button_width();
        const srect16 all(spoint16(0, 0), this->dimensions());
        helpers::box(destination, all, s, context.scratch(), context.clip);
        if (b < 3) return;
        for (int side = -1; side <= 1; side += 2) {
            const srect16 r = side < 0 ? srect16(0, 0, int16_t(b - 1), int16_t(h - 1)) : srect16(int16_t(w - b), 0, int16_t(w - 1), int16_t(h - 1));
            if (!r.intersects(context.clip)) continue;
            const srect16 clip = r.crop(context.clip);
            if (side == m_pressed) helpers::box(destination, all, pressed, context.scratch(), clip);
            const srect16 edge(int16_t(side < 0 ? r.x2 : r.x1), int16_t(s.border_width), int16_t(side < 0 ? r.x2 : r.x1), int16_t(h - 1 - s.border_width));
            if (s.border_width != 0) helpers::fill(destination, edge.crop(clip), s.border, all, context.scratch());
            // a minus and a plus. They're faint when there's no further to go
            const bool can = side < 0 ? this->value() > this->minimum() : this->value() < this->maximum();
            const uix_paint ink = helpers::faded(side == m_pressed ? pressed.foreground : s.foreground, can ? 255 : 90);
            const int least = b < h ? b : h, half = least / 5 < 2 ? 2 : least / 5, thick = least / 14 < 1 ? 1 : least / 14;
            const int x = (r.x1 + r.x2 - thick + 1) / 2, y = (h - thick) / 2;
            const srect16 across(int16_t(x - half), int16_t(y), int16_t(x + half + thick - 1), int16_t(y + thick - 1));
            if (across.intersects(clip)) helpers::fill(destination, across.crop(clip), ink, all, context.scratch());
            if (side < 0) continue;
            const srect16 over(int16_t(x), int16_t(y - half), int16_t(x + thick - 1), int16_t(y - 1)), under(int16_t(x), int16_t(y + thick), int16_t(x + thick - 1), int16_t(y + half + thick - 1));
            if (over.intersects(clip)) helpers::fill(destination, over.crop(clip), ink, all, context.scratch());
            if (under.intersects(clip)) helpers::fill(destination, under.crop(clip), ink, all, context.scratch());
        }
        const srect16 middle(int16_t(b + 1), 0, int16_t(w - b - 2), int16_t(h - 1));
        if (m_font == nullptr || middle.x2 < middle.x1 || !middle.intersects(context.clip)) return;
        const helpers::number_text number(this->value(), m_decimals, choosing() ? digit_power() + 1 : 0);
        const fixed24_8 size = m_font_size.raw > 0 ? m_font_size : fixed24_8(int32_t(h / 2));
        const default_text_layout plain(text_justify::center_left, text_wrap::none);
        const text_info info(number.text, number.length, *m_font, size);
        srect16 area;
        const int wide = plain.measure(info, srect16(0, 0, 16383, 255), &area) == uix_result::success ? int(area.width()) : 0;
        const int x = b + (w - b * 2 - wide) / 2;
        const srect16 at(int16_t(x < middle.x1 ? middle.x1 : x), 0, middle.x2, int16_t(h - 1));
        if (choosing()) {
            // what's behind the digit is as wide as the room that it takes
            struct found final {
                size_t position;
                int32_t from, to;
            } digit = {size_t(number.index_of(digit_power())), 0, -1};
            (void)plain.layout(info, at, [](const gfx::text_glyph& g, void* state) {
                found& f = *static_cast<found*>(state);
                if (g.position == f.position) f.from = g.pen.x.raw >> 8, f.to = (g.pen.x.raw + g.glyph.advance.raw + 255) >> 8;
                return uix_result::success;
            }, &digit);
            const int high = int(size.raw * 5 / 4 >> 8), y = (h - high) / 2;
            if (digit.to > digit.from) helpers::box(destination, srect16(int16_t(digit.from - 1), int16_t(y), int16_t(digit.to), int16_t(y + high - 1)), s.accent, uix_paint(), 0, 3, context.scratch(), middle.crop(context.clip));
        }
        helpers::text(destination, at, info, plain, s.foreground, all, context);
    }

   public:
    /// @brief From 0 to 100, at 0, in steps of 1.
    spin_box() : m_font(nullptr), m_font_size(), m_decimals(0), m_digit(0), m_repeats(0), m_pressed(0), m_next(0), m_held(false) { this->focusable(true); }
    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_font; }
    /// @brief Sets the font. It needs the digits, a minus and a point.
    /// @param value the font (it must outlive the control)
    void font(const uix::font& value) {
        m_font = &value;
        this->invalidate();
    }
    /// @brief The font's size.
    /// @return the size in pixels, or 0 for half of the control's height
    fixed24_8 font_size() const { return m_font_size; }
    /// @brief Sets the font's size.
    /// @param value the size in pixels, or 0 for half of the control's height, as it is to begin with
    void font_size(coord value) {
        m_font_size = value.raw < 0 ? fixed24_8() : fixed24_8(value);
        this->invalidate();
    }
    /// @brief How many of the digits are after the point.
    /// @return the number of digits
    int decimals() const { return m_decimals; }
    /// @brief Sets how many of the digits are after the point. It's only for show: value(), range() and step() are whole numbers still.
    /// @param value the number of digits, from 0 to 9
    void decimals(int value) {
        m_decimals = uint8_t(value < 0 ? 0 : value > 9 ? 9 : value);
        this->invalidate();
    }
};
}  // namespace uix
#endif
