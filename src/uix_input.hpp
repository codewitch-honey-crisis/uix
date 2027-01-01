#ifndef UIX_INPUT_HPP
#define UIX_INPUT_HPP
/// @file uix_input.hpp
/// Input devices: touch panels, mice, keyboards, joypads and encoders.
#include "uix_control.hpp"

/// @def UIX_CONTACTS
/// @brief The most fingers that a pointer_input follows at once: 1 to 32. They're about 24 bytes each.
#ifndef UIX_CONTACTS
#define UIX_CONTACTS 10
#endif
/// @def UIX_INPUT_READS
/// @brief The most times that an input is read in one update(), for one that says it has more.
#ifndef UIX_INPUT_READS
#define UIX_INPUT_READS 16
#endif

namespace uix {
class display_base;

/// @brief An input device. Derive from it for a kind that uix doesn't have.
class input {
    friend class display_base;
    input* m_next;
    display_base* m_display;

   protected:
    /// @brief One that isn't on a display.
    input() : m_next(nullptr), m_display(nullptr) {}
    /// @brief The display it's on.
    /// @return the display, or null
    display_base* display() const { return m_display; }
    /// @brief Reads the device and sends events. Each display_base::update() begins with this. It must not wait.
    /// @param now the display's clock, in milliseconds
    virtual void on_update(uint32_t now) = 0;
    /// @brief Forgets a control that's going away, or that can't be used any more, and anything in it.
    /// @param target the control
    virtual void on_forget(control_base& target) { (void)target; }
    /// @brief Whether something's touching.
    /// @return true if it is
    virtual bool on_active() const { return false; }
    /// @brief Called when it's being taken off its display. A derived destructor has to take it off itself,
    /// for this to be called: if (display() != nullptr) display()->remove(*this);
    virtual void on_remove() {}

   public:
    /// @brief Not copyable.
    input(const input&) = delete;
    /// @brief Not copyable.
    /// @return *this
    input& operator=(const input&) = delete;
    /// @brief Takes it off its display.
    virtual ~input();
};

/// @brief What a pointer_input's callback fills in: everything that's touching, now.
struct pointer_data final {
    /// @brief Something that's touching.
    struct point {
        /// @brief Where, in the display's coordinates. It can be off the edge.
        spoint16 location;
        /// @brief Which one it is: the touch controller's number for it, or -1 if it has none.
        int16_t id;
    };
    /// @brief The points.
    point points[UIX_CONTACTS];
    /// @brief How many there are.
    uint8_t count;
    /// @brief Whether there's a mouse over the display. hover() sets it.
    bool hovering;
    /// @brief Where the mouse is, if there is one.
    spoint16 hover_location;
    /// @brief Set it when there's another report waiting, to be asked again at once. So a quick tap isn't
    /// lost in a slow frame, with a controller or a driver that queues them.
    bool more;
    /// @brief Adds something that's touching. Past UIX_CONTACTS they're ignored.
    /// @param x where, across
    /// @param y where, down
    /// @param id the controller's number for it, or -1 if it has none. Then it's taken to be whichever was nearest
    void add(int x, int y, int id = -1) {
        if (count < UIX_CONTACTS) points[count++] = point{spoint16(int16_t(x), int16_t(y)), int16_t(id)};
    }
    /// @brief Says where a mouse is, whether a button's down or not. What it's over gets an enter, and a leave when it goes, and is
    /// drawn as hovered. While a button's down, call add() as well. A touch panel has no use for this.
    /// @param x where, across
    /// @param y where, down
    void hover(int x, int y) {
        hovering = true;
        hover_location = spoint16(int16_t(x), int16_t(y));
    }
    /// @brief The first point.
    /// @return a pointer to it
    const point* begin() const { return points; }
    /// @brief Past the last point.
    /// @return a pointer past it
    const point* end() const { return points + count; }
    /// @brief The number of points.
    /// @return the same as count
    size_t size() const { return count; }
    /// @brief Whether nothing's touching.
    /// @return true if nothing is
    bool empty() const { return count == 0; }
};

/// @brief A touch panel, or a mouse.
///
///     static uix::pointer_input touch([](uix::pointer_data& data, void*) {
///         uint16_t x, y;
///         if (read_touch(&x, &y)) data.add(x, y);
///     });
///     disp.add(touch);
///
/// or, for a mouse:
///
///     static uix::pointer_input mouse([](uix::pointer_data& data, void*) {
///         data.hover(mouse_x, mouse_y);
///         if (left_button) data.add(mouse_x, mouse_y);
///     });
///
/// A contact belongs to the control that it came down on until it's lifted, wherever it goes, and each
/// is on its own: two fingers can hold two buttons, or be on the same control.
class pointer_input final : public input {
   public:
    /// @brief Says what's touching. It must not wait.
    /// @param data what to fill in. It's empty
    /// @param state what was given with the callback
    typedef void (*on_read_callback_type)(pointer_data& data, void* state);
    /// @brief The most contacts.
    static constexpr size_t capacity = UIX_CONTACTS;

   private:
    static_assert(UIX_CONTACTS > 0 && UIX_CONTACTS <= 32, "UIX_CONTACTS must be 1 to 32");
    struct slot {
        control_base* target;
        spoint16 location;
        uint32_t seen;
        int16_t id;
        spoint16 from;   // where it came down
        bool down;
        bool mute;       // what it's on couldn't be used
        bool taken;      // it isn't a click any more
        bool decided;    // it isn't to scroll
        bool scrolling;  // it's what target scrolls that it moves, and it sends nothing
    };
    slot m_slots[UIX_CONTACTS];
    on_read_callback_type m_on_read;
    void* m_on_read_state;
    uint16_t m_release_delay;
    uint32_t m_now;
    control_base* m_hover;
    spoint16 m_hover_location;

    void hover(control_base* target);
    void send(size_t index, event_type type);
    bool scroll(size_t index);
    void end_scroll(slot& s);
    void report(const pointer_data& data);

   protected:
    void on_update(uint32_t now) override;
    void on_forget(control_base& target) override;
    void on_remove() override;
    bool on_active() const override {
        for (const slot& s : m_slots)
            if (s.down) return true;
        return false;
    }

   public:
    /// @brief A pointer.
    /// @param callback what says what's touching
    /// @param state something for it, or null
    explicit pointer_input(on_read_callback_type callback, void* state = nullptr);
    /// @brief Takes it off its display.
    ~pointer_input() override;
    /// @brief How long something has to be gone before it's been lifted.
    /// @return the time in milliseconds
    uint16_t release_delay() const { return m_release_delay; }
    /// @brief Sets how long something has to be gone before it's been lifted: 0 to begin with. For
    /// controllers that lose sight of a finger that's still there (an FT6x36 can), 20 or 30 is enough.
    /// @param milliseconds the time
    void release_delay(uint16_t milliseconds) { m_release_delay = milliseconds; }
    /// @brief Whether there's a contact.
    /// @param contact which one, under capacity: event::contact
    /// @return true if it's down
    bool down(size_t contact) const { return contact < capacity && m_slots[contact].down; }
    /// @brief Where a contact is, or was when it was lifted.
    /// @param contact which one, under capacity
    /// @return the location, in the display's coordinates
    spoint16 location(size_t contact) const { return m_slots[contact].location; }
    /// @brief The control that a contact belongs to.
    /// @param contact which one, under capacity
    /// @return the control, or null
    control_base* target(size_t contact) const { return contact < capacity ? m_slots[contact].target : nullptr; }
    /// @brief What a mouse is over.
    /// @return the control, or null
    control_base* hovered() const { return m_hover; }
    /// @brief The number of contacts that a control has.
    /// @param target the control
    /// @return the number of contacts
    size_t count(const control_base& target) const;
    /// @brief Gives a contact to another control, as a panel does when it begins to scroll. The one that had
    /// it gets a cancel. The new one gets what comes after, with no press and no click.
    /// @param contact which one
    /// @param target the control, or null for none: then nothing hears of it any more
    void capture(size_t contact, control_base* target);
};

/// @brief What a keyboard and a joypad have in common: keys that go to the control with the focus, repeat while they're
/// held, and move the focus when nothing has a use for them. Derive from it for something else with keys.
///
/// A key_press goes to what has the focus, and to each thing that it's in, until it's handled. If it never is:
/// - tab and next go to the next control, and shift and tab, or previous, to the one before
/// - the arrows go to the nearest control in their direction
class key_source : public input {
    key_code m_key;
    uint8_t m_modifiers;
    uint32_t m_character;
    uint32_t m_next_repeat;
    uint16_t m_delay, m_interval;
    uint32_t m_now;

   protected:
    /// @brief One with nothing held, that repeats.
    key_source() : m_key(key_code::none), m_modifiers(0), m_character(0), m_next_repeat(0), m_delay(500), m_interval(80), m_now(0) {}
    /// @brief Sends a key's event.
    /// @param key the key
    /// @param character what it types, or 0
    /// @param modifiers the key_modifiers that are down
    /// @param down whether it went down, or came up
    /// @param moves whether it can move the focus, if nothing has a use for it
    /// @return true if something had a use for it, other than that
    bool send(key_code key, uint32_t character, uint8_t modifiers, bool down, bool moves = true);
    /// @brief Repeats a key that's held, if it's time to. Call it from on_update(), before anything's sent.
    /// @param now the display's clock, in milliseconds
    void repeat_keys(uint32_t now);
    /// @brief Says what time it is, when repeat_keys() isn't called.
    /// @param now the display's clock, in milliseconds
    void set_now(uint32_t now) { m_now = now; }
    void on_remove() override { m_key = key_code::none; }

   public:
    /// @brief Takes it off its display.
    ~key_source() override;
    /// @brief Sets how a key that's held repeats: after 500 milliseconds, and then each 80, to begin with.
    /// @param delay the time before the first, in milliseconds, or 0 not to: for a keyboard whose driver repeats them already
    /// @param interval the time between the others, in milliseconds
    void repeat(uint16_t delay, uint16_t interval) {
        m_delay = delay;
        m_interval = interval;
    }
};

/// @brief What a key_input's callback fills in: the keys that have gone down or come up since the last time.
struct key_data final {
    /// @brief The most changes that there's room for in one read.
    static constexpr size_t capacity = 8;
    /// @brief A key that went down or came up.
    struct change {
        /// @brief The key.
        key_code key;
        /// @brief The key_modifiers that were down with it.
        uint8_t modifiers;
        /// @brief Whether it went down.
        bool down;
        /// @brief What it types, in Unicode, or 0.
        uint32_t character;
    };
    /// @brief The changes, in the order that they happened.
    change changes[capacity];
    /// @brief How many there are.
    uint8_t count;
    /// @brief Set it when there are others waiting, to be asked again at once.
    bool more;
    /// @brief Adds a key that went down.
    /// @param key the key
    /// @param modifiers the key_modifiers that are down with it
    /// @return false if there was no room for it
    bool press(key_code key, uint8_t modifiers = modifier_none) { return add(change{key, modifiers, true, 0}); }
    /// @brief Adds a key that went down, and types something.
    /// @param character what it types, in Unicode
    /// @param modifiers the key_modifiers that are down with it
    /// @return false if there was no room for it
    bool type(uint32_t character, uint8_t modifiers = modifier_none) { return add(change{key_code::character, modifiers, true, character}); }
    /// @brief Adds a key that came up.
    /// @param key the key
    /// @param character what it types, if it's key_code::character
    /// @param modifiers the key_modifiers that are down with it
    /// @return false if there was no room for it
    bool release(key_code key, uint32_t character = 0, uint8_t modifiers = modifier_none) { return add(change{key, modifiers, false, character}); }

   private:
    bool add(const change& value) {
        if (count == capacity) return false;
        changes[count++] = value;
        return true;
    }
};

/// @brief A keyboard, or a few buttons that stand for keys.
///
///     static uix::key_input keys([](uix::key_data& data, void*) {
///         int code;
///         bool down;
///         while (next_key(&code, &down)) {
///             const uix::key_code key = code == MY_LEFT ? uix::key_code::left : code == MY_RIGHT ? uix::key_code::right : uix::key_code::enter;
///             if (down) data.press(key); else data.release(key);
///         }
///     });
///     disp.add(keys);
class key_input final : public key_source {
   public:
    /// @brief Says which keys have gone down or come up. It must not wait.
    /// @param data what to fill in. It's empty
    /// @param state what was given with the callback
    typedef void (*on_read_callback_type)(key_data& data, void* state);

   private:
    on_read_callback_type m_on_read;
    void* m_on_read_state;

   protected:
    void on_update(uint32_t now) override;

   public:
    /// @brief A keyboard.
    /// @param callback what says which keys have changed
    /// @param state something for it, or null
    explicit key_input(on_read_callback_type callback, void* state = nullptr) : m_on_read(callback), m_on_read_state(state) {}
};

/// @brief A joypad's buttons, for joypad_data. They're named for where they are on an Xbox one.
enum joypad_button : uint32_t {
    /// @brief The directional pad's left.
    pad_left = 1u << 0,
    /// @brief The directional pad's right.
    pad_right = 1u << 1,
    /// @brief The directional pad's up.
    pad_up = 1u << 2,
    /// @brief The directional pad's down.
    pad_down = 1u << 3,
    /// @brief The bottom one of the four. It's key_code::enter.
    pad_a = 1u << 4,
    /// @brief The right one. It's key_code::escape.
    pad_b = 1u << 5,
    /// @brief The left one.
    pad_x = 1u << 6,
    /// @brief The top one.
    pad_y = 1u << 7,
    /// @brief The left shoulder. It's key_code::previous.
    pad_l1 = 1u << 8,
    /// @brief The right shoulder. It's key_code::next.
    pad_r1 = 1u << 9,
    /// @brief The left trigger.
    pad_l2 = 1u << 10,
    /// @brief The right trigger.
    pad_r2 = 1u << 11,
    /// @brief The left stick, pressed.
    pad_l3 = 1u << 12,
    /// @brief The right stick, pressed.
    pad_r3 = 1u << 13,
    /// @brief Start.
    pad_start = 1u << 14,
    /// @brief Select, or back.
    pad_select = 1u << 15
};
/// @brief What a joypad_input's callback fills in: everything that's held, now.
struct joypad_data final {
    /// @brief The most axes.
    static constexpr size_t axes_capacity = 6;
    /// @brief The joypad_buttons that are down, added together.
    uint32_t buttons;
    /// @brief The sticks, from -32767 to 32767, with right and down more than 0: the left one's x and y, the right one's, and then the
    /// two triggers from 0. The ones there aren't stay at 0.
    int16_t axes[axes_capacity];
};
/// @brief A joypad. Its directional pad and left stick are the arrow keys, and its buttons are keys as well, so whatever a keyboard can
/// use, it can.
///
///     static uix::joypad_input pad([](uix::joypad_data& data, void*) {
///         if (left_button_down()) data.buttons |= uix::pad_left;
///         if (a_button_down()) data.buttons |= uix::pad_a;
///         data.axes[0] = read_stick_x();
///     });
///     disp.add(pad);
///
/// A game that wants the joypad as it is, and not keys, can ask down() and axis() from a ticker or its loop.
class joypad_input final : public key_source {
   public:
    /// @brief Says what's held. It must not wait.
    /// @param data what to fill in. Nothing's held, to begin with
    /// @param state what was given with the callback
    typedef void (*on_read_callback_type)(joypad_data& data, void* state);

   private:
    on_read_callback_type m_on_read;
    void* m_on_read_state;
    joypad_data m_data;
    uint32_t m_keys;  // the buttons, with the stick among them
    int16_t m_threshold;

   protected:
    void on_update(uint32_t now) override;
    void on_remove() override {
        key_source::on_remove();
        m_keys = 0;
    }

   public:
    /// @brief A joypad.
    /// @param callback what says what's held
    /// @param state something for it, or null
    explicit joypad_input(on_read_callback_type callback, void* state = nullptr) : m_on_read(callback), m_on_read_state(state), m_data(), m_keys(0), m_threshold(16384) {}
    /// @brief Whether a button's held.
    /// @param button the button
    /// @return true if it is
    bool down(joypad_button button) const { return (m_data.buttons & button) != 0; }
    /// @brief Where a stick or a trigger is.
    /// @param index 0 and 1 for the left stick's x and y, 2 and 3 for the right one's, and 4 and 5 for the triggers
    /// @return from -32767 to 32767
    int16_t axis(size_t index) const { return index < joypad_data::axes_capacity ? m_data.axes[index] : int16_t(0); }
    /// @brief Sets how far the left stick has to go to be an arrow key: half way, to begin with. It has to come back past three quarters
    /// of that to be let go of, so that it doesn't flicker.
    /// @param value from 1 to 32767, or 0 for it not to be one
    void stick_threshold(int16_t value) { m_threshold = value; }
};

/// @brief What an encoder_input's callback fills in.
struct encoder_data final {
    /// @brief How many clicks it's been turned since the last time: more than 0 is clockwise, and less is back.
    int16_t turned;
    /// @brief Whether it's pressed, now.
    bool pressed;
};
/// @brief A knob that turns without an end, and can be pressed: a rotary encoder, or two buttons and a third. All of an application can be
/// used with only this.
///
///     static uix::encoder_input wheel([](uix::encoder_data& data, void*) {
///         data.turned = clicks_since_last_time();
///         data.pressed = button_is_down();
///     });
///     disp.add(wheel);
///
/// - Turning it moves the focus.
/// - Pressing it presses what has the focus. If that has a value (a slider, say), it begins to edit it instead: then turning changes the
///   value, and another press leaves off. See control_base::editing().
/// - Holding it goes back. It leaves off editing, or else it's key_code::escape, which closes what's open.
///
/// What it does is keys as far as the controls are concerned. A control of your own says which of them change it in edited_by().
class encoder_input final : public key_source {
   public:
    /// @brief Says how it's been turned, and whether it's pressed. It must not wait.
    /// @param data what to fill in. Nothing's happened, to begin with
    /// @param state what was given with the callback
    typedef void (*on_read_callback_type)(encoder_data& data, void* state);

   private:
    on_read_callback_type m_on_read;
    void* m_on_read_state;
    const control_base* m_opened;  // what it began to edit when it was opened. It's only compared, and may have gone
    uint32_t m_since;
    uint16_t m_hold_delay;
    bool m_down, m_held, m_entered;

    void tap(key_code key, bool moves, bool* out_used);
    void turn(bool more);
    void press();
    void back();

   protected:
    void on_update(uint32_t now) override;
    void on_remove() override;

   public:
    /// @brief An encoder.
    /// @param callback what says what it's done
    /// @param state something for it, or null
    explicit encoder_input(on_read_callback_type callback, void* state = nullptr) : m_on_read(callback), m_on_read_state(state), m_opened(nullptr), m_since(0), m_hold_delay(600), m_down(false), m_held(false), m_entered(false) {}
    /// @brief How long it's held before that means to go back.
    /// @return the time in milliseconds, or 0 if it doesn't
    uint16_t hold_delay() const { return m_hold_delay; }
    /// @brief Sets how long it's held before that means to go back: 600 milliseconds to begin with.
    ///
    /// As there's no telling a press from that until it's let go of, a press is sent then. With 0, holding it means nothing, and
    /// a press is sent at once.
    /// @param milliseconds the time, or 0
    void hold_delay(uint16_t milliseconds) { m_hold_delay = milliseconds; }
};
}  // namespace uix
#endif
