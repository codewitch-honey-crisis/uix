#ifndef UIX_RANGE_HPP
#define UIX_RANGE_HPP
/// @file uix_range.hpp
/// Controls with a value from one number to another: progress_bar, slider, knob and gauge.
#include "uix_control.hpp"

namespace uix {
/// @brief What controls with a value from one number to another have in common.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class range_control : public control<SurfaceType> {
    int32_t m_minimum, m_maximum, m_value, m_step;

   protected:
    /// @brief From 0 to 100, at 0.
    range_control() : m_minimum(0), m_maximum(100), m_value(0), m_step(1) {}
    /// @brief Called when the value or the range has changed, to mark what looks different.
    /// @param was the value before, or the same one if it's the range that's changed
    virtual void on_value(int32_t was) {
        (void)was;
        this->invalidate();
    }
    /// @brief Where a value is, along something.
    /// @param value the value
    /// @param length how long it is
    /// @return from 0 at the minimum to length at the maximum
    int32_t position(int32_t value, int32_t length) const {
        const int64_t span = int64_t(m_maximum) - m_minimum;
        return span <= 0 ? 0 : int32_t(((int64_t(value) - m_minimum) * length + span / 2) / span);
    }
    /// @brief The value nearest to a place along something, on a step.
    /// @param at from 0 at the minimum to length at the maximum. Past either is that one
    /// @param length how long it is
    /// @return the value
    int32_t value_at(int32_t at, int32_t length) const {
        if (at <= 0 || length <= 0) return m_minimum;
        if (at >= length) return m_maximum;
        const int64_t span = int64_t(m_maximum) - m_minimum;
        const int64_t v = (int64_t(at) * span + length / 2) / length;
        const int64_t stepped = (v + m_step / 2) / m_step * m_step;
        return stepped >= span ? m_maximum : int32_t(m_minimum + stepped);
    }
    /// @brief Sets the value because the user did, and says so.
    /// @param value the value
    /// @param e the event that did it
    void user_value(int32_t value, const event& e) {
        if (value < m_minimum) value = m_minimum;
        if (value > m_maximum) value = m_maximum;
        if (value == m_value) return;
        this->value(value);
        event changed = e;
        changed.type = event_type::value_changed;
        changed.target = this;
        (void)this->raise(changed);
    }

    /// @brief Changes the value by a key: an arrow goes a step, page up and page down a tenth of the way, and home and end all of it.
    /// @param e a key_press
    /// @param less the arrow for less
    /// @param more the arrow for more
    /// @return true if it's one of those, whether or not there was anywhere to go
    bool value_key(const event& e, key_code less, key_code more) {
        const int64_t span = int64_t(m_maximum) - m_minimum, tenth = span / 10 / m_step * m_step, page = tenth < m_step ? m_step : tenth;
        int64_t by = 0;
        if (e.key == less) by = -int64_t(m_step);
        else if (e.key == more) by = m_step;
        else if (e.key == key_code::page_down) by = -page;
        else if (e.key == key_code::page_up) by = page;
        else if (e.key == key_code::home) by = -span;
        else if (e.key == key_code::end) by = span;
        else return false;
        const int64_t to = int64_t(m_value) + by;
        user_value(to < m_minimum ? m_minimum : to > m_maximum ? m_maximum : int32_t(to), e);
        return true;
    }

   public:
    /// @brief The least it can be.
    /// @return the value
    int32_t minimum() const { return m_minimum; }
    /// @brief The most it can be.
    /// @return the value
    int32_t maximum() const { return m_maximum; }
    /// @brief Sets the least and the most it can be. The value's kept between them.
    /// @param minimum the least
    /// @param maximum the most
    void range(int32_t minimum, int32_t maximum) {
        m_minimum = minimum < maximum ? minimum : maximum;
        m_maximum = minimum < maximum ? maximum : minimum;
        if (m_value < m_minimum) m_value = m_minimum;
        if (m_value > m_maximum) m_value = m_maximum;
        on_value(m_value);
    }
    /// @brief The value.
    /// @return the value
    int32_t value() const { return m_value; }
    /// @brief Sets the value. There's no value_changed for that: it's for when the user does.
    /// @param value the value. Past the range is the nearest end of it
    void value(int32_t value) {
        if (value < m_minimum) value = m_minimum;
        if (value > m_maximum) value = m_maximum;
        if (value == m_value) return;
        const int32_t was = m_value;
        m_value = value;
        on_value(was);
    }
    /// @brief What the user's values are multiples of, from the minimum.
    /// @return the step
    int32_t step() const { return m_step; }
    /// @brief Sets what the user's values are multiples of, from the minimum.
    /// @param value the step, 1 or more
    void step(int32_t value) { m_step = value < 1 ? 1 : value; }
};

/// @brief What a slider and a progress_bar have in common: a track that's filled up to the value.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class track_control : public range_control<SurfaceType> {
    uix_orientation m_orientation;

   protected:
    /// @brief One that runs left to right.
    track_control() : m_orientation(uix::uix_orientation::horizontal) {}
    /// @brief Whether it's upright.
    /// @return true if it is
    bool upright() const { return m_orientation == uix::uix_orientation::vertical; }
    /// @brief How long it is, the way that it runs.
    /// @return the length in pixels
    int length() const { return upright() ? this->dimensions().height : this->dimensions().width; }
    /// @brief How thick it is.
    /// @return the thickness in pixels
    int thickness() const { return upright() ? this->dimensions().width : this->dimensions().height; }
    /// @brief Part of it, whichever way it runs.
    /// @param from where it begins, from the minimum's end
    /// @param to where it ends
    /// @param side1 its near side
    /// @param side2 its far side
    /// @return the rectangle
    srect16 along(int from, int to, int side1, int side2) const {
        const int end = length() - 1;
        return upright() ? srect16(int16_t(side1), int16_t(end - to), int16_t(side2), int16_t(end - from)) : srect16(int16_t(from), int16_t(side1), int16_t(to), int16_t(side2));
    }
    /// @brief Draws a track, filled up to a place.
    /// @param destination the control
    /// @param context what to paint with
    /// @param s the style
    /// @param accent what the filled part's painted with
    /// @param radius the corners' radius
    /// @param from where the track begins
    /// @param to where it ends
    /// @param side1 its near side
    /// @param side2 its far side
    /// @param filled where it's filled to: before this
    void paint_track(SurfaceType& destination, const paint_context& context, const control_style& s, const uix_paint& accent, int radius, int from, int to, int side1, int side2, int filled) const {
        const srect16 all = along(from, to, side1, side2);
        // the same shape twice, cut where they meet, so that its edges are only drawn once
        if (filled > from) {
            const srect16 part = along(from, filled - 1 < to ? filled - 1 : to, side1, side2);
            if (part.intersects(context.clip)) helpers::box(destination, all, accent, accent, 0, radius, context.scratch(), part.crop(context.clip));
        }
        if (filled <= to) {
            const srect16 part = along(filled > from ? filled : from, to, side1, side2);
            if (part.intersects(context.clip)) helpers::box(destination, all, s.background, s.border, s.border_width, radius, context.scratch(), part.crop(context.clip));
        }
    }

   public:
    /// @brief Which way it runs.
    /// @return the orientation
    uix_orientation orientation() const { return m_orientation; }
    /// @brief Sets which way it runs. The maximum's at the right, or the top.
    /// @param value the orientation
    void orientation(uix_orientation value) {
        if (value == m_orientation) return;
        m_orientation = value;
        this->invalidate();
    }
};

/// @brief How far along something is. It lets touches through.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class progress_bar : public track_control<SurfaceType> {
   protected:
    void on_value(int32_t was) override {
        if (was == this->value()) return this->invalidate();
        // only what's between them
        const int a = this->position(was, this->length()), b = this->position(this->value(), this->length());
        if (a != b) this->invalidate(this->along(a < b ? a : b, (a < b ? b : a) - 1, 0, this->thickness() - 1));
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style();
        this->paint_track(destination, context, s, s.accent, s.radius, 0, this->length() - 1, 0, this->thickness() - 1, this->position(this->value(), this->length()));
    }

   public:
    /// @brief From 0 to 100, at 0.
    progress_bar() { this->touchable(false); }
};

/// @brief Something to drag along a track. It sends value_changed as it goes, and a release when it's let go of.
/// Touching the track moves it there.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class slider : public track_control<SurfaceType> {
    bool m_pressed;

    int handle() const {
        const int t = this->thickness(), l = this->length();
        return t < l ? t : l;
    }
    int room() const { return this->length() - handle(); }
    void press(bool value) {
        if (value == m_pressed) return;
        m_pressed = value;
        this->invalidate();
    }

   protected:
    bool holds(bool across) const override { return across != this->upright(); }
    bool edited_by(edit_keys* out_keys) const override {
        *out_keys = this->upright() ? edit_keys{key_code::down, key_code::up} : edit_keys{key_code::left, key_code::right};
        return true;
    }
    void on_value(int32_t was) override {
        if (was == this->value()) return this->invalidate();
        const int a = this->position(was, room()), b = this->position(this->value(), room());
        if (a != b) this->invalidate(this->along(a < b ? a : b, (a < b ? b : a) + handle() - 1, 0, this->thickness() - 1));
    }
    bool on_event(const event& e) override {
        switch (e.type) {
            case event_type::press:
            case event_type::move: {
                press(true);
                const spoint16 p = this->to_local(e.location);
                const int at = this->upright() ? this->length() - 1 - p.y : p.x;
                this->user_value(this->value_at(at - handle() / 2, room()), e);
                break;
            }
            case event_type::release:
            case event_type::cancel: press(false); break;
            case event_type::click: return true;
            // (the other arrows are left to move the focus)
            case event_type::key_press: return this->upright() ? this->value_key(e, key_code::down, key_code::up) : this->value_key(e, key_code::left, key_code::right);
            default: return false;
        }
        return e.type != event_type::release;  // (what it's in may want to know that it's done)
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style(m_pressed);
        const control_style& track = this->style();
        const int t = this->thickness(), h = handle(), at = this->position(this->value(), room());
        const int thin = t / 3 < 4 ? (t < 4 ? t : 4) : t / 3, side = (t - thin) / 2;
        this->paint_track(destination, context, track, s.accent, s.track_radius, h / 2 - thin / 2, this->length() - 1 - (h / 2 - thin / 2), side, side + thin - 1, at + h / 2);
        const int half = (t - h) / 2;
        // (smaller, if it has a shadow, so that there's room for that)
        const int around = helpers::shadow_reach(s.handle), in = around > h / 4 ? h / 4 : around;
        helpers::handle_box(destination, this->along(at + in, at + h - 1 - in, half + in, half + h - 1 - in), s.handle, context.scratch(), context.clip);
    }

   public:
    /// @brief From 0 to 100, at 0.
    slider() : m_pressed(false) { this->focusable(true); }
    /// @brief Whether it's being dragged.
    /// @return true if it is
    bool pressed() const { return m_pressed; }
};

/// @brief What a knob and a gauge have in common: a value that's somewhere around an arc.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class dial_control : public range_control<SurfaceType> {
    angle m_start, m_sweep;

   protected:
    /// @brief From 0 to 100, at 0, over three quarters of a turn.
    dial_control() : m_start(135), m_sweep(270) {}
    /// @brief A length with 8 bits after the point, which is what everything's worked out in.
    /// @param raw the length, times 256
    /// @return the length
    static coord length(int32_t raw) { return coord(fixed24_8::from_raw(raw)); }
    /// @brief A square around the middle.
    /// @param radius half its size, times 256
    /// @return the rectangle
    coord_rect around(int32_t radius) const {
        const int32_t x = (this->dimensions().width - 1) * 128, y = (this->dimensions().height - 1) * 128;
        return coord_rect(length(x - radius), length(y - radius), length(x + radius), length(y + radius));
    }
    /// @brief A place around the middle.
    /// @param at the direction
    /// @param radius how far, times 256
    /// @return the point
    pointfx toward(angle at, int32_t radius) const {
        const int32_t x = (this->dimensions().width - 1) * 128, y = (this->dimensions().height - 1) * 128;
        return pointfx(fixed24_8::from_raw(x + int32_t(int64_t(gfx::math::cos_angle(at)) * radius / gfx::math::trig_one)), fixed24_8::from_raw(y + int32_t(int64_t(gfx::math::sin_angle(at)) * radius / gfx::math::trig_one)));
    }
    /// @brief Where a value is.
    /// @param value the value
    /// @return its direction
    angle angle_at(int32_t value) const { return angle(fixed16_16::from_raw(m_start.raw + this->position(value, m_sweep.raw))); }
    /// @brief Where the maximum is.
    /// @return its direction
    angle end_angle() const { return angle(fixed16_16::from_raw(m_start.raw + m_sweep.raw)); }
    /// @brief The biggest circle that there's room for.
    /// @return its diameter in pixels
    int size() const { return this->dimensions().width < this->dimensions().height ? this->dimensions().width : this->dimensions().height; }
    /// @brief Draws an arc, unless there's nothing of it.
    /// @param destination the control
    /// @param context what to paint with
    /// @param radius the radius of its middle, times 256
    /// @param width how wide it is, times 256
    /// @param from where it begins
    /// @param to where it ends
    /// @param paint what to draw it in
    void paint_arc(SurfaceType& destination, const paint_context& context, int32_t radius, int32_t width, angle from, angle to, const uix_paint& paint) const {
        if (to.raw - from.raw < 32768) return;
        helpers::with_paint(paint, srect16(spoint16(0, 0), this->dimensions()),
                            [&](const auto& p) { (void)gfx::draw::arc(destination, around(radius), p, from, to, length(width), line_cap::butt, context.scratch(), context.clip); });
    }
    /// @brief Draws a circle.
    /// @param destination the control
    /// @param context what to paint with
    /// @param bounds where it is
    /// @param paint what to draw it in
    void paint_circle(SurfaceType& destination, const paint_context& context, const coord_rect& bounds, const uix_paint& paint) const {
        helpers::with_paint(paint, srect16(spoint16(0, 0), this->dimensions()), [&](const auto& p) { (void)gfx::draw::filled_ellipse(destination, bounds, p, context.scratch(), context.clip); });
    }

   public:
    /// @brief The angle that the minimum's at.
    /// @return degrees, clockwise from the right
    angle start_angle() const { return m_start; }
    /// @brief How far it is from there to the maximum.
    /// @return degrees
    angle sweep() const { return m_sweep; }
    /// @brief Sets where it goes: 135 and 270 to begin with, which leaves a gap at the bottom.
    /// @param start the angle that the minimum's at, in degrees, clockwise from the right
    /// @param sweep how far from there to the maximum, clockwise, from 1 to 360
    void angles(angle start, angle sweep) {
        m_start = angle(fixed16_16::from_raw(start.raw % (360 * 65536)));
        m_sweep = sweep.raw < 65536 ? angle(1) : sweep.raw > 360 * 65536 ? angle(360) : sweep;
        this->invalidate();
    }
};

/// @brief A knob to turn, with its value around it. It follows the finger around its middle, from wherever
/// it's touched, so it never jumps. For something that only shows a value, see gauge.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class knob : public dial_control<SurfaceType> {
    bool m_pressed;
    uint16_t m_last;   // the finger's angle: 65536 is a turn
    int32_t m_turned;  // where it's been turned to, from 0 to full()

    int32_t full() const { return this->sweep().raw / 360; }
    uint16_t angle_of(const event& e, bool* out_near) const {
        const spoint16 p = this->to_local(e.location);
        // (from the middle, in half pixels)
        const int32_t dx = int32_t(p.x) * 2 - (this->dimensions().width - 1), dy = int32_t(p.y) * 2 - (this->dimensions().height - 1), near = this->size() / 5;
        *out_near = int64_t(dx) * dx + int64_t(dy) * dy < int64_t(near) * near;  // there's no telling the angle there
        return uint16_t(gfx::math::atan2_turn(dy, dx));
    }
    void press(bool value) {
        if (value == m_pressed) return;
        m_pressed = value;
        this->invalidate();
    }

   protected:
    bool holds(bool) const override { return true; }
    bool edited_by(edit_keys* out_keys) const override {
        *out_keys = edit_keys{key_code::left, key_code::right};
        return true;
    }
    bool on_event(const event& e) override {
        bool near;
        switch (e.type) {
            case event_type::press:
                press(true);
                m_last = angle_of(e, &near);
                m_turned = this->position(this->value(), full());
                break;
            case event_type::move: {
                const uint16_t at = angle_of(e, &near);
                if (near) break;
                m_turned += int16_t(uint16_t(at - m_last));  // (the short way round)
                m_last = at;
                if (m_turned < 0) m_turned = 0;
                if (m_turned > full()) m_turned = full();
                this->user_value(this->value_at(m_turned, full()), e);
                break;
            }
            case event_type::release:
            case event_type::cancel: press(false); break;
            case event_type::click: return true;
            // (up and down are left to move the focus)
            case event_type::key_press: return this->value_key(e, key_code::left, key_code::right);
            default: return false;
        }
        return e.type != event_type::release;
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style(m_pressed);
        const control_style& plain = this->style();
        const int32_t d = this->size() * 256;
        if (d < 8 * 256) return;
        const int32_t line = d / 12 < 512 ? 512 : d / 12, r = (d - 256) / 2 - line / 2;
        const angle at = this->angle_at(this->value()), start = this->start_angle(), end = this->end_angle();
        this->paint_arc(destination, context, r, line, at, end, plain.border);
        this->paint_arc(destination, context, r, line, start, at, s.accent);
        // the knob itself, and its mark
        const int32_t k = r - line * 3 / 2;
        if (k < 512) return;
        const coord_rect face = this->around(k);
        this->paint_circle(destination, context, face, s.background);
        if (s.border_width != 0)
            helpers::with_paint(s.border, srect16(spoint16(0, 0), this->dimensions()), [&](const auto& p) { (void)gfx::draw::ellipse(destination, face, p, s.border_width, context.scratch(), context.clip); });
        const int32_t q = k * 4 / 25 < 384 ? 384 : k * 4 / 25;
        const pointfx m = this->toward(at, k * 17 / 25);
        this->paint_circle(destination, context, coord_rect(this->length(m.x.raw - q), this->length(m.y.raw - q), this->length(m.x.raw + q), this->length(m.y.raw + q)), s.handle.background);
    }

   public:
    /// @brief From 0 to 100, at 0, over three quarters of a turn.
    knob() : m_pressed(false), m_last(0), m_turned(0) { this->focusable(true); }
    /// @brief Whether it's being turned.
    /// @return true if it is
    bool pressed() const { return m_pressed; }
};

/// @brief How a gauge shows its value.
enum struct gauge_pointer : uint8_t {
    /// @brief An arc that's filled up to it.
    arc,
    /// @brief A needle that points to it.
    needle,
    /// @brief Both.
    both
};
/// @brief Shows a value around a dial, with an arc, a needle, or both. It lets touches through.
///
/// The arc's in the theme's accent, on its background, and the needle and the marks are in its foreground. For a number in the
/// middle, put a label over it.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class gauge : public dial_control<SurfaceType> {
    gauge_pointer m_pointer;
    uint8_t m_marks;
    fixed24_8 m_width;

   protected:
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const control_style& s = this->style();
        const int32_t d = this->size() * 256;
        if (d < 12 * 256) return;
        const srect16 all(spoint16(0, 0), this->dimensions());
        const int32_t line = m_width.raw != 0 ? (m_width.raw > d / 3 ? d / 3 : m_width.raw) : d / 10 < 512 ? 512 : d / 10, r = (d - 256) / 2 - line / 2;
        const angle at = this->angle_at(this->value()), start = this->start_angle(), end = this->end_angle();
        const bool arc = m_pointer != gauge_pointer::needle;
        if (arc) this->paint_arc(destination, context, r, line, start, at, s.accent);
        this->paint_arc(destination, context, r, line, arc ? at : start, end, s.background);
        // the marks, just inside of the arc
        const int32_t inner = r - line / 2, tall = d / 24 < 512 ? 512 : d / 24, thin = d / 100 < 256 ? 256 : d / 100;
        for (int i = 0; i < m_marks && m_marks > 1; ++i) {
            const angle a(fixed16_16::from_raw(start.raw + int32_t(int64_t(this->sweep().raw) * i / (m_marks - 1))));
            const pointfx p1 = this->toward(a, inner - tall / 2), p2 = this->toward(a, inner - tall / 2 - tall);
            helpers::with_paint(s.foreground, all, [&](const auto& p) { (void)gfx::draw::line(destination, coord_rect(p1.x, p1.y, p2.x, p2.y), p, this->length(thin), line_cap::butt, context.scratch(), context.clip); });
        }
        if (m_pointer == gauge_pointer::arc) return;
        // the needle: from a little behind the middle to a point
        const int32_t reach = m_marks > 1 ? inner - tall * 7 / 4 : inner - tall / 2, half = d / 40 < 256 ? 256 : d / 40;
        const angle side(fixed16_16::from_raw(at.raw + 90 * 65536)), other(fixed16_16::from_raw(at.raw - 90 * 65536));
        const pointfx points[4] = {this->toward(at, reach), this->toward(side, half), this->toward(at, -half * 3), this->toward(other, half)};
        helpers::with_paint(s.foreground, all, [&](const auto& p) { (void)gfx::draw::filled_polygon(destination, const_pathfx(points), p, fill_rule::non_zero, context.scratch(), context.clip); });
        this->paint_circle(destination, context, this->around(half * 2), s.foreground);
        this->paint_circle(destination, context, this->around(half), s.accent);
    }

   public:
    /// @brief One with an arc, from 0 to 100, at 0, over three quarters of a turn.
    gauge() : m_pointer(gauge_pointer::arc), m_marks(0), m_width() { this->touchable(false); }
    /// @brief How it shows its value.
    /// @return an arc, a needle or both
    gauge_pointer pointer() const { return m_pointer; }
    /// @brief Sets how it shows its value.
    /// @param value an arc, a needle or both
    void pointer(gauge_pointer value) {
        m_pointer = value;
        this->invalidate();
    }
    /// @brief How many marks there are along it.
    /// @return the number of marks
    uint8_t marks() const { return m_marks; }
    /// @brief Sets how many marks there are along it, with one at each end: 11 has one for each tenth. There are none to begin with.
    /// @param value the number of marks, 2 or more, or 0 for none
    void marks(uint8_t value) {
        m_marks = value;
        this->invalidate();
    }
    /// @brief How wide the arc is.
    /// @return the width in pixels, or 0 for a tenth of the gauge
    fixed24_8 line_width() const { return m_width; }
    /// @brief Sets how wide the arc is.
    /// @param value the width in pixels, or 0 for a tenth of the gauge
    void line_width(coord value) {
        m_width = value.raw < 0 ? fixed24_8() : fixed24_8(value);
        this->invalidate();
    }
};
}  // namespace uix
#endif
