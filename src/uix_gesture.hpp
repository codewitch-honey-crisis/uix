#ifndef UIX_GESTURE_HPP
#define UIX_GESTURE_HPP
/// @file uix_gesture.hpp
/// Gestures: taps, long presses, swipes, pinches, and ones of your own.
#include "uix_display.hpp"
#include "uix_input.hpp"
#include "uix_scroll.hpp"

/// @def UIX_SWIPE_DISTANCE
/// @brief How far a finger has to go, in pixels, to be a swipe.
#ifndef UIX_SWIPE_DISTANCE
#define UIX_SWIPE_DISTANCE 40
#endif
/// @def UIX_GESTURE_CONTACTS
/// @brief The most fingers that a gesture can have: 1 to UIX_CONTACTS. They're about 24 bytes each, in each gesture_recognizer.
#ifndef UIX_GESTURE_CONTACTS
#define UIX_GESTURE_CONTACTS 5
#endif

namespace uix {
class gesture_recognizer;

/// @brief A finger that's down on a gesture_recognizer's control.
struct gesture_contact final {
    /// @brief What it's from.
    pointer_input* pointer;
    /// @brief Which of the pointer's contacts it is: event::contact.
    uint8_t index;
    /// @brief Whether it's ever gone UIX_SCROLL_DISTANCE from where it came down, or something's scrolled by it.
    bool moved;
    /// @brief Where it came down, in the display's coordinates.
    spoint16 from;
    /// @brief Where it is now, in the display's coordinates.
    spoint16 location;
    /// @brief When it came down, by the display's clock, in milliseconds.
    uint32_t time;
    /// @brief How far it is from where it came down.
    /// @return the distance across and down
    spoint16 movement() const { return spoint16(int16_t(location.x - from.x), int16_t(location.y - from.y)); }
};

/// @brief A kind of gesture. Derive from gesture_of to make one, and add it to a gesture_recognizer.
///
/// **Each thing that happens is offered to the gestures in turn**, the last that was added first. When one returns true, it's been handled,
/// and those after it get an on_reset() in its place. So on_reset() is where to forget whatever was half done.
///
/// **One that's sure of itself can claim()** the fingers. Nothing scrolls or clicks by them after that, and only that gesture hears of them, until
/// they've all been lifted.
class gesture {
    friend class gesture_recognizer;
    gesture* m_next;
    gesture_recognizer* m_recognizer;
    spoint16 m_location;
    uint32_t m_time;

   protected:
    /// @brief One that isn't in a recognizer.
    gesture() : m_next(nullptr), m_recognizer(nullptr), m_location(0, 0), m_time(0) {}
    /// @brief A finger came down. It's in contacts() already, as the last.
    /// @param c the finger
    /// @return true if it's been handled
    virtual bool on_press(const gesture_contact& c) { return (void)c, false; }
    /// @brief A finger moved. There's none of these for one that something's scrolling by, unless it's been claimed.
    /// @param c the finger
    /// @param now the display's clock, in milliseconds
    /// @return true if it's been handled
    virtual bool on_move(const gesture_contact& c, uint32_t now) { return (void)c, (void)now, false; }
    /// @brief A finger was lifted. It's still in contacts(), until after this.
    /// @param c the finger
    /// @param now the display's clock, in milliseconds
    /// @return true if it's been handled
    virtual bool on_release(const gesture_contact& c, uint32_t now) { return (void)c, (void)now, false; }
    /// @brief The control was clicked. It's after the last on_release(), and there isn't one if anything scrolled, or the fingers were claimed.
    /// @param location where, in the display's coordinates
    /// @param now the display's clock, in milliseconds
    /// @return true if it's been handled
    virtual bool on_click(spoint16 location, uint32_t now) { return (void)location, (void)now, false; }
    /// @brief A finger was taken away: something's begun to scroll by it, or the control was hidden, say. If it's scrolling, it's still in contacts(),
    /// and it can still be claimed.
    /// @param c the finger
    /// @param now the display's clock, in milliseconds
    /// @return true if it's been handled
    virtual bool on_cancel(const gesture_contact& c, uint32_t now) { return (void)c, (void)now, false; }
    /// @brief Whether it needs on_time().
    /// @return true to be called before each frame. The display's never idle while it is, so only say so when there's something to wait for
    virtual bool wants_time() const { return false; }
    /// @brief Some time's gone by.
    /// @param now the display's clock, in milliseconds
    /// @return true if it's been handled
    virtual bool on_time(uint32_t now) { return (void)now, false; }
    /// @brief Forgets anything that was half done, as what's happening is something else's.
    virtual void on_reset() {}

    /// @brief How many fingers are down.
    /// @return the number of fingers, UIX_GESTURE_CONTACTS at the most
    size_t contacts() const;
    /// @brief One of the fingers.
    /// @param index which, under contacts(). They're in the order that they came down
    /// @return the finger
    const gesture_contact& contact(size_t index) const;
    /// @brief Takes all of the fingers, until they've been lifted.
    /// @return false if there are none to take
    bool claim();
    /// @brief Whether this has the fingers.
    /// @return true if it does
    bool claimed() const;
    /// @brief Sets where and when it is, for location() and time().
    /// @param location where, in the display's coordinates
    /// @param now when
    void at(spoint16 location, uint32_t now);

   public:
    /// @brief Not copyable.
    gesture(const gesture&) = delete;
    /// @brief Not copyable.
    /// @return *this
    gesture& operator=(const gesture&) = delete;
    /// @brief Takes it out of its recognizer.
    virtual ~gesture();
    /// @brief The recognizer that it's in.
    /// @return the recognizer, or null
    gesture_recognizer* recognizer() const { return m_recognizer; }
    /// @brief Where it was done.
    /// @return the place, in the control's coordinates
    spoint16 location() const { return m_location; }
    /// @brief When it was done.
    /// @return the time by the display's clock, in milliseconds
    uint32_t time() const { return m_time; }
};

/// @brief What to derive a gesture from, for it to have a callback of its own type:
///
///     // Two fingers that come down and go up again without moving
///     class two_finger_tap : public uix::gesture_of<two_finger_tap> {
///         bool m_ready = false;
///
///        protected:
///         bool on_press(const uix::gesture_contact&) override { return m_ready = contacts() == 2, false; }
///         bool on_move(const uix::gesture_contact& c, uint32_t) override { return m_ready = m_ready && !c.moved, false; }
///         void on_reset() override { m_ready = false; }
///         bool on_release(const uix::gesture_contact& c, uint32_t now) override {
///             if (!m_ready) return false;
///             m_ready = false;
///             at(c.location, now);
///             return send();
///         }
///     };
///
///     static two_finger_tap undo;
///     undo.on_gesture_callback([](const two_finger_tap& g, void*) { return undo_at(g.location()); });
///     gestures.add(undo);
///
/// @tparam Derived the class that's derived from it
template <typename Derived>
class gesture_of : public gesture {
   public:
    /// @brief Hears of the gesture.
    /// @param g the gesture, which has what there is to know about it
    /// @param state what was given with the callback
    /// @return true if it's been handled
    typedef bool (*on_gesture_callback_type)(const Derived& g, void* state);

   private:
    on_gesture_callback_type m_on_gesture;
    void* m_on_gesture_state;

   protected:
    /// @brief One with no callback.
    gesture_of() : m_on_gesture(nullptr), m_on_gesture_state(nullptr) {}
    /// @brief Calls the callback.
    /// @return what it returned, or false if there isn't one
    bool send() { return m_on_gesture != nullptr && m_on_gesture(static_cast<const Derived&>(*this), m_on_gesture_state); }

   public:
    /// @brief Sets what hears of it.
    /// @param callback the callback, or null
    /// @param state something for it, or null
    void on_gesture_callback(on_gesture_callback_type callback, void* state = nullptr) {
        m_on_gesture = callback;
        m_on_gesture_state = state;
    }
};

/// @brief Gives a control gestures. It has to have every event that the control gets.
///
/// In a control, that's from on_event():
///
///     bool on_event(const uix::event& e) override { return m_gestures.process(e); }
///
/// and for a control that you haven't written, from its handler:
///
///     static uix::gesture_recognizer gestures(picture);
///     static uix::tap_gesture tap;
///     tap.on_gesture_callback([](const uix::tap_gesture& g, void*) {
///         if (g.taps() != 2) return false;
///         next_picture();
///         return true;
///     });
///     gestures.add(tap);
///     picture.on_event_callback([](const uix::event& e, uix::control_base&, void*) { return gestures.process(e); });
///
/// It works along with scrolling: one finger scrolls as it always does, until a gesture claims it.
class gesture_recognizer final : private ticker {
    friend class gesture;
    static_assert(UIX_GESTURE_CONTACTS > 0 && UIX_GESTURE_CONTACTS <= UIX_CONTACTS, "UIX_GESTURE_CONTACTS must be 1 to UIX_CONTACTS");
    control_base& m_control;
    gesture* m_first;
    gesture* m_claimer;
    gesture_contact m_contacts[UIX_GESTURE_CONTACTS];
    uint8_t m_count;
    bool m_busy;  // the cancels that taking a finger sends aren't for this

    static bool inside(const control_base* c, const control_base* of) {
        for (; c != nullptr; c = c->parent())
            if (c == of) return true;
        return false;
    }
    // (a finger that's scrolling sends nothing, not even when it's lifted, so it has to be asked after)
    bool alive(const gesture_contact& c) const {
        if (!c.pointer->down(c.index)) return false;
        const control_base* const on = c.pointer->target(c.index);
        return on != nullptr && (inside(on, &m_control) || inside(&m_control, on));
    }
    void erase(size_t index) {
        for (--m_count; index < m_count; ++index) m_contacts[index] = m_contacts[index + 1];
        if (m_count == 0) m_claimer = nullptr;
    }
    // Forgets the ones that have gone, and finds out where the rest are
    void prune() {
        for (size_t i = m_count; i-- > 0;) {
            if (!alive(m_contacts[i])) erase(i);
            else m_contacts[i].location = m_contacts[i].pointer->location(m_contacts[i].index);
        }
    }
    int find(const event& e) const {
        for (int i = 0; i < int(m_count); ++i)
            if (m_contacts[i].pointer == e.pointer && m_contacts[i].index == e.contact) return i;
        return -1;
    }
    template <typename Offer>
    bool offer(const Offer& to) {
        bool handled = false;
        for (gesture *g = m_first, *next; g != nullptr; g = next) {
            next = g->m_next;
            if (m_claimer != nullptr && g != m_claimer) continue;
            if (handled) g->on_reset();
            else handled = to(*g);
        }
        return handled || m_claimer != nullptr;
    }
    bool claim(gesture& by) {
        prune();
        if (m_count == 0 || (m_claimer != nullptr && m_claimer != &by)) return false;
        m_busy = true;
        for (size_t i = 0; i < m_count; ++i) {
            // (from nothing, so that it isn't scrolling or a click any more, whatever had it)
            m_contacts[i].pointer->capture(m_contacts[i].index, nullptr);
            m_contacts[i].pointer->capture(m_contacts[i].index, &m_control);
        }
        m_busy = false;
        if (m_claimer == &by) return true;
        m_claimer = &by;
        for (gesture* g = m_first; g != nullptr; g = g->m_next)
            if (g != &by) g->on_reset();
        return true;
    }
    bool timed() const {
        for (const gesture* g = m_first; g != nullptr; g = g->m_next)
            if (g->wants_time()) return true;
        return false;
    }
    bool handle(const event& e) {
        if (e.type == event_type::click) return offer([&e](gesture& g) { return g.on_click(e.location, e.time); });
        int i = find(e);
        if (e.type == event_type::press) {
            if (i >= 0) erase(size_t(i));
            prune();
            if (m_count != 0 && m_contacts[0].pointer != e.pointer) m_count = 0, m_claimer = nullptr;
            if (m_count == UIX_GESTURE_CONTACTS) return m_claimer != nullptr;
            const gesture_contact& c = m_contacts[m_count++] = gesture_contact{e.pointer, e.contact, false, e.location, e.location, e.time};
            const bool handled = offer([&c](gesture& g) { return g.on_press(c); });
            // (whatever had the others has this one too)
            if (m_claimer != nullptr) (void)claim(*m_claimer);
            return handled;
        }
        if (i < 0) return false;
        gesture_contact& c = m_contacts[i];
        c.location = e.location;
        if (e.type == event_type::move) {
            const int x = c.movement().x, y = c.movement().y;
            if (x * x + y * y >= UIX_SCROLL_DISTANCE * UIX_SCROLL_DISTANCE) c.moved = true;
            return offer([&](gesture& g) { return g.on_move(c, e.time); });
        }
        const bool canceled = e.type == event_type::cancel;
        if (!canceled && e.type != event_type::release) return false;
        if (canceled) c.moved = true;
        const gesture_contact was = c;  // (a callback can do anything, and this can be gone after it)
        const bool taken = m_claimer != nullptr;
        const bool handled = offer([&](gesture& g) { return canceled ? g.on_cancel(was, e.time) : g.on_release(was, e.time); });
        // (one that's canceled may only be scrolling now, and then it can still be claimed)
        i = find(e);
        if (i >= 0 && (!canceled || taken)) erase(size_t(i));
        return handled;
    }

   protected:
    bool on_tick(uint32_t now) override {
        prune();
        (void)offer([now](gesture& g) { return g.wants_time() && g.on_time(now); });
        return timed();
    }

   public:
    /// @brief One for a control, with no gestures. It has to be given the control's events: see process().
    /// @param control the control (it must outlive this, or have this as a member)
    explicit gesture_recognizer(control_base& control) : m_control(control), m_first(nullptr), m_claimer(nullptr), m_contacts(), m_count(0), m_busy(false) {}
    /// @brief Takes the gestures out of it.
    ~gesture_recognizer() override {
        while (m_first != nullptr) remove(*m_first);
    }
    /// @brief The control that it's for.
    /// @return the control
    control_base& control() const { return m_control; }
    /// @brief Adds a gesture, ahead of the ones that are in it. It's taken out of any other recognizer. Don't do this from a gesture's callback.
    /// @param value the gesture. It isn't copied, and takes itself out when it's destroyed
    void add(gesture& value) {
        if (value.m_recognizer != nullptr) value.m_recognizer->remove(value);
        value.m_recognizer = this;
        value.m_next = m_first;
        m_first = &value;
    }
    /// @brief Takes a gesture out. It does nothing if it isn't in this one. Don't do this from a gesture's callback.
    /// @param value the gesture
    void remove(gesture& value) {
        for (gesture** g = &m_first; *g != nullptr; g = &(*g)->m_next) {
            if (*g != &value) continue;
            *g = value.m_next;
            value.m_next = nullptr;
            value.m_recognizer = nullptr;
            if (m_claimer == &value) m_claimer = nullptr;
            return;
        }
    }
    /// @brief Takes one of the control's events, or of something in it.
    /// @param e the event
    /// @return true if it was some of a gesture that's been handled, for on_event() or a handler to return
    bool process(const event& e) {
        if (e.pointer == nullptr || m_busy) return false;
        const bool handled = handle(e);
        display_base* const d = m_control.display();
        if (d != nullptr && !this->ticking() && timed()) d->start(*this);
        return handled;
    }
};

inline gesture::~gesture() {
    if (m_recognizer != nullptr) m_recognizer->remove(*this);
}
inline size_t gesture::contacts() const { return m_recognizer != nullptr ? m_recognizer->m_count : 0; }
inline const gesture_contact& gesture::contact(size_t index) const { return m_recognizer->m_contacts[index]; }
inline bool gesture::claim() { return m_recognizer != nullptr && m_recognizer->claim(*this); }
inline bool gesture::claimed() const { return m_recognizer != nullptr && m_recognizer->m_claimer == this; }
inline void gesture::at(spoint16 location, uint32_t now) {
    m_location = m_recognizer != nullptr ? m_recognizer->m_control.to_local(location) : location;
    m_time = now;
}

namespace helpers {
// how far apart two points are
inline int gesture_distance(spoint16 a, spoint16 b) {
    const int64_t x = int64_t(a.x) - b.x, y = int64_t(a.y) - b.y;
    const uint64_t v = uint64_t(x * x + y * y);
    uint64_t root = 0;
    for (uint64_t bit = 1u << 16; bit != 0; bit >>= 1)
        if ((root + bit) * (root + bit) <= v) root += bit;
    return int(root);
}
}  // namespace helpers

/// @brief One finger that comes down and goes up again in the same place: a tap, a double tap, or more.
///
/// It's sent for each tap, at once, with taps() going up while they're soon after each other. So there's a 1 before each 2.
class tap_gesture final : public gesture_of<tap_gesture> {
    spoint16 m_last;
    uint32_t m_last_time;
    uint16_t m_interval;
    uint8_t m_taps;
    bool m_still;

   protected:
    bool on_press(const gesture_contact&) override { return m_still = contacts() == 1, false; }
    bool on_move(const gesture_contact& c, uint32_t) override { return m_still = m_still && !c.moved, false; }
    bool on_cancel(const gesture_contact&, uint32_t) override { return m_still = false; }
    void on_reset() override {
        m_still = false;
        m_taps = 0;
    }
    bool on_click(spoint16 location, uint32_t now) override {
        if (!m_still) return m_taps = 0, false;
        m_still = false;
        const bool again = m_taps != 0 && m_taps != 255 && now - m_last_time <= m_interval && helpers::gesture_distance(location, m_last) <= UIX_SCROLL_DISTANCE * 3;
        m_taps = uint8_t(again ? m_taps + 1 : 1);
        m_last = location;
        m_last_time = now;
        this->at(location, now);
        return send();
    }

   public:
    /// @brief One with an interval() of 300 milliseconds.
    tap_gesture() : m_last(0, 0), m_last_time(0), m_interval(300), m_taps(0), m_still(false) {}
    /// @brief How many taps there have been, one soon after another.
    /// @return the number of taps: 2 for a double tap
    unsigned taps() const { return m_taps; }
    /// @brief The longest that there can be between taps for them to be counted together.
    /// @return the time in milliseconds
    uint16_t interval() const { return m_interval; }
    /// @brief Sets the longest that there can be between taps for them to be counted together: 300 to begin with.
    /// @param milliseconds the time
    void interval(uint16_t milliseconds) { m_interval = milliseconds; }
};

/// @brief One finger that's held still. If it's handled, there's no click after it.
class long_press_gesture final : public gesture_of<long_press_gesture> {
    uint16_t m_delay;
    bool m_waiting;

   protected:
    bool on_press(const gesture_contact&) override { return m_waiting = contacts() == 1, false; }
    bool on_move(const gesture_contact& c, uint32_t) override { return m_waiting = m_waiting && !c.moved, false; }
    bool on_release(const gesture_contact&, uint32_t) override { return m_waiting = false; }
    bool on_cancel(const gesture_contact&, uint32_t) override { return m_waiting = false; }
    void on_reset() override { m_waiting = false; }
    bool wants_time() const override { return m_waiting; }
    bool on_time(uint32_t now) override {
        if (contacts() != 1) return m_waiting = false;
        const gesture_contact c = contact(0);
        if (int32_t(now - c.time) < int32_t(m_delay)) return false;
        m_waiting = false;
        this->at(c.location, now);
        if (!send()) return false;
        (void)claim();  // (unless the callback hid the control)
        return true;
    }

   public:
    /// @brief One with a delay.
    /// @param milliseconds how long the finger has to be held
    explicit long_press_gesture(uint16_t milliseconds = 500) : m_delay(milliseconds), m_waiting(false) {}
    /// @brief How long the finger has to be held.
    /// @return the time in milliseconds
    uint16_t delay() const { return m_delay; }
    /// @brief Sets how long the finger has to be held.
    /// @param milliseconds the time
    void delay(uint16_t milliseconds) { m_delay = milliseconds; }
};

/// @brief One finger that goes some way quickly, and is lifted. There isn't one if something scrolled by it.
class swipe_gesture final : public gesture_of<swipe_gesture> {
    spoint16 m_movement;
    bool m_alone;

   protected:
    bool on_press(const gesture_contact&) override { return m_alone = contacts() == 1, false; }
    bool on_cancel(const gesture_contact&, uint32_t) override { return m_alone = false; }
    void on_reset() override { m_alone = false; }
    bool on_release(const gesture_contact& c, uint32_t now) override {
        if (!m_alone) return false;
        m_alone = false;
        if (now - c.time > 500 || helpers::gesture_distance(c.from, c.location) < UIX_SWIPE_DISTANCE) return false;
        m_movement = c.movement();
        this->at(c.location, now);
        return send();
    }

   public:
    /// @brief One that hasn't happened.
    swipe_gesture() : m_movement(0, 0), m_alone(false) {}
    /// @brief How far the finger went. Which of the two is further says which way it was.
    /// @return the distance across and down, in pixels
    spoint16 movement() const { return m_movement; }
};

/// @brief How far along a gesture is, for one that goes on for a while.
enum struct gesture_phase : uint8_t {
    /// @brief It's begun.
    began,
    /// @brief It's moved.
    changed,
    /// @brief It's done.
    ended,
    /// @brief It was taken away: the control was hidden, say.
    canceled
};
/// @brief Two fingers that move apart, together, or both the same way. location() is half way between them.
class pinch_gesture final : public gesture_of<pinch_gesture> {
    gesture_phase m_phase;
    bool m_active;
    spoint16 m_from, m_movement;
    int m_apart;
    fixed24_8 m_scale;

    bool update(gesture_phase phase, uint32_t now) {
        // (the first two, if there are more)
        const spoint16 a = contact(0).location, b = contact(1).location, middle(int16_t((int(a.x) + b.x) / 2), int16_t((int(a.y) + b.y) / 2));
        int apart = helpers::gesture_distance(a, b);
        if (phase == gesture_phase::began) {
            m_from = middle;
            m_apart = apart = apart < 16 ? 16 : apart;  // (or a little jitter would be a lot of zoom)
        }
        m_phase = phase;
        m_active = phase == gesture_phase::began || phase == gesture_phase::changed;
        m_movement = spoint16(int16_t(middle.x - m_from.x), int16_t(middle.y - m_from.y));
        m_scale = fixed24_8::from_raw(int32_t(int64_t(apart) * 256 / m_apart));
        this->at(middle, now);
        (void)send();
        return true;
    }
    bool first_two(const gesture_contact& c) const { return c.index == contact(0).index || c.index == contact(1).index; }

   protected:
    bool on_press(const gesture_contact& c) override {
        if (m_active) return true;
        return contacts() == 2 && claim() && update(gesture_phase::began, c.time);
    }
    bool on_move(const gesture_contact& c, uint32_t now) override { return m_active && first_two(c) && update(gesture_phase::changed, now); }
    bool on_release(const gesture_contact& c, uint32_t now) override { return m_active && first_two(c) && update(gesture_phase::ended, now); }
    bool on_cancel(const gesture_contact&, uint32_t now) override { return m_active && update(gesture_phase::canceled, now); }
    void on_reset() override { m_active = false; }

   public:
    /// @brief One that hasn't happened.
    pinch_gesture() : m_phase(gesture_phase::ended), m_active(false), m_from(0, 0), m_movement(0, 0), m_apart(16), m_scale(1) {}
    /// @brief How far along it is.
    /// @return the phase
    gesture_phase phase() const { return m_phase; }
    /// @brief How far the place between the fingers has gone since it began.
    /// @return the distance across and down, in pixels
    spoint16 movement() const { return m_movement; }
    /// @brief How much further apart the fingers are than when it began.
    /// @return 2 for twice as far, and a half for half as far
    fixed24_8 scale() const { return m_scale; }
};
}  // namespace uix
#endif
