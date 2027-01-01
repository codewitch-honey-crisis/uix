#ifndef UIX_SCROLL_HPP
#define UIX_SCROLL_HPP
/// @file uix_scroll.hpp
/// Scrolling, by touch.
#include "uix_control.hpp"

/// @def UIX_SCROLL_DISTANCE
/// @brief How far a finger moves, in pixels, before it's scrolling rather than pressing.
#ifndef UIX_SCROLL_DISTANCE
#define UIX_SCROLL_DISTANCE 10
#endif

namespace uix {
/// @brief Something that changes with time. A display calls it before each frame, until it says that it's done.
class ticker {
    friend class display_base;
    ticker* m_next;
    display_base* m_display;

   protected:
    /// @brief One that isn't going.
    ticker() : m_next(nullptr), m_display(nullptr) {}
    /// @brief Moves it along. It's never called in the middle of a frame, so all of a frame is of one moment.
    /// @param now the display's clock, in milliseconds
    /// @return true to be called again, or false if it's done
    virtual bool on_tick(uint32_t now) = 0;

   public:
    /// @brief Not copyable.
    ticker(const ticker&) = delete;
    /// @brief Not copyable.
    /// @return *this
    ticker& operator=(const ticker&) = delete;
    /// @brief Stops it.
    virtual ~ticker();
    /// @brief Whether it's going.
    /// @return true if it is
    bool ticking() const { return m_display != nullptr; }
};

namespace helpers {
// What blinks: a caret, or a console's text. It goes from when its control's painted, for as long as it's wanted and the control
// can be seen, so that nothing's ticking when there's nothing to blink
class blinker final : public ticker {
   public:
    typedef void (*on_change_type)(control_base& control);

   private:
    control_base& m_control;
    on_change_type m_on_change;
    uint32_t m_from;
    bool m_wanted, m_on;

   protected:
    bool on_tick(uint32_t now) override;

   public:
    static constexpr uint32_t period = 530;
    blinker(control_base& control, on_change_type on_change) : m_control(control), m_on_change(on_change), m_from(0), m_wanted(false), m_on(true) {}
    void want(bool value) { m_wanted = value; }
    // call it when it's painted
    void go();
    // on again, from now
    void restart();
    bool on() const { return m_on; }
};
}  // namespace helpers

/// @brief What scrolls: something bigger than the control that it's seen through. scroll_panel and list are.
///
/// It follows the finger, goes on when it's let go of, slowing by a tenth every 33 milliseconds, and pulls past
/// its ends and springs back. (That's what LVGL's does, but by the clock, so that a slow display doesn't scroll slowly.)
/// A finger on something in it presses that. Once it's gone UIX_SCROLL_DISTANCE, it's scrolling, and what it
/// was on gets a cancel. A slider or a knob keeps the finger, if it's going the slider's way.
class scroll_area : private ticker {
    friend class pointer_input;
    // (none of it's floating point. Places have 8 bits after the point, and a list can be longer than 32 bits of that)
    int64_t m_x, m_y;            // where it is
    int32_t m_vx, m_vy;          // how fast it's going, in pixels a millisecond, with 16 bits after the point
    int64_t m_from_x, m_from_y;  // where it was when the finger took hold, without the pull past the ends
    int64_t m_goal_x, m_goal_y;
    spoint16 m_grabbed, m_finger;
    uint32_t m_time, m_moved, m_shown;
    int32_t m_snap_x, m_snap_y;  // what it comes to rest on multiples of, or 0
    bool m_dragging, m_seeking, m_bar;
    bool m_flung_x, m_flung_y;   // it's going a long way to where it'll rest, so it slows as it would without that
    bool m_across, m_down;       // which ways it can go

    void begin(uint32_t now);
    void limits(int64_t* out_x, int64_t* out_y);
    bool on_tick(uint32_t now) override;
    // for pointer_input
    bool wants(bool across, int moved, bool room);
    bool moving() const { return ticking() && !m_dragging && (m_seeking || int64_t(m_vx) * m_vx + int64_t(m_vy) * m_vy > int64_t(6554) * 6554); }
    void grab(spoint16 at, uint32_t now, bool across, bool down);
    void drag(spoint16 at, uint32_t now);
    void let_go(uint32_t now, uint32_t seen);
    bool m_drag_across, m_drag_down;

   protected:
    /// @brief One that's at its top left.
    scroll_area();
    /// @brief The control that it's seen through.
    /// @return the control
    virtual control_base& scrolled_control() = 0;
    /// @brief How big what scrolls is.
    /// @param out_width receives the width in pixels
    /// @param out_height receives the height in pixels
    virtual void content_dimensions(int32_t* out_width, int32_t* out_height) = 0;
    /// @brief Called when it's moved, or the bars have come or gone, to mark what looks different.
    virtual void on_scroll() = 0;
    /// @brief Asks where it's to come to rest, when it's let go of. Without an override it's as snap() says.
    /// @param x where it would come to rest by itself, as the pixels off its left. Change it to where it's to be
    /// @param y the same, as the pixels off its top
    /// @return false for it to go on by itself, and stop wherever it does
    virtual bool settle(int32_t* x, int32_t* y);
    /// @brief Called when it's been let go of, and is on its way to where settle() said.
    virtual void on_settle() {}
    /// @brief Keeps it inside its ends, when either size has changed.
    void content_changed();
    /// @brief Scrolls for page up, page down, home and end.
    /// @param e a key_press
    /// @return false if it's another key, or there's nowhere to go
    bool scroll_key(const event& e);
    /// @brief Where a bar goes, if there's one to draw now.
    /// @param across whether it's the one at the bottom
    /// @param out_bar receives where it is, in the control's coordinates
    /// @return false if there isn't one
    bool bar(bool across, srect16* out_bar);
    /// @brief Draws the bars, if they're showing.
    /// @param destination the control
    /// @param context the part to paint
    /// @param color the theme's foreground
    template <typename SurfaceType>
    void paint_bars(SurfaceType& destination, const paint_context& context, uix_pixel color) {
        srect16 r;
        for (int i = 0; i < 2; ++i)
            if (bar(i != 0, &r)) helpers::box(destination, r, color.template channel<channel_name::A>(120), color, 0, 255, context.scratch(), context.clip);
    }

   public:
    /// @brief How far it's scrolled across.
    /// @return the pixels that are off its left. It's less than 0, or too many, while it's pulled past an end
    int32_t scroll_x() const { return int32_t((m_x + 128) >> 8); }
    /// @brief How far it's scrolled down.
    /// @return the pixels that are off its top
    int32_t scroll_y() const { return int32_t((m_y + 128) >> 8); }
    /// @brief The most that it can scroll: how much bigger what's in it is than the control. It isn't the size of either.
    /// @return the pixels, across and down. Either's 0 if it can't scroll that way
    ssize32 scroll_dimensions();
    /// @brief Scrolls to somewhere.
    /// @param x the pixels to have off its left. Past an end is that end
    /// @param y the pixels to have off its top
    /// @param smooth whether to go there gradually. (It has to be on a display for that)
    void scroll_to(int32_t x, int32_t y, bool smooth = true);
    /// @brief Scrolls just far enough for something to show, and not at all if it does. Moving the focus does this.
    /// @param area where it is, in the coordinates of what scrolls: a control's bounds(), for one in a scroll_panel
    /// @param smooth whether to go there gradually
    void scroll_to(const srect16& area, bool smooth = true);
    /// @brief Has it come to rest only at certain places when it's let go of: each card of a row of them, or each row of a list.
    /// @param across how far apart they are across, in pixels, or 0 for anywhere, as it is to begin with
    /// @param down how far apart they are down, in pixels, or 0 for anywhere
    void snap(int32_t across, int32_t down) {
        m_snap_x = across < 0 ? 0 : across;
        m_snap_y = down < 0 ? 0 : down;
    }
    /// @brief Whether it's being scrolled, or is still going.
    /// @return true if it is
    bool scrolling() const { return m_dragging || moving(); }
    /// @brief Sets which ways it scrolls, when there's something to scroll to. It's both to begin with.
    /// @param across whether it goes across
    /// @param down whether it goes up and down
    void scroll_ways(bool across, bool down) {
        m_across = across;
        m_down = down;
    }
};

/// @brief A panel that scrolls, when what's in it is bigger than it is. What's in it has coordinates that begin at its
/// top left when it isn't scrolled.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class scroll_panel : public panel<SurfaceType>, public scroll_area {
    int16_t m_margin;

   protected:
    scroll_area* scrolled_area() override { return this; }
    control_base& scrolled_control() override { return *this; }
    void content_dimensions(int32_t* out_width, int32_t* out_height) override {
        int32_t w = 0, h = 0;
        for (const auto& c : this->controls()) {
            if (!c.visible()) continue;
            if (c.bounds().x2 >= w) w = int32_t(c.bounds().x2) + 1;
            if (c.bounds().y2 >= h) h = int32_t(c.bounds().y2) + 1;
        }
        *out_width = w + m_margin;
        *out_height = h + m_margin;
    }
    void on_scroll() override {
        this->offset(spoint16(int16_t(scroll_x()), int16_t(scroll_y())));
        this->invalidate();
    }
    void on_resize() override { content_changed(); }
    bool on_event(const event& e) override { return e.type == event_type::key_press && this->scroll_key(e); }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        panel<SurfaceType>::on_paint(destination, context);
        paint_bars(destination, context, this->style().foreground.color());
    }

   public:
    /// @brief An empty one.
    scroll_panel() : m_margin(0) {}
    /// @brief The space after the last of what's in it.
    /// @return the space in pixels
    int16_t margin() const { return m_margin; }
    /// @brief Sets the space after the last of what's in it, at the right and the bottom.
    /// @param value the space in pixels
    void margin(int16_t value) {
        m_margin = value;
        content_changed();
    }
};
}  // namespace uix
#endif
