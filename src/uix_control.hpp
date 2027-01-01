#ifndef UIX_CONTROL_HPP
#define UIX_CONTROL_HPP
/// @file uix_control.hpp
/// Controls, and the panels that they're in.
#include <string.h>

#include "uix_core.hpp"
#include "uix_theme.hpp"

namespace uix {
class display_base;
class container_base;
class control_base;
class input;
class pointer_input;
class scroll_area;
template <typename ControlType>
class control_iterator;
template <typename ControlType>
class control_collection;

namespace helpers {
inline uint8_t alpha_of(uix_pixel c) { return uint8_t(c.template channel<channel_name::A>()); }
// the same paint, seen through: 255 is all of it. Only a color can be
inline uix_paint faded(const uix_paint& paint, int alpha) {
    return paint.solid() ? uix_paint(paint.color().template channel<channel_name::A>(uint8_t(alpha_of(paint.color()) * alpha / 255))) : paint;
}
}  // namespace helpers

/// @brief What's happened to a control.
enum struct event_type : uint8_t {
    /// @brief Something came down on it.
    press,
    /// @brief That moved. It can be outside of the control now: it still belongs to it.
    move,
    /// @brief That was lifted, inside the control or not.
    release,
    /// @brief That was taken away from it: by a panel that's begun to scroll, or because the control was
    /// hidden, disabled or taken off the display. There's no release or click for it.
    cancel,
    /// @brief It was pressed, and what pressed it was lifted inside of it. Sliding off and back
    /// again still counts. With more than one contact on it, it's when the last is lifted.
    click,
    /// @brief The user changed its value.
    value_changed,
    /// @brief A mouse came over it, with no button down. There's a move only while it's pressed.
    enter,
    /// @brief That went off it again.
    leave,
    /// @brief It got the focus: keys go to it.
    focus,
    /// @brief It lost the focus.
    blur,
    /// @brief A key went down, or is repeating. It goes to the control with the focus, or to the root panel if there's none.
    key_press,
    /// @brief A key came up.
    key_release
};
/// @brief The keys of a keyboard, and the buttons of a joypad.
enum struct key_code : uint8_t {
    /// @brief No key.
    none,
    /// @brief One that types something: event::character has what.
    character,
    /// @brief Enter, or a joypad's A. It presses what has the focus.
    enter,
    /// @brief Escape, or a joypad's B. It closes what's open.
    escape,
    /// @brief Goes to the next control, or with shift to the one before.
    tab,
    /// @brief Backspace.
    backspace,
    /// @brief Delete.
    del,
    /// @brief Left.
    left,
    /// @brief Right.
    right,
    /// @brief Up.
    up,
    /// @brief Down.
    down,
    /// @brief Home.
    home,
    /// @brief End.
    end,
    /// @brief Page up.
    page_up,
    /// @brief Page down.
    page_down,
    /// @brief Insert.
    insert,
    /// @brief Goes to the next control: a joypad's right shoulder button.
    next,
    /// @brief Goes to the control before: a joypad's left shoulder button.
    previous,
    /// @brief F1. The others follow it: key_code(int(key_code::f1) + 4) is F5.
    f1,
    /// @brief F12.
    f12 = f1 + 11,
    /// @brief A joypad's X.
    pad_x,
    /// @brief A joypad's Y.
    pad_y,
    /// @brief A joypad's left trigger.
    pad_l2,
    /// @brief A joypad's right trigger.
    pad_r2,
    /// @brief A joypad's left stick, pressed.
    pad_l3,
    /// @brief A joypad's right stick, pressed.
    pad_r3,
    /// @brief A joypad's start button.
    pad_start,
    /// @brief A joypad's select button.
    pad_select
};
/// @brief The keys that change what others do. They're added together in event::modifiers.
enum key_modifiers : uint8_t {
    /// @brief None of them.
    modifier_none = 0,
    /// @brief Shift.
    modifier_shift = 1,
    /// @brief Control.
    modifier_control = 2,
    /// @brief Alt, or option.
    modifier_alt = 4,
    /// @brief The Windows key, or command.
    modifier_gui = 8
};
/// @brief Something that's happened to a control.
///
/// An event goes to the control, and then to each one that it's in, until a handler says that it's
/// been handled. So one handler on a panel can serve everything in it.
struct event final {
    /// @brief What happened.
    event_type type;
    /// @brief Which contact it was, for pointer. Each has its own events.
    uint8_t contact;
    /// @brief The control that it happened to.
    control_base* target;
    /// @brief The device that it's from, of any kind, or null if it wasn't one.
    input* device;
    /// @brief The same, if it's a pointer_input, or else null. It has all of the contacts, for a control that uses several.
    pointer_input* pointer;
    /// @brief Where, in the display's coordinates. control_base::to_local() has it in a control's.
    spoint16 location;
    /// @brief When, by the display's clock, in milliseconds.
    uint32_t time;
    /// @brief The key, for key_press and key_release.
    key_code key;
    /// @brief The key_modifiers that are down with it.
    uint8_t modifiers;
    /// @brief Whether it's a key_press for a key that was down already, and is repeating.
    bool repeat;
    /// @brief What the key types, in Unicode, or 0 for nothing.
    uint32_t character;

    /// @brief Whether it's a key that presses what has the focus: enter, a space, or a joypad's A.
    /// @return true if it is
    bool activates() const { return key == key_code::enter || (key == key_code::character && character == ' '); }
};

/// @brief How a control is used with only a knob to turn and press: see control_base::editing(), and encoder_input.
struct edit_keys final {
    /// @brief The key that turning it back is.
    key_code less = key_code::down;
    /// @brief The key that turning it on is.
    key_code more = key_code::up;
    /// @brief The key that pressing it is, or none for it to do nothing but leave off editing.
    key_code press = key_code::none;
    /// @brief Whether editing goes on after a press, for as long as the control has a use for that key.
    bool stays = false;
};

/// @brief What a control is whatever it's drawn on: where it is, and what it's in. Derive from
/// control, which is made from it.
///
/// The application owns every control. uix only links them together, so they have to outlive
/// their use, and one that goes away takes itself out of what it's in.
class control_base {
    friend class container_base;
    friend class display_base;
    friend class pointer_input;

   public:
    /// @brief Hears of events.
    /// @param e what happened
    /// @param sender the control that the handler was given to: e.target, or one that it's in
    /// @param state what was given with the handler
    /// @return true if it's been handled, so that nothing else needs to hear of it
    typedef bool (*on_event_callback_type)(const event& e, control_base& sender, void* state);

   private:
    control_base* m_parent;
    control_base* m_next;
    on_event_callback_type m_on_event;
    void* m_on_event_state;
    const control_theme* m_theme;
    srect16 m_bounds;
    bool m_visible : 1;
    bool m_enabled : 1;
    bool m_touchable : 1;
    bool m_focusable : 1;
    bool m_focused : 1;
    bool m_focus_shown : 1;
    bool m_hovered : 1;
    bool m_editing : 1;

    spoint16 origin() const;
    int reach() const;
    void forget();

   protected:
    /// @brief A control with no size, that's in nothing.
    control_base() : m_parent(nullptr), m_next(nullptr), m_on_event(nullptr), m_on_event_state(nullptr), m_theme(nullptr), m_bounds(0, 0, -1, -1), m_visible(true), m_enabled(true), m_touchable(true), m_focusable(false), m_focused(false), m_focus_shown(false), m_hovered(false), m_editing(false) {}
    /// @brief Called when its size has changed, before it's drawn again.
    virtual void on_resize() {}
    /// @brief The controls in it, if it's a container.
    /// @return the container, or null
    virtual container_base* container() { return nullptr; }
    /// @brief The same.
    /// @return the container, or null
    const container_base* container() const { return const_cast<control_base*>(this)->container(); }
    /// @brief What it scrolls, if it does.
    /// @return the area, or null
    virtual scroll_area* scrolled_area() { return nullptr; }
    /// @brief The box that its shadow is of, if it's drawn as one that fills its bounds. What it's in draws the shadow, as
    /// it's outside of the control.
    /// @return the style, or null for no shadow whatever the theme says
    virtual const box_style* shadowed() const { return nullptr; }
    /// @brief The corners that its shadow has, for a control that doesn't draw its box with the style's.
    /// @param s the style that shadowed() gave
    /// @return the radius in pixels, or 255 for as round as can be
    virtual uint8_t shadow_radius(const box_style& s) const { return s.radius; }
    /// @brief Whether it keeps a finger that's moving, rather than letting what it's in scroll.
    /// @param across whether it's moving across, rather than up or down
    /// @return true if it does
    virtual bool holds(bool across) const {
        (void)across;
        return false;
    }
    /// @brief Which keys change it, if it has a value that an encoder can change. The ones that are only pressed don't.
    /// @param out_keys receives the keys
    /// @return false if it hasn't one
    virtual bool edited_by(edit_keys* out_keys) const {
        (void)out_keys;
        return false;
    }
    /// @brief Called when editing() has changed.
    virtual void on_editing() {}
    /// @brief Whether it keeps the keys and the focus to itself and what's in it, while it's shown over everything else: a
    /// message_box does. See display_base::show_over().
    /// @return true if it does
    virtual bool modal() const { return false; }
    /// @brief Shows a control over everything on the display, by putting it in what fills the display.
    /// @param popup the control. It's moved to cover all of it
    /// @return false if this isn't on a display
    bool show_over(control_base& popup);
    /// @brief Takes what show_over() showed away again.
    /// @param popup the control
    static void hide_over(control_base& popup);
    /// @brief What the control does with an event itself, before the application's handler has it.
    /// @param e what happened
    /// @return true if it's been handled. The application's handler for this control still gets it, but nothing it's in does
    virtual bool on_event(const event& e) {
        (void)e;
        return false;
    }

   public:
    /// @brief Not copyable: a control is in one place.
    control_base(const control_base&) = delete;
    /// @brief Not copyable: a control is in one place.
    /// @return *this
    control_base& operator=(const control_base&) = delete;
    /// @brief Takes it out of what it's in.
    virtual ~control_base();

    /// @brief The display that it's on.
    /// @return the display, or null
    display_base* display() const;
    /// @brief What it's in.
    /// @return the container, or null
    control_base* parent() const { return m_parent; }
    /// @brief The control after it, which is drawn over it.
    /// @return the control, or null
    control_base* next() const { return m_next; }
    /// @brief Where it is, in what it's in.
    /// @return the bounds. (x2 < x1 when it has no size yet)
    const srect16& bounds() const { return m_bounds; }
    /// @brief Moves it, or changes its size.
    /// @param value the bounds, in its container's coordinates
    void bounds(const srect16& value);
    /// @brief Its size.
    /// @return the size in pixels
    ssize16 dimensions() const { return ssize16(int16_t(m_bounds.x2 - m_bounds.x1 + 1), int16_t(m_bounds.y2 - m_bounds.y1 + 1)); }
    /// @brief Whether it's drawn.
    /// @return true if it is
    bool visible() const { return m_visible; }
    /// @brief Shows or hides it.
    /// @param value true to show it
    void visible(bool value);
    /// @brief Whether it paints every pixel in its bounds, with nothing showing through. What's
    /// under it isn't drawn then.
    /// @return true if it does
    virtual bool opaque() const { return false; }
    /// @brief Whether it can be used. A control in one that can't be, can't be either.
    /// @return true if it can
    bool enabled() const { return m_enabled; }
    /// @brief Sets whether it can be used. While it can't, it takes touches and does nothing with them, so
    /// that they don't go to what's behind it.
    /// @param value true if it can
    void enabled(bool value);
    /// @brief The theme it's drawn with: its own, or that of the nearest thing it's in that has one, or default_theme.
    /// @return the theme
    const control_theme& theme() const;
    /// @brief Gives it a theme, and what's in it.
    /// @param value the theme (it must outlive the control), or null for whatever it's in to say
    void theme(const control_theme* value) {
        invalidate();  // (the one that it had may have a bigger shadow)
        m_theme = value;
        invalidate();
    }
    /// @brief The part of its theme that it's drawn with now.
    /// @param pressed whether it's pressed
    /// @return the style: disabled, if it or anything it's in is, or else pressed (or being edited), focused, hovered or normal
    const control_style& style(bool pressed = false) const;
    /// @brief Whether it takes touches, rather than letting them through to what's behind it or what
    /// it's in. A label lets them through, to begin with, so that a panel with text in it is all one button.
    /// @return true if it does
    bool touchable() const { return m_touchable; }
    /// @brief Sets whether it takes touches. (What's in it still can, either way.)
    /// @param value true if it does
    void touchable(bool value) { m_touchable = value; }
    /// @brief Whether it can have the focus, which is what keys go to. Buttons, sliders and whatever else is used by hand can, to begin with.
    /// @return true if it can
    bool focusable() const { return m_focusable; }
    /// @brief Sets whether it can have the focus.
    /// @param value true if it can
    void focusable(bool value);
    /// @brief Gives it the focus, and scrolls to where it can be seen. It gets a focus event, and what had it a blur.
    /// @return false if it can't have it: it isn't focusable(), or isn't on a display, visible and enabled
    bool focus();
    /// @brief Whether it has the focus.
    /// @return true if it does
    bool focused() const { return m_focused; }
    /// @brief Whether it's being edited: an encoder's turns change its value, rather than moving the focus. It's drawn in the
    /// theme's pressed style while it is.
    /// @return true if it is
    bool editing() const { return m_editing; }
    /// @brief Begins to edit it, or leaves off. An encoder_input does this. It leaves off by itself when it loses the focus, and when
    /// the display's touched.
    /// @param value true to begin. It gets the focus
    /// @return false if it hasn't a value to edit, or can't have the focus
    bool editing(bool value);
    /// @brief Whether it can be edited.
    /// @param out_keys receives the keys that do it, or null
    /// @return true if it can
    bool editable(edit_keys* out_keys = nullptr) const {
        edit_keys keys;
        const bool can = edited_by(&keys);
        if (can && out_keys != nullptr) *out_keys = keys;
        return can;
    }
    /// @brief Whether a mouse is over it, and not over something that's in it.
    /// @return true if it is
    bool hovered() const { return m_hovered; }
    /// @brief Whether a point is on it, for one that isn't a rectangle.
    /// @param location the point, in its own coordinates
    /// @return true if it is
    virtual bool hit(spoint16 location) const { return location.x >= 0 && location.y >= 0 && location.x <= m_bounds.x2 - m_bounds.x1 && location.y <= m_bounds.y2 - m_bounds.y1; }
    /// @brief What's at a point: the frontmost control there that takes touches, in this one or this one itself.
    /// @param location the point, in its own coordinates
    /// @return the control, or null
    control_base* control_at(spoint16 location);
    /// @brief Turns the display's coordinates into its own.
    /// @param location a point on the display
    /// @return the same point, from this control's top left
    spoint16 to_local(spoint16 location) const;

    /// @brief Sets what hears of its events, and of the ones that what's in it doesn't handle.
    ///
    /// A handler can move, hide, add and remove controls. It mustn't destroy the event's target, or
    /// what that's in.
    /// @param callback the handler, or null
    /// @param state something for it, or null
    void on_event_callback(on_event_callback_type callback, void* state = nullptr) {
        m_on_event = callback;
        m_on_event_state = state;
    }
    /// @brief Sends an event to it, and to what it's in, until it's handled.
    /// @param e the event
    /// @return true if it was
    bool raise(const event& e);
    /// @brief Marks all of it to be drawn again.
    void invalidate();
    /// @brief Marks part of it to be drawn again.
    /// @param area the part, in its own coordinates
    void invalidate(const srect16& area);
};

/// @brief What a control needs to have others in it: a linked list of them, the first at the back. panel is
/// made from it, and panel::controls() is how they're got at.
class container_base {
    friend class control_base;
    friend class display_base;
    template <typename ControlType>
    friend class control_collection;
    control_base* m_first;
    size_t m_count;
    spoint16 m_offset;  // what's scrolled off the top left
    template <typename Visit>
    static void each_focusable(control_base& c, const Visit& visit);
    display_base* m_display;  // for the one that fills it

   protected:
    /// @brief An empty one.
    container_base() : m_first(nullptr), m_count(0), m_offset(0, 0), m_display(nullptr) {}
    ~container_base() = default;
    /// @brief Puts a control in, after taking it out of what it was in. It does nothing if that would put a
    /// container in itself.
    /// @param self the container
    /// @param child the control
    /// @param before the control that it goes just behind, or null to be in front of them all
    void link(control_base& self, control_base& child, control_base* before = nullptr);
    /// @brief Takes a control out. It does nothing if it isn't in this one.
    /// @param child the control
    void unlink(control_base& child);
    /// @brief Takes them all out.
    void unlink_all();
    /// @brief Takes it off the display.
    void detach();
    /// @brief Moves everything in it, as scrolling does. It has to be invalidated.
    /// @param value what's off its top left, in pixels
    void offset(spoint16 value) { m_offset = value; }
    /// @brief How far everything in it has been moved.
    /// @return what's off its top left, in pixels
    spoint16 offset() const { return m_offset; }

   public:
    /// @brief The control at the back.
    /// @return the control, or null. control_base::next() has the rest
    control_base* first() const { return m_first; }
    /// @brief How many controls are in it. It's kept, not counted.
    /// @return the number of controls
    size_t count() const { return m_count; }
};

/// @brief What a control paints with.
struct paint_context final {
    /// @brief The part that has to be painted, in the control's coordinates. It's never outside
    /// the control, and nothing outside it is drawn, whatever the control does.
    srect16 clip;
    /// @brief The display's scratch memory for draws, or null.
    draw_cache* cache;
    /// @brief The display's rendered glyphs, or null.
    font_glyph_cache* glyphs;
    /// @brief The scratch memory, for draws that take a reference.
    /// @return the display's, or gfx's draw_cache_none
    draw_cache& scratch() const { return cache != nullptr ? *cache : gfx::draw_cache_none; }
};

/// @brief Something on a display. Derive from it, and paint in on_paint().
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class control : public control_base {
   public:
    /// @brief What it's painted on.
    using surface_type = SurfaceType;
    /// @brief The pixels.
    using pixel_type = typename SurfaceType::pixel_type;

   protected:
    /// @brief Paints it. It's called for each part of it that's in a buffer, so it can be
    /// several times for one frame.
    /// @param destination the control: (0, 0) is its top left corner
    /// @param context the part to paint, and the display's caches
    virtual void on_paint(surface_type& destination, const paint_context& context) = 0;

   public:
    /// @brief Paints it. uix calls this.
    /// @param destination the control
    /// @param context the part to paint, and the display's caches
    void paint(surface_type& destination, const paint_context& context) { on_paint(destination, context); }
    /// @brief The box whose shadow what it's in has to draw. uix calls this.
    /// @param out_radius receives its corners' radius
    /// @return the style, or null if it hasn't one, or it's cast into it
    const box_style* cast_shadow(uint8_t* out_radius) const {
        const box_style* const s = this->shadowed();
        if (s == nullptr || s->shadow.inset || helpers::alpha_of(s->shadow_color) == 0) return nullptr;
        *out_radius = this->shadow_radius(*s);
        return s;
    }
};

namespace helpers {
// Draws with a paint: draw's called with a color or, for one that isn't, with a gfx paint that's fitted to a rectangle
template <typename Draw>
void with_paint(const uix_paint& paint, const srect16& fit, const Draw& draw) {
#ifndef UIX_NO_PAINTS
    if (!paint.solid()) return draw(paint.in(fit));
#else
    (void)fit;
#endif
    if (alpha_of(paint.color()) != 0) draw(paint.color());
}
// a color as one of a surface's own pixels: the nearest in its palette, if it has one
template <typename SurfaceType>
typename SurfaceType::pixel_type to_pixel(const SurfaceType& to, uix_pixel c) {
    using pixel_type = typename SurfaceType::pixel_type;
    if constexpr (pixel_type::is_indexed) {
        pixel_type result;
        if (to.palette() != nullptr) (void)to.palette()->nearest(gfx::convert<typename SurfaceType::palette_type::mapped_pixel_type>(c), &result);
        return result;
    } else {
        (void)to;
        return gfx::convert<pixel_type>(c);
    }
}
// a rectangle in a color that may be seen through
template <typename SurfaceType>
void fill(SurfaceType& to, const srect16& r, uix_pixel c) {
    if (r.x2 < r.x1 || r.y2 < r.y1) return;
    if (alpha_of(c) == 255) (void)gfx::draw::fast_filled_rectangle(to, r, to_pixel(to, c));
    else if (alpha_of(c) != 0) (void)gfx::draw::filled_rectangle(to, r, c);
}
// part of a rectangle in any paint: one that's fitted, is to all of it
template <typename SurfaceType>
void fill(SurfaceType& to, const srect16& part, const uix_paint& paint, const srect16& all, draw_cache& cache) {
    if (paint.solid()) return fill(to, part, paint.color());
#ifndef UIX_NO_PAINTS
    if (part.x2 >= part.x1 && part.y2 >= part.y1) (void)gfx::draw::filled_rectangle(to, part, paint.in(all), cache);
#else
    (void)all;
    (void)cache;
#endif
}
inline int corner(int width, int height, int radius) {
    const int most = (width < height ? width : height) / 2;
    return radius > most ? most : radius;
}
// How far past a box its shadow goes, at the most
inline int shadow_reach(const box_style& s) {
#ifndef UIX_NO_SHADOWS
    if (alpha_of(s.shadow_color) == 0 || s.shadow.inset) return 0;
    const int32_t x = s.shadow.offset.x.raw, y = s.shadow.offset.y.raw, ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    const int32_t blur = s.shadow.blur.raw < 0 ? 0 : s.shadow.blur.raw, far = (ax > ay ? ax : ay) + s.shadow.spread.raw + blur + blur / 2;
    return far <= 0 ? 0 : int((far + 255) >> 8) + 2;
#else
    (void)s;
    return 0;
#endif
}
template <typename SurfaceType>
void shadow(SurfaceType& to, const srect16& r, const box_style& s, int radius, draw_cache& cache, const srect16& clip) {
#ifndef UIX_NO_SHADOWS
    if (alpha_of(s.shadow_color) == 0 || r.x2 < r.x1 || r.y2 < r.y1) return;
    const int16_t far = int16_t(shadow_reach(s));
    if (!r.inflate(far, far).intersects(clip)) return;
    (void)gfx::draw::shadow(to, r, s.shadow_color, corner_radii(corner(r.width(), r.height(), radius)), s.shadow, cache, clip);
#else
    (void)to, (void)r, (void)s, (void)radius, (void)cache, (void)clip;
#endif
}
// a box with round corners and an outline, where it's in clip. Its shadow's drawn only if that's in the box
template <typename SurfaceType>
void box(SurfaceType& to, const srect16& r, const uix_paint& background, const uix_paint& border, int border_width, int radius, draw_cache& cache, const srect16& clip) {
    if (r.x2 < r.x1 || r.y2 < r.y1 || clip.x2 < clip.x1 || clip.y2 < clip.y1 || !r.intersects(clip)) return;
    radius = corner(r.width(), r.height(), radius);
    const srect16 part = r.crop(clip);
    if (border.empty()) border_width = 0;
    const auto shape = [&](const srect16& b, const uix_paint& c, int rr) {
        if (c.empty() || b.x2 < b.x1 || b.y2 < b.y1 || !b.intersects(part)) return;
        if (rr <= 0) fill(to, b.crop(part), c, r, cache);
        else with_paint(c, r, [&](const auto& p) { (void)gfx::draw::filled_rounded_rectangle(to, b, p, corner_radii(rr), cache, part); });
    };
    if (border_width <= 0) {
        shape(r, background, radius);
    } else if (background.opaque()) {
        shape(r, border, radius);
        shape(r.inflate(int16_t(-border_width), int16_t(-border_width)), background, radius - border_width);
    } else {
        shape(r, background, radius);
        // (the line's middle)
        const auto at = [](int edge, int in) { return coord(fixed24_8::from_raw(edge * 256 + in * 128)); };
        const int in = border_width - 1;
        const coord_rect middle(at(r.x1, in), at(r.y1, in), at(r.x2, -in), at(r.y2, -in));
        with_paint(border, r, [&](const auto& p) { (void)gfx::draw::rounded_rectangle(to, middle, p, corner_radii(radius > border_width / 2 ? radius - border_width / 2 : 0), border_width, cache, part); });
    }
}
// the same, from a style, with the shadow that's cast into it
template <typename SurfaceType>
void box(SurfaceType& to, const srect16& r, const box_style& s, draw_cache& cache, const srect16& clip) {
    box(to, r, s.background, s.border, s.border_width, s.radius, cache, clip);
#ifndef UIX_NO_SHADOWS
    if (s.shadow.inset) shadow(to, r, s, s.radius, cache, clip);
#endif
}
// what's held: a box with its shadow inside of the control as well
template <typename SurfaceType>
void handle_box(SurfaceType& to, const srect16& r, const box_style& s, draw_cache& cache, const srect16& clip) {
    if (!s.shadow.inset) shadow(to, r, s, s.radius, cache, clip);
    box(to, r, s, cache, clip);
}
// a piece of text
template <typename SurfaceType>
void text(SurfaceType& to, const srect16& at, const text_info& info, const text_layout& layout, const uix_paint& paint, const srect16& fit, const paint_context& context) {
#ifndef UIX_NO_PAINTS
    if (!paint.solid()) {
        if (!at.intersects(context.clip)) return;
        const srect16 clip = at.crop(context.clip);
        if (context.glyphs != nullptr) (void)gfx::draw::text(to, at, info, layout, paint.in(fit), *context.glyphs, context.scratch(), clip);
        else (void)gfx::draw::text(to, at, info, layout, paint.in(fit), context.scratch(), clip);
        return;
    }
#else
    (void)fit;
#endif
    const uix_pixel color = paint.color();
    if (alpha_of(color) == 0) return;
    if (context.glyphs != nullptr) (void)gfx::draw::fast_text(to, at, info, layout, color, *context.glyphs);
    else (void)gfx::draw::fast_text(to, at, info, layout, color);
}
}  // namespace helpers

namespace helpers {
// An icon of any kind, for controls that needn't have one: only the kinds that are given to it are linked
template <typename SurfaceType>
class any_icon final {
    typedef void (*draw_type)(SurfaceType& to, spoint16 at, size16 size, const void* data, const uix_paint& paint, const srect16& fit, rotation turned, const paint_context& context);
    draw_type m_draw;
    const void* m_data;
    size16 m_size;

   public:
    any_icon() : m_draw(nullptr), m_data(nullptr), m_size(0, 0) {}
    template <typename IconType>
    explicit any_icon(const IconType& icon) : m_draw(nullptr), m_data(icon.cspan(point16(0, 0)).cdata), m_size(icon.dimensions()) {
        static_assert(IconType::pixel_type::has_alpha && IconType::pixel_type::channels == 1, "an icon is a bitmap with only alpha, such as const_bitmap<alpha_pixel<4>>");
        m_draw = [](SurfaceType& to, spoint16 at, size16 size, const void* data, const uix_paint& paint, const srect16& fit, rotation turned, const paint_context& context) {
            const const_bitmap<typename IconType::pixel_type> from(size, data);
#ifndef UIX_NO_PAINTS
            // (gfx's draw for a paint doesn't turn it, but for turning the paint with it)
            if (!paint.solid() && turned == rotation::none) return (void)gfx::draw::icon(to, at, from, paint.in(fit), false, context.scratch(), context.clip);
#endif
            (void)fit, (void)context;
            if (alpha_of(paint.color()) != 0) (void)gfx::draw::fast_icon(to, at, from, paint.color(), turned);
        };
    }
    bool empty() const { return m_draw == nullptr || m_size.width == 0 || m_size.height == 0; }
    size16 dimensions() const { return m_size; }
    void draw(SurfaceType& to, spoint16 at, const uix_paint& paint, const srect16& fit, const paint_context& context, rotation turned = rotation::none) const {
        if (!empty()) m_draw(to, at, m_size, m_data, paint, fit, turned, context);
    }
};
}  // namespace helpers

/// @brief Goes over a container's controls, from the one at the back to the one in front.
///
/// It only goes forward. It's good until its control is taken out, or put in something else: after that,
/// don't use it. Nothing that's done to the other controls matters to it.
/// @tparam ControlType what it gives: control<SurfaceType>, or const that
template <typename ControlType>
class control_iterator final : public gfx::forward_iterator_base<control_iterator<ControlType>, ControlType> {
    template <typename T>
    friend class control_collection;
    template <typename T>
    friend class control_iterator;
    using base_type = gfx::forward_iterator_base<control_iterator<ControlType>, ControlType>;
    friend base_type;
    control_base* m_at;

    ControlType& deref() const { return *static_cast<ControlType*>(m_at); }
    void increment() { m_at = m_at->next(); }
    bool equals(const control_iterator& rhs) const { return m_at == rhs.m_at; }

   public:
    /// @brief One that's at the end of any container.
    control_iterator() : m_at(nullptr) {}
    /// @brief One that's at a control.
    /// @param at the control, or null for the end
    explicit control_iterator(control_base* at) : m_at(at) {}
    /// @brief An iterator converts to a read-only one.
    /// @param rhs the iterator
    template <typename T, typename = gfx::helpers::enable_if_t<gfx::helpers::is_same_v<const T, ControlType>>>
    control_iterator(const control_iterator<T>& rhs) : m_at(rhs.m_at) {}
};

/// @brief The controls in a panel, as a container: what panel::controls() returns. The first is at the back, and
/// the last is in front of the others.
///
///     for (auto& c : main_panel.controls()) c.enabled(false);
///     main_panel.controls().push_back(late_arrival);
///
/// It's a view: small, and good for as long as the panel is. It holds references and not copies, as the application
/// owns the controls, and that's how it's different from a standard container:
///
/// - Putting a control in takes it out of whatever it was in. That can be the same panel, so push_back()
///   brings one that's in there already to the front.
/// - Taking one out doesn't destroy it.
///
/// Iterators only go forward. size() doesn't have to count, but back(), push_back() and insert() go along the list.
/// @tparam ControlType what's in it: control<SurfaceType>, or const that for a read-only one
template <typename ControlType>
class control_collection final {
    template <typename T>
    friend class control_collection;
    using container_type = gfx::helpers::conditional_t<gfx::helpers::is_const_v<ControlType>, const container_base, container_base>;
    using owner_type = gfx::helpers::conditional_t<gfx::helpers::is_const_v<ControlType>, const control_base, control_base>;
    container_type* m_container;
    owner_type* m_owner;

   public:
    /// @brief The element type, without const.
    using value_type = gfx::helpers::remove_const_t<ControlType>;
    /// @brief The type of sizes.
    using size_type = size_t;
    /// @brief Signed distance between iterators.
    using difference_type = gfx::index_diff_t;
    /// @brief What a control is returned as.
    using reference = ControlType&;
    /// @brief A control, always read-only.
    using const_reference = const ControlType&;
    /// @brief The iterator type.
    using iterator = control_iterator<ControlType>;
    /// @brief The read-only iterator type.
    using const_iterator = control_iterator<const value_type>;

    /// @brief A panel's controls. Use panel::controls().
    /// @param container the panel, as a container
    /// @param owner the panel, as a control
    control_collection(container_type& container, owner_type& owner) : m_container(&container), m_owner(&owner) {}

    /// @brief The control at the back.
    /// @return an iterator at it
    iterator begin() const { return iterator(m_container->first()); }
    /// @brief Past the control in front.
    /// @return the end
    iterator end() const { return iterator(); }
    /// @brief The control at the back, read-only.
    /// @return an iterator at it
    const_iterator cbegin() const { return const_iterator(m_container->first()); }
    /// @brief Past the control in front.
    /// @return the end
    const_iterator cend() const { return const_iterator(); }
    /// @brief How many controls there are.
    /// @return the number of controls
    size_t size() const { return m_container->count(); }
    /// @brief Whether there are none.
    /// @return true if there are none
    bool empty() const { return m_container->first() == nullptr; }
    /// @brief The control at the back. There has to be one.
    /// @return the control
    reference front() const { return *begin(); }
    /// @brief The control in front of the others. There has to be one.
    /// @return the control
    reference back() const {
        control_base* c = m_container->first();
        while (c->next() != nullptr) c = c->next();
        return *iterator(c);
    }

    /// @brief Puts a control in front of the others.
    /// @param item the control
    void push_back(value_type& item) const { m_container->link(*m_owner, item); }
    /// @brief Puts a control behind the others.
    /// @param item the control
    void push_front(value_type& item) const { m_container->link(*m_owner, item, m_container->first()); }
    /// @brief Puts a control just behind another.
    /// @param position the other one, or end() for in front of them all
    /// @param item the control
    /// @return an iterator at the control, or end() if it has this panel in it, and so can't go in
    iterator insert(const_iterator position, value_type& item) const {
        m_container->link(*m_owner, item, position.m_at);
        return item.parent() == m_owner ? iterator(&item) : end();
    }
    /// @brief Takes a control out.
    /// @param position the control
    /// @return an iterator at the one that was in front of it, or end()
    iterator erase(const_iterator position) const {
        control_base* const next = position.m_at->next();
        m_container->unlink(*position.m_at);
        return iterator(next);
    }
    /// @brief Takes a control out. It does nothing if it isn't in here.
    /// @param item the control
    void remove(value_type& item) const { m_container->unlink(item); }
    /// @brief Takes them all out.
    void clear() const { m_container->unlink_all(); }
};

/// @brief A control with others in it. They're cut off at its edges.
///
/// controls() is what's in it. A panel paints its background(), and then them, by itself. **A class derived from it only
/// has to call paint_controls() if it overrides on_paint()**, and doesn't call panel::on_paint() from there.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class panel : public control<SurfaceType>, public container_base {
   public:
    /// @brief What can be in it.
    using control_type = control<SurfaceType>;
    /// @brief What controls() returns.
    using controls_type = control_collection<control_type>;
    /// @brief What controls() returns for a const panel.
    using const_controls_type = control_collection<const control_type>;
    /// @brief The pixels.
    using pixel_type = typename SurfaceType::pixel_type;

   private:
    uix_paint m_background;
    bool m_framed;

   protected:
    container_base* container() override { return this; }
    const box_style* shadowed() const override { return m_framed ? &this->style() : nullptr; }
    /// @brief Where one of its controls is to be painted, in this panel's coordinates.
    ///
    /// That's the control's bounds(), unless this is a panel that scrolls. A scroll_panel leaves the bounds of what's in it
    /// alone, and says how far it's scrolled in offset(). So a control at y = 300, in a panel that's scrolled down
    /// by 250, has bounds() that still say 300, and this says 50.
    /// @param c the control, which has to be in this panel
    /// @return its bounds(), less offset(). It can be outside of the panel
    srect16 placed(const control_base& c) const { return c.bounds().offset(int16_t(-this->offset().x), int16_t(-this->offset().y)); }
    /// @brief Finds how much can be left out of painting a part of the panel, because it would only be painted over.
    ///
    /// It looks for the frontmost control that's visible(), is opaque() (it paints every pixel in its bounds), and
    /// has all of clip inside of it. Whatever's behind that one can't be seen there: neither the panel's own
    /// background, nor the controls before it in the list. So on_paint() skips its background when there is
    /// one, and has paint_controls() begin with it.
    ///
    /// It's there to save time. A panel that never calls it looks the same, and paints more.
    /// @param clip the part to be painted: paint_context::clip
    /// @return the control to begin painting with, or null if the background shows
    control_base* cover(const srect16& clip) const {
        control_base* from = nullptr;
        for (control_base* c = this->first(); c != nullptr; c = c->next())
            if (c->visible() && c->opaque() && placed(*c).contains(clip)) from = c;
        return from;
    }
    /// @brief Paints the controls that are in it, from the back to the front, each cut off at the panel's edges.
    ///
    /// panel::on_paint() calls it, so most panels never have to. **If you override on_paint(), call either
    /// that or this, or nothing that's in the panel is drawn.** Anything that's painted before the call is behind the
    /// controls, and anything after it is in front of them. button does the first, and scroll_panel's bars are the second:
    ///
    ///     void on_paint(SurfaceType& destination, const uix::paint_context& context) override {
    ///         uix::control_base* const from = this->cover(context.clip);
    ///         if (from == nullptr) paint_my_background(destination, context);
    ///         this->paint_controls(destination, context, from);
    ///     }
    /// @param destination the panel's surface, as on_paint() was given it
    /// @param context the part to paint, and the display's caches, as on_paint() was given it
    /// @param from the first to paint: what cover() returned, or null for all of them
    void paint_controls(SurfaceType& destination, const paint_context& context, control_base* from = nullptr) {
        const srect16 clip = context.clip;
        const srect16 at = destination.target_bounds();
        const auto shadow_of = [&](control_base& c, const srect16& r) {
            uint8_t radius;
            const box_style* const s = static_cast<control_type&>(c).cast_shadow(&radius);
            if (s != nullptr) helpers::shadow(destination, r, *s, radius, context.scratch(), clip);
        };
        for (control_base* c = from != nullptr ? from : this->first(); c != nullptr; c = c->next()) {
            const srect16 r = placed(*c);
            if (!c->visible() || r.x2 < r.x1 || r.y2 < r.y1) continue;
            shadow_of(*c, r);
            if (!r.intersects(clip)) continue;
            const srect16 part = r.crop(clip);
            SurfaceType to(destination.target(), r.offset(at.x1, at.y1), part.offset(at.x1, at.y1));
            paint_context inner = context;
            inner.clip = part.offset(int16_t(-r.x1), int16_t(-r.y1));
            static_cast<control_type*>(c)->paint(to, inner);
        }
    }
    /// @brief Paints what's behind the controls: the background(), or the theme's box if it's framed().
    /// @param destination the panel's surface, as on_paint() was given it
    /// @param context the part to paint, and the display's caches, as on_paint() was given it
    void paint_background(SurfaceType& destination, const paint_context& context) {
        const srect16 all(spoint16(0, 0), this->dimensions());
        if (!m_framed) return helpers::fill(destination, context.clip, m_background, all, context.scratch());
        box_style s = this->style();
        if (!m_background.empty()) s.background = m_background;
        helpers::box(destination, all, s, context.scratch(), context.clip);
    }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        control_base* const from = cover(context.clip);
        if (from == nullptr) paint_background(destination, context);
        paint_controls(destination, context, from);
    }

   public:
    /// @brief An empty panel, that whatever's behind it shows through.
    panel() : m_background(), m_framed(false) {}
    ~panel() override {
        this->detach();
        this->unlink_all();
    }
    /// @brief Puts controls in it, in place of the ones that are. The first is at the back. The
    /// array is only read here, so it can be a temporary one: panel.controls({&label1, &label2})
    /// @param items the controls
    template <size_t Count>
    void controls(control_type* const (&items)[Count]) {
        this->unlink_all();
        for (control_type* c : items) this->link(*this, *c);
    }
    /// @brief The controls in it, to go over, add to or take from: panel.controls().push_back(label3)
    ///
    /// While something's open over everything else (a drop_down's list), that's among the root panel's.
    /// @return the controls. The first is at the back
    controls_type controls() { return controls_type(*this, *this); }
    /// @brief The controls in it, read-only.
    /// @return the controls. The first is at the back
    const_controls_type controls() const { return const_controls_type(*this, *this); }
    /// @brief What's behind the controls.
    /// @return the paint
    const uix_paint& background() const { return m_background; }
    /// @brief Sets what's behind the controls: a color, a gradient or a texture. It's transparent to begin with.
    /// @param value the paint
    void background(const uix_paint& value) {
        if (value == m_background) return;
        m_background = value;
        this->invalidate();
    }
    /// @brief Whether it's drawn as a box, in its theme's style.
    /// @return true if it is
    bool framed() const { return m_framed; }
    /// @brief Sets whether it's drawn as a box: with its theme's border, corners and shadow, and its background unless it has a
    /// background() of its own. A card, say. (What's in it isn't cut off at round corners, only at its edges.)
    /// @param value true if it is
    void framed(bool value) {
        if (value == m_framed) return;
        this->invalidate();
        m_framed = value;
        this->invalidate();
    }
    bool opaque() const override { return m_background.opaque() && (!m_framed || this->style().radius == 0); }
};
}  // namespace uix
#endif
