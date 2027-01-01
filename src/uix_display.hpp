#ifndef UIX_DISPLAY_HPP
#define UIX_DISPLAY_HPP
/// @file uix_display.hpp
/// The display: what's drawn, in which buffer, and when it's sent.
#include "uix_control.hpp"
#include "uix_dirty_rects.hpp"
#include "uix_input.hpp"
#include "uix_scroll.hpp"

namespace uix {
/// @brief What a display's buffers are.
enum struct update_mode : uint8_t {
    /// @brief Small buffers that hold a part of the display at a time. SPI, I2C and I8080
    /// panels, which have their own memory for the whole picture.
    partial,
    /// @brief Whole frames. RGB and MIPI panels, which show the buffers themselves, and
    /// e-paper.
    direct
};
/// @brief What an update left behind it.
enum struct update_state : uint8_t {
    /// @brief There's nothing to do, until something's invalidated.
    idle,
    /// @brief There's more to do: call update() again.
    busy,
    /// @brief There's more to do, once the panel is done with a buffer.
    waiting
};
/// @brief What a flush callback has to send.
struct flush_info final {
    /// @brief The area to send: what changed since the last flush.
    rect16 bounds;
    /// @brief The area of the buffer that was drawn in. In direct mode with 2 or 3 buffers it
    /// can be bigger than bounds, as a buffer has to catch up with frames that it missed. A
    /// driver that writes back the CPU's cache has to do all of this.
    rect16 drawn;
    /// @brief The pixels. In partial mode, the ones in bounds and no others. In direct mode,
    /// the whole buffer, from the display's top left corner.
    void* data;
    /// @brief Which buffer it is: 0 to 2.
    uint8_t buffer;
    /// @brief Whether it's the last of a frame. (In direct mode, it always is.)
    bool last;
};

/// @brief What a display does whatever its pixels are: its buffers, the areas to draw and the
/// flushes. Use display, which is made from it.
///
/// It's a coroutine: update() does some of the work and returns, and takes up from there when
/// it's called again. It never waits for the panel.
class display_base {
    friend class container_base;
    friend class control_base;
    friend class encoder_input;
    friend class key_source;
    friend class pointer_input;

   public:
    /// @brief Sends pixels to the panel, or starts to. Call flush_complete() when the panel is
    /// done with them: here if it already is, or from an interrupt.
    /// @param info what to send
    /// @param state what was given with the callback
    typedef void (*on_flush_callback_type)(const flush_info& info, void* state);
    /// @brief Says whether the last flush is done, for a driver with no interrupt to say so. It
    /// must not wait.
    /// @param state what was given with the callback
    /// @return true if it's done
    typedef bool (*on_flush_poll_callback_type)(void* state);
    /// @brief Says what time it is, in place of milliseconds().
    /// @param state what was given with the callback
    /// @return milliseconds, that mustn't jump
    typedef uint32_t (*on_clock_callback_type)(void* state);
    /// @brief The most buffers there can be.
    static constexpr size_t max_buffers = 3;

   private:
    size16 m_dimensions, m_align;
    control_base* m_root;
    container_base* m_root_container;
    input* m_inputs;
    ticker* m_tickers;
    on_clock_callback_type m_on_clock;
    void* m_on_clock_state;
    bool m_updating;
    control_base* m_focus;
    bool m_keys_used;  // whether the focus shows

    void show_focus(bool value);
    bool focus(control_base* value, bool reveal);
    bool key(event& e, bool moves = true);
    control_base* scope() const;
    void forget(control_base& target);
    void read_inputs();
    void tick();
    update_mode m_mode;
    uint8_t m_bits;   // per pixel
    uint8_t m_count;  // buffers
    void* m_buffers[max_buffers];
    size_t m_buffer_size;
    uint32_t m_slice;
    on_flush_callback_type m_on_flush;
    void* m_on_flush_state;
    on_flush_poll_callback_type m_on_poll;
    void* m_on_poll_state;
    // what's been invalidated since the frame began. (Not the list that's being drawn, so
    // that anything can be invalidated while it is)
    dirty_rects m_pending;
    // direct mode: what each buffer is missing. Partial mode: the first one is the frame's
    dirty_rects m_stale[max_buffers];
    // flushes that are drawn, and waiting for the panel to finish the one before
    flush_info m_queue[max_buffers - 1];
    uint8_t m_queue_size;
    // The transfers that were started, and the ones that are done. An interrupt only writes
    // the second one, so there's nothing to lock
    uint8_t m_started;
    volatile uint8_t m_finished;
    int8_t m_active;   // the buffer that's being sent, or -1
    int8_t m_shown;    // direct mode: the buffer that's on the panel, or -1
    uint8_t m_last;    // the buffer that was drawn in last
    // the frame that's being drawn
    bool m_in_frame;
    uint8_t m_target;  // direct mode: its buffer
    uint8_t m_index;   // which of its areas
    rect16 m_changed, m_drawn;
    uint16_t m_x, m_y;      // where the next tile starts
    uint16_t m_tw, m_th;    // and how big they are, or 0 before an area's first one

    dirty_rects& frame() { return m_stale[m_mode == update_mode::direct ? m_target : 0]; }
    bool sending() const { return m_started != m_finished; }
    void settle();
    int free_buffer() const;
    void start();
    bool begin_frame();
    bool next_tile(bool full, rect16* out_tile);
    bool step(bool full, bool* may_begin);
    rect16 snap(const rect16& r) const;
    uint32_t bytes(uint32_t width, uint32_t height) const { return (width * height * m_bits + 7u) / 8u; }
    void restart();

   protected:
    /// @brief A display with no buffers yet.
    /// @param dimensions the size in pixels
    /// @param bits the bits in a pixel
    display_base(size16 dimensions, uint8_t bits);
    ~display_base();
    /// @brief Shows a panel, over all of the display, in place of the one that was.
    /// @param value the panel, or null for none
    /// @param container the same panel's controls, or null
    void root(control_base* value, container_base* container);
    /// @brief The panel that's shown.
    /// @return the panel, or null
    control_base* root_control() const { return m_root; }
    /// @brief Draws part of the display.
    /// @param data the memory
    /// @param area the part of the display that the memory is
    /// @param clip the part of that to draw. All of it has to be drawn
    virtual void paint(void* data, const rect16& area, const rect16& clip) = 0;

   public:
    /// @brief Not copyable.
    display_base(const display_base&) = delete;
    /// @brief Not copyable.
    /// @return *this
    display_base& operator=(const display_base&) = delete;

    /// @brief The size.
    /// @return the size in pixels
    size16 dimensions() const { return m_dimensions; }
    /// @brief Changes the size, when the display is turned for instance. All of it is drawn
    /// again. In direct mode the buffers have to be big enough for it.
    /// @param value the size in pixels
    /// @return invalid_state while the panel has a buffer: try again when flushing() is false
    uix_result dimensions(size16 value);
    /// @brief All of the display.
    /// @return (0, 0) to its last pixel
    rect16 bounds() const { return m_dimensions.bounds(); }

    /// @brief Sets the buffers. All of the display is drawn again.
    ///
    /// **Partial mode:** a tenth of the display is a good size. With 2, one's drawn in while
    /// the other is sent, which needs DMA to be any use. A third helps when some tiles take
    /// a lot longer to draw than others.
    ///
    /// **Direct mode:** each is a whole frame. With 1, the panel must not be reading it while it's
    /// drawn in, or that has to not matter. With 2, there's nothing to draw in from when a
    /// frame is finished until the panel takes it. A third one is for that: it's worth having
    /// when frames take longer to draw than the panel takes to show one.
    /// @param mode what they are
    /// @param size the size of each in bytes
    /// @param buffer1 the first
    /// @param buffer2 the second, or null
    /// @param buffer3 the third, or null
    /// @return invalid_state while the panel has a buffer, or out_of_memory if they're too small
    uix_result buffers(update_mode mode, size_t size, void* buffer1, void* buffer2 = nullptr, void* buffer3 = nullptr);
    /// @brief What the buffers are.
    /// @return the mode
    update_mode mode() const { return m_mode; }
    /// @brief The number of buffers.
    /// @return 0 to 3
    size_t buffer_count() const { return m_count; }
    /// @brief A buffer.
    /// @param index 0 to 2
    /// @return the buffer, or null
    void* buffer(size_t index) const { return index < m_count ? m_buffers[index] : nullptr; }
    /// @brief The size of each buffer.
    /// @return the size in bytes
    size_t buffer_size() const { return m_buffer_size; }

    /// @brief What areas have to start at and be a multiple of, for a panel that can't be
    /// sent just any rectangle: {1, 8} for an SSD1306, whose bytes are 8 pixels high. (Pixels under a
    /// byte are kept to whole bytes across without being asked.) The display's own edges end an
    /// area wherever they are.
    /// @param value the pixels across and down
    /// @return invalid_state while the panel has a buffer, or out_of_memory if a buffer can't hold that much
    uix_result alignment(size16 value);
    /// @brief What areas are kept to.
    /// @return the pixels across and down
    size16 alignment() const { return m_align; }

    /// @brief In direct mode, the most pixels that update(false) draws, more or less: 16384
    /// to begin with, and 0 for no limit. (In partial mode a buffer is the limit.) Something that cuts
    /// across what's drawn has to be drawn on both sides of the cut, so smaller is slower.
    /// @param pixels the number of pixels
    void slice(uint32_t pixels) { m_slice = pixels; }
    /// @brief The most pixels that update(false) draws in direct mode.
    /// @return the number of pixels, or 0
    uint32_t slice() const { return m_slice; }

    /// @brief Sets what sends pixels to the panel.
    /// @param callback the callback
    /// @param state something for it, or null
    void on_flush_callback(on_flush_callback_type callback, void* state = nullptr) {
        m_on_flush = callback;
        m_on_flush_state = state;
    }
    /// @brief Sets what says that a flush is done, if nothing else calls flush_complete().
    /// @param callback the callback
    /// @param state something for it, or null
    void on_flush_poll_callback(on_flush_poll_callback_type callback, void* state = nullptr) {
        m_on_poll = callback;
        m_on_poll_state = state;
    }
    /// @brief Tells the display that the panel is done with what it was sent. It only stores
    /// a byte, so it can be called in an interrupt, and calling it twice does no harm.
    ///
    /// **In direct mode with 2 or 3 buffers, that's when the panel has begun to show the new
    /// one**, and has let go of the one before it: a vsync, usually, but not every vsync. See the
    /// panel's driver.
    GFX_FORCE_INLINE void flush_complete() { m_finished = m_started; }
    /// @brief Whether the panel is being sent something.
    /// @return true if it is
    bool flushing() const { return sending(); }

    /// @brief Adds an input device. It's read each time that update() is called, by what's given to it.
    /// @param value the device
    void add(input& value);
    /// @brief Takes an input device off. Controls that it was on get a cancel.
    /// @param value the device
    void remove(input& value);
    /// @brief Starts something that changes with time. It's called before each frame, until it's done.
    /// @param value what to start
    void start(ticker& value);
    /// @brief Stops something that changes with time.
    /// @param value what to stop
    void stop(ticker& value);
    /// @brief Whether anything's touching the display.
    /// @return true if it is
    bool pointer_down() const;
    /// @brief What has the focus: keys go to it.
    /// @return the control, or null
    control_base* focused() const { return m_focus; }
    /// @brief Gives the focus to a control, as control_base::focus() does, or takes it away.
    /// @param value the control, or null for none
    /// @return false if it can't have it
    bool focus(control_base* value) { return focus(value, true); }
    /// @brief Moves the focus to the next control that can have it, in the order that they're drawn in, and round to the first after the last.
    /// @param backward true for the one before
    /// @return false if there's nothing to move it to
    bool focus_next(bool backward = false);
    /// @brief Moves the focus to the nearest control in some direction.
    /// @param across 1 for right, -1 for left, or 0
    /// @param down 1 for down, -1 for up, or 0
    /// @return false if there's nothing that way
    bool focus_toward(int across, int down);
    /// @brief Gives the focus back to what had it before, if that's still there to have it. It's safe to call for a control that's been
    /// destroyed since, as it's only looked for.
    /// @param value what had the focus
    /// @return false if it isn't there, or can't have it
    bool focus_again(const control_base* value);
    /// @brief Shows a control over everything that's on the display, by putting it in the root panel, in front of the rest. For one that's
    /// control_base::modal(), the focus doesn't leave it while it's shown. Take it out of the root panel to close it.
    /// @param popup the control. It's moved to cover all of the display
    /// @return false if there's no root panel
    bool show_over(control_base& popup);
    /// @brief What a touch would go to.
    /// @param location a point on the display
    /// @return the control, or null
    control_base* control_at(spoint16 location) const { return m_root != nullptr ? m_root->control_at(location) : nullptr; }
    /// @brief Sets what says the time, in place of milliseconds().
    /// @param callback the callback, or null
    /// @param state something for it, or null
    void on_clock_callback(on_clock_callback_type callback, void* state = nullptr) {
        m_on_clock = callback;
        m_on_clock_state = state;
    }
    /// @brief The time that events have.
    /// @return the time in milliseconds
    uint32_t now() const { return m_on_clock != nullptr ? m_on_clock(m_on_clock_state) : milliseconds(); }

    /// @brief Marks all of the display to be drawn again.
    void invalidate() { invalidate(srect16(bounds())); }
    /// @brief Marks an area to be drawn again. It can be called at any time, even while
    /// painting: then it's for the next frame.
    /// @param area the area. What's outside of the display is ignored
    void invalidate(const srect16& area);
    /// @brief Whether there's anything to draw or to send.
    /// @return true if there is
    bool dirty() const { return m_in_frame || m_queue_size != 0 || !m_pending.empty(); }

    /// @brief Reads the inputs, draws what has to be drawn, and sends it, for as long as it can without
    /// waiting. Call it over and over, even when there's nothing to draw. (In an event handler it does nothing.)
    /// @param full true to go on until the frame's done, or until there's nothing to do but wait for the
    ///   panel. False to draw and flush once at most, so that something else can be done often: feeding
    ///   audio, say
    /// @return invalid_state if there are no buffers, or no flush callback
    uix_result update(bool full = true);
    /// @brief What update() has left to draw. It's busy while anything's moving. (idle doesn't mean that the inputs needn't be read.)
    /// @return what there is to do
    update_state state() const;
};

/// @brief A display, and what's on it.
///
///     using display_type = uix::display<rgb_pixel<16, endian::big>>;
///     static display_type disp({320, 240});
///     alignas(4) static uint8_t buffer1[320 * 24 * 2], buffer2[320 * 24 * 2];
///
///     disp.buffers(uix::update_mode::partial, sizeof(buffer1), buffer1, buffer2);
///     disp.on_flush_callback([](const uix::flush_info& info, void*) { start_transfer(info.bounds, info.data); });
///     disp.on_paint_callback(paint);
///     for (;;) disp.update();     // and disp.flush_complete() when a transfer's done
/// @tparam PixelType the panel's pixels, as they're sent
/// @tparam PaletteType the panel's palette, for indexed pixels
template <typename PixelType, typename PaletteType = gfx::palette_none<PixelType>>
class display final : public display_base {
   public:
    /// @brief The pixels.
    using pixel_type = PixelType;
    /// @brief The palette.
    using palette_type = PaletteType;
    /// @brief What a buffer is drawn in as.
    using bitmap_type = bitmap<PixelType, PaletteType>;
    /// @brief What's painted on: the display, or a part of it. It's one type, in either mode and at any depth.
    using surface_type = surface<bitmap_type>;
    /// @brief What root() shows.
    using panel_type = panel<surface_type>;
    /// @brief Paints the display.
    /// @param destination the display. Anything outside of clip isn't drawn
    /// @param clip the area that has to be painted. **All of it has to be:** what was there before could
    ///   be anything
    /// @param state what was given with the callback
    typedef void (*on_paint_callback_type)(surface_type& destination, const srect16& clip, void* state);

   private:
    const palette_type* m_palette;
    on_paint_callback_type m_on_paint;
    void* m_on_paint_state;
    uix::draw_cache* m_cache;
    font_glyph_cache* m_glyphs;
    pixel_type m_background;

   protected:
    void paint(void* data, const rect16& area, const rect16& clip) override {
        if (m_on_paint == nullptr && this->root_control() == nullptr) return;
        bitmap_type bmp(area.dimensions(), data, m_palette);
        const size16 d = dimensions();
        // the whole display's coordinates, over the part of it that's in memory
        const srect16 whole(int16_t(-int32_t(area.x1)), int16_t(-int32_t(area.y1)), int16_t(int32_t(d.width) - 1 - area.x1), int16_t(int32_t(d.height) - 1 - area.y1));
        const srect16 c(int16_t(clip.x1 - area.x1), int16_t(clip.y1 - area.y1), int16_t(clip.x2 - area.x1), int16_t(clip.y2 - area.y1));
        surface_type destination(bmp, whole, c);
        if (this->root_control() != nullptr) {
            // (what's in the buffer could be anything, so there has to be something under a panel that shows what's behind it)
            if (!this->root_control()->opaque()) (void)gfx::draw::fast_filled_rectangle(destination, srect16(clip), m_background);
            static_cast<panel_type*>(this->root_control())->paint(destination, paint_context{srect16(clip), m_cache, m_glyphs});
        }
        else m_on_paint(destination, srect16(clip), m_on_paint_state);
    }

   public:
    /// @brief A display, with nothing on it and no buffers yet.
    /// @param dimensions the size in pixels
    /// @param palette the panel's palette, for indexed pixels, or null (it must outlive the display)
    explicit display(size16 dimensions, const palette_type* palette = nullptr)
        : display_base(dimensions, uint8_t(PixelType::bit_depth)), m_palette(palette), m_on_paint(nullptr), m_on_paint_state(nullptr), m_cache(nullptr), m_glyphs(nullptr), m_background() {}
    /// @brief What's under everything: what shows where the root panel is transparent, or partly.
    /// @return the color, in the panel's own pixels
    pixel_type background_color() const { return m_background; }
    /// @brief Sets what's under everything. It's a pixel of 0 to begin with: black, on most panels.
    ///
    /// It's in the panel's own pixels, and not a uix_pixel, as there's nothing behind it for alpha to mix with. (A root panel that's
    /// opaque hides it, and then it isn't drawn.)
    /// @param value the color
    void background_color(pixel_type value) {
        if (value == m_background) return;
        m_background = value;
        invalidate();
    }
    /// @brief The palette.
    /// @return the palette, or null
    const palette_type* palette() const { return m_palette; }
    /// @brief Shows a panel, and makes it the size of the display. **This is how an application changes screens:** have a
    /// panel for each, and give this the one to show. It can be changed at any time, even in the middle of a frame.
    /// @param value the panel. If it goes away first, there's none
    void root(panel_type& value) { display_base::root(&value, &value); }
    /// @brief The panel that's shown.
    /// @return the panel, or null
    panel_type* root() const { return static_cast<panel_type*>(this->root_control()); }
    /// @brief Sets the scratch memory that controls draw with.
    /// @param value the cache, or null
    void draw_cache(uix::draw_cache* value) { m_cache = value; }
    /// @brief Sets where rendered glyphs are kept, for all of the controls. Without one, text is
    /// rendered every time that it's drawn.
    /// @param value the cache, or null
    void glyph_cache(font_glyph_cache* value) { m_glyphs = value; }
    /// @brief Sets what paints the display when there's no root(), and marks it all to be drawn.
    /// @param callback the callback
    /// @param state something for it, or null
    void on_paint_callback(on_paint_callback_type callback, void* state = nullptr) {
        m_on_paint = callback;
        m_on_paint_state = state;
        invalidate();
    }
};
}  // namespace uix
#endif
