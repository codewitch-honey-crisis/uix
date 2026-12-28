#ifndef UIX_KEYBOARD_HPP
#define UIX_KEYBOARD_HPP
/// @file uix_keyboard.hpp
/// A keyboard on the display, to type with a finger: keyboard, and the layouts that say what's on one.
#include "uix_input.hpp"
#include "uix_scroll.hpp"

namespace uix {
/// @brief What a key of an onscreen keyboard does.
enum struct keyboard_action : uint8_t {
    /// @brief It's a key: it types its character, or it's enter, backspace or the like.
    key,
    /// @brief Shift. A tap is for the next key, and two quick ones are for all of them, until it's tapped again.
    shift,
    /// @brief It shows another page of the layout.
    page,
    /// @brief It holds one of the key_modifiers for the next key: control, say.
    modifier
};
/// @brief What shift is doing.
enum struct keyboard_shift : uint8_t {
    /// @brief Nothing.
    off,
    /// @brief It's on for the next key.
    once,
    /// @brief It's on until it's tapped again.
    locked
};
/// @brief A picture for a key that has no character. The keyboard draws them itself, so the font needn't have them.
enum struct keyboard_icon : uint8_t {
    /// @brief None: it has text.
    none,
    /// @brief An arrow with a wide end, pointing up. There's a line under it while shift's locked.
    shift,
    /// @brief The box with a cross in it.
    backspace,
    /// @brief The arrow that turns to the left.
    enter,
    /// @brief An arrow to a line.
    tab,
    /// @brief An arrow to the left.
    left,
    /// @brief An arrow to the right.
    right,
    /// @brief An arrow up.
    up,
    /// @brief An arrow down.
    down
};
/// @brief What a layout goes by when it says what the keys are.
struct keyboard_state final {
    /// @brief Which page's showing. The first is 0, and what the others are is up to the layout.
    uint8_t page;
    /// @brief What shift is doing.
    keyboard_shift shift;
    /// @brief The key_modifiers that are held for the next key.
    uint8_t modifiers;
    /// @brief Whether letters are capitals.
    /// @return true if they are
    bool shifted() const { return shift != keyboard_shift::off; }
};
/// @brief A key that a layout has placed.
struct keyboard_key final {
    /// @brief Where it is, in the keyboard's coordinates. A touch between keys is taken to be the nearest one.
    srect16 bounds;
    /// @brief What it does.
    keyboard_action action;
    /// @brief Which key it is, for keyboard_action::key: key_code::character for one that types something.
    key_code key;
    /// @brief What it types, in Unicode, or 0.
    uint32_t character;
    /// @brief What's written on it, in UTF-8, or null for its character. It has to stay where it is.
    const char* text;
    /// @brief A picture, in place of that.
    keyboard_icon icon;
    /// @brief For keyboard_action::page, the page. For keyboard_action::modifier, the key_modifiers.
    uint8_t value;
    /// @brief Whether it goes on typing while it's held, as backspace does. One that does types when it's touched, and the others when they're let go of.
    bool repeats;
    /// @brief Whether it's drawn as the keys around the letters are, to be told from them.
    bool special;

    /// @brief One that does nothing.
    keyboard_key() : bounds(0, 0, -1, -1), action(keyboard_action::key), key(key_code::none), character(0), text(nullptr), icon(keyboard_icon::none), value(0), repeats(false), special(false) {}
    /// @brief One that types a character.
    /// @param at where it is
    /// @param character_ what it types, in Unicode
    keyboard_key(const srect16& at, uint32_t character_) : keyboard_key() {
        bounds = at;
        key = key_code::character;
        character = character_;
    }
    /// @brief One that's some other key.
    /// @param at where it is
    /// @param key_ the key
    /// @param icon_ its picture
    /// @param repeats_ whether it goes on while it's held
    keyboard_key(const srect16& at, key_code key_, keyboard_icon icon_, bool repeats_ = false) : keyboard_key() {
        bounds = at;
        key = key_;
        icon = icon_;
        repeats = repeats_;
        special = true;
    }
    /// @brief One that changes the keyboard.
    /// @param at where it is
    /// @param action_ what it does
    /// @param value_ the page, or the key_modifiers
    /// @param text_ what's written on it
    /// @param icon_ or its picture
    keyboard_key(const srect16& at, keyboard_action action_, uint8_t value_, const char* text_, keyboard_icon icon_ = keyboard_icon::none) : keyboard_key() {
        bounds = at;
        action = action_;
        value = value_;
        text = text_;
        icon = icon_;
        special = true;
    }
};
/// @brief Receives a layout's keys. Anything but success stops the layout, which returns it.
using keyboard_key_callback = uix_result (*)(const keyboard_key& key, void* state);

/// @brief Decides what keys there are, and where they go. Derive from it for a layout of your own, for another language or a
/// number pad. It's to a keyboard what gfx's text_layout is to text.
///
/// It's asked each time that something's drawn or touched, so it has to say the same each time that it's asked the same thing.
class keyboard_layout {
   protected:
    ~keyboard_layout() = default;

   public:
    /// @brief Places the keys, one at a time. There can be up to 254.
    ///
    /// Shift can change what a key types, but the keys have to be the same ones in the same order. Another page can have any.
    /// @param state the page, and what shift is doing
    /// @param bounds the rectangle to put them in: all of the keyboard
    /// @param callback receives each key
    /// @param callback_state passed to callback
    /// @return the result
    virtual uix_result layout(const keyboard_state& state, const srect16& bounds, keyboard_key_callback callback, void* callback_state) const = 0;
};
/// @brief A phone's keyboard, as it is in the US: the letters, and two pages of digits and symbols. All of ASCII is on it.
///
///     static uix::qwerty_layout wide_apart;
///     wide_apart.gap = 8;
///     keys.layout(wide_apart);
class qwerty_layout final : public keyboard_layout {
   public:
    /// @brief The space between the keys, in pixels.
    int16_t gap;
    /// @brief The space around them all, in pixels.
    smargins16 margins;
    /// @brief One with 4 pixels between the keys, and around them.
    qwerty_layout() : gap(4), margins(4, 4, 4, 4) {}
    /// @brief Places the keys, one at a time.
    /// @param state the page: 0 is the letters, and 1 and 2 are symbols
    /// @param bounds the rectangle to put them in
    /// @param callback receives each key
    /// @param callback_state passed to callback
    /// @return the result
    uix_result layout(const keyboard_state& state, const srect16& bounds, keyboard_key_callback callback, void* callback_state) const override;
};

namespace helpers {
// What a keyboard does with touches and keys, whatever it's drawn on
class keyboard_keys final : public ticker {
    static constexpr uint8_t none = 255;
    struct held_key final {
        uint8_t index;  // or none
        bool done;      // it's typed already
    };
    control_base& m_control;
    const keyboard_layout* m_layout;
    control_base* m_target;
    input* m_device;
    keyboard_state m_state;
    held_key m_held[UIX_CONTACTS];
    uint8_t m_at;  // the key that keys are on, if the keyboard has the focus
    bool m_tapped;
    uint32_t m_tap;
    uint8_t m_repeating;  // the contact that is
    uint32_t m_next;

    srect16 all() const { return srect16(spoint16(0, 0), m_control.dimensions()); }
    uint8_t nearest(const event& e) const;
    void invalidate(uint8_t index);
    void hold(size_t contact, uint8_t index);
    void act(uint8_t index, uint32_t now);
    void changed();
    bool toward(int across, int down);

   protected:
    bool on_tick(uint32_t now) override;

   public:
    static qwerty_layout qwerty;
    explicit keyboard_keys(control_base& control);
    const keyboard_layout& layout() const { return *m_layout; }
    void layout(const keyboard_layout& value);
    control_base* target() const { return m_target; }
    void target(control_base* value) { m_target = value; }
    const keyboard_state& state() const { return m_state; }
    void state(const keyboard_state& value);
    void send(const keyboard_key& key, uint32_t now, bool repeat);
    bool find(uint8_t index, keyboard_key* out_key) const;
    bool pressed(uint8_t index) const;
    uint8_t at() const { return m_at; }
    bool on_event(const event& e);
    // goes over the keys: visit(key, index)
    template <typename Visit>
    void each(const Visit& visit) const {
        struct pass final {
            const Visit& visit;
            uint8_t index;
        } p{visit, 0};
        (void)m_layout->layout(m_state, all(), [](const keyboard_key& k, void* s) {
            pass& q = *(pass*)s;
            if (q.index == none) return uix_result::canceled;
            q.visit(k, q.index++);
            return uix_result::success;
        }, &p);
    }
};
// a picture's lines, in 16ths of its size. The number of points in each, and then 0
struct keyboard_picture final {
    const uint8_t* sizes;
    const int8_t* points;
    static keyboard_picture of(keyboard_icon icon, bool locked);
};
}  // namespace helpers

/// @brief A keyboard on the display, like a phone's. What's typed goes to the control that has the focus, as if it had come from a
/// key_input, so it's for a text_box, a console or anything else that takes keys. **Touching it doesn't move the focus.**
///
///     static uix::keyboard<surface_type> keys;
///     keys.font(face);                          // any font, and it finds a size
///     keys.bounds({0, 120, 319, 239});
///     main_panel.controls({&name_box, &keys});
///
/// Its keys are drawn in the theme's style, as buttons are, and one that's on (shift) in its accent. What's on it is up to its
/// layout(), which is a qwerty_layout to begin with.
///
/// With a joypad or a few buttons, make it focusable(true) and give it a target(). Then the arrows go from key to key, and enter presses one.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class keyboard : public control<SurfaceType> {
    helpers::keyboard_keys m_keys;
    const uix::font* m_font;
    fixed24_8 m_font_size, m_fitted;
    uix_paint m_background;
    text_layout_cache* m_cache;

    // about half of the smallest key
    fixed24_8 fitted() {
        if (m_font_size.raw != 0) return m_font_size;
        if (m_fitted.raw != 0) return m_fitted;
        int32_t least = 0;
        m_keys.each([&](const keyboard_key& k, uint8_t) {
            const int32_t w = int32_t(k.bounds.x2) - k.bounds.x1 + 1, h = int32_t(k.bounds.y2) - k.bounds.y1 + 1, size = h * 11 / 20 < w * 9 / 10 ? h * 11 / 20 : w * 9 / 10;
            if (least == 0 || size < least) least = size;
        });
        m_fitted = fixed24_8(least < 6 ? int32_t(6) : least);
        return m_fitted;
    }
    static uint8_t between(int a, int b) { return uint8_t((a + b) / 2); }
    void paint_icon(SurfaceType& destination, const srect16& r, keyboard_icon icon, const uix_paint& color, const paint_context& context) {
        const int w = r.width(), h = r.height(), size = (w < h ? w : h) * 9 / 20;
        if (size < 4) return;
        const int32_t left = (int32_t(r.x1) + r.x2 - size + 1) * 128, top = (int32_t(r.y1) + r.y2 - size + 1) * 128, wide = size * 256 / 10 < 288 ? 288 : size * 256 / 10;
        const helpers::keyboard_picture p = helpers::keyboard_picture::of(icon, m_keys.state().shift == keyboard_shift::locked);
        const int8_t* from = p.points;
        helpers::with_paint(color, r, [&](const auto& paint) {
            for (const uint8_t* n = p.sizes; n != nullptr && *n != 0; ++n) {
                pointfx points[8];
                for (int i = 0; i < *n; ++i, from += 2) points[i] = pointfx(fixed24_8::from_raw(left + from[0] * size * 16), fixed24_8::from_raw(top + from[1] * size * 16));
                (void)gfx::draw::polyline(destination, const_pathfx(*n, points), paint, coord(fixed24_8::from_raw(wide)), line_cap::round, line_join::round, 4, context.scratch(), context.clip);
            }
        });
    }
    void paint_text(SurfaceType& destination, const keyboard_key& k, const uix_paint& color, const paint_context& context) {
        if (m_font == nullptr) return;
        char one[8] = {};
        const char* text = k.text;
        if (text == nullptr) {
            size_t n = sizeof(one) - 1;
            if (k.character <= ' ' || text_encoding::utf8.from_utf32(int32_t(k.character), one, &n) != gfx::text_result::success) return;
            text = one;
        }
        default_text_layout layout(text_justify::center, text_wrap::none);
        layout.cache = m_cache;
        text_info info(text, *m_font);
        info.font_size = fitted();
        if (text_encoding::utf8.length(text) > 1) {
            // a word's smaller, and has to fit
            info.font_size = fixed24_8::from_raw(info.font_size.raw * 2 / 3);
            srect16 area;
            const int32_t room = k.bounds.width() * 9 / 10;
            if (layout.measure(info, srect16(0, 0, 4095, 4095), &area) == uix_result::success && int32_t(area.width()) > room && room > 0)
                info.font_size = fixed24_8::from_raw(info.font_size.raw * room / int32_t(area.width()));
        }
        helpers::text(destination, k.bounds, info, layout, color, k.bounds, context);
    }

   protected:
    // (a finger that slides along it is on its way to another key)
    bool holds(bool) const override { return true; }
    void on_resize() override { m_fitted = fixed24_8(); }
    bool on_event(const event& e) override { return m_keys.on_event(e); }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const srect16 whole(spoint16(0, 0), this->dimensions());
        helpers::fill(destination, context.clip, m_background, whole, context.scratch());
        const control_style& normal = this->style();
        const control_theme& theme = this->theme();
        const bool keyed = &normal == &theme.focused;
        const control_style& plain = keyed ? theme.normal : normal;
        m_keys.each([&](const keyboard_key& k, uint8_t index) {
            const bool down = m_keys.pressed(index), at = keyed && index == m_keys.at();
            const control_style& s = down ? this->style(true) : at ? normal : plain;
            const srect16& r = k.bounds;
            const int16_t far = int16_t(helpers::shadow_reach(s));
            if (r.x2 < r.x1 || r.y2 < r.y1 || !r.inflate(far, far).intersects(context.clip)) return;
            const keyboard_state& state = m_keys.state();
            const bool on = !down && ((k.action == keyboard_action::shift && state.shifted()) || (k.action == keyboard_action::modifier && (state.modifiers & k.value) != 0));
            box_style look = s;
            if (on) {
                look.background = s.accent;
            } else if (k.special && !down && s.background.solid() && s.border.solid()) {
                const uix_pixel a = s.background.color(), b = s.border.color();
                look.background = uix_pixel(between(a.template channel<channel_name::R>(), b.template channel<channel_name::R>()), between(a.template channel<channel_name::G>(), b.template channel<channel_name::G>()),
                                            between(a.template channel<channel_name::B>(), b.template channel<channel_name::B>()), a.template channel<channel_name::A>());
            }
            helpers::handle_box(destination, r, look, context.scratch(), context.clip);
            if (!r.intersects(context.clip)) return;
            if (k.icon != keyboard_icon::none) paint_icon(destination, r, k.icon, s.foreground, context);
            else paint_text(destination, k, s.foreground, context);
        });
    }

   public:
    /// @brief One with the letters showing, and no font.
    keyboard() : m_keys(*this), m_font(nullptr), m_font_size(), m_fitted(), m_cache(nullptr) {}
    bool opaque() const override { return m_background.opaque(); }
    /// @brief The layout.
    /// @return the layout
    const keyboard_layout& layout() const { return m_keys.layout(); }
    /// @brief Sets the layout, and goes to its first page.
    /// @param value the layout (it must outlive the control)
    void layout(const keyboard_layout& value) {
        m_keys.layout(value);
        m_fitted = fixed24_8();
        this->invalidate();
    }
    /// @brief The control that what's typed goes to.
    /// @return the control, or null for whichever has the focus
    control_base* target() const { return m_keys.target(); }
    /// @brief Sets the control that what's typed goes to, whether it has the focus or not.
    /// @param value the control, or null for whichever has the focus. If it goes away first, set this to null
    void target(control_base* value) { m_keys.target(value); }
    /// @brief The page that's showing, and what shift is doing.
    /// @return the state
    const keyboard_state& state() const { return m_keys.state(); }
    /// @brief Sets the page that's showing, and what shift is doing: {1, uix::keyboard_shift::off, 0} for the digits, on a qwerty_layout.
    /// @param value the state
    void state(const keyboard_state& value) { m_keys.state(value); }
    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_font; }
    /// @brief Sets the font. Only what's written on the keys needs to be in it: arrows and the like are drawn.
    /// @param value the font (it must outlive the control)
    void font(const uix::font& value) {
        m_font = &value;
        this->invalidate();
    }
    /// @brief The size that was asked for.
    /// @return the size in pixels, or 0 to go by the size of the keys
    fixed24_8 font_size() const { return m_font_size; }
    /// @brief Sets the font's size. Words, such as ABC, are two thirds of it.
    /// @param value the size in pixels, or 0 to go by the size of the keys
    void font_size(coord value) {
        const fixed24_8 v = value;
        m_font_size = v.raw < 0 ? fixed24_8() : v;
        this->invalidate();
    }
    /// @brief The size that letters are drawn at: font_size(), or what goes with the keys.
    /// @return the size in pixels
    fixed24_8 actual_font_size() { return fitted(); }
    /// @brief What's behind the keys.
    /// @return the paint
    const uix_paint& background() const { return m_background; }
    /// @brief Sets what's behind the keys: a color, a gradient or a texture. It's transparent to begin with.
    /// @param value the paint
    void background(const uix_paint& value) {
        if (value == m_background) return;
        m_background = value;
        this->invalidate();
    }
    /// @brief Sets where the text's measurements are kept from one time to the next. Several controls can share one.
    /// @param value the cache, or null
    void layout_cache(text_layout_cache* value) { m_cache = value; }
};
}  // namespace uix
#endif
