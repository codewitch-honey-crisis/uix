#ifndef UIX_LABEL_HPP
#define UIX_LABEL_HPP
/// @file uix_label.hpp
/// Text.
#include "uix_control.hpp"

namespace uix {
/// @brief Which way text runs.
enum struct text_orientation : uint8_t {
    /// @brief Left to right.
    horizontal,
    /// @brief Bottom to top: turned counterclockwise.
    vertical_up,
    /// @brief Top to bottom: turned clockwise.
    vertical_down
};

/// @brief Where an icon is, beside text. It's the control's own left and right, whichever way the text's turned.
enum struct icon_side : uint8_t {
    /// @brief To the left of the text.
    left,
    /// @brief To the right of the text.
    right,
    /// @brief Above the text.
    top,
    /// @brief Below the text.
    bottom
};

/// @brief A label's or a button's text, where it goes, and where an icon beside it does. Use label or button.
class label_text final {
    text_info m_info;
    default_text_layout m_layout;
    fixed24_8 m_size;  // what was asked for: 0 to fit
    size16 m_icon;          // the icon's size, or 0 by 0
    int16_t m_gap;
    icon_side m_side;
    text_orientation m_orientation;
    bool m_autosize;
    bool m_dirty;
    // where they go
    srect16 m_text_at;
    spoint16 m_icon_at;

    bool has_icon() const { return m_icon.width != 0 && m_icon.height != 0; }
    bool has_text() const { return m_info.text_font != nullptr && m_info.text_byte_count != 0; }
    bool beside() const { return m_side == icon_side::left || m_side == icon_side::right; }

   public:
    label_text();
    // works out the size to draw at, and where things go
    void fit(ssize16 dimensions);
    // the control's size, with the text, the icon and the margins in it. false if it isn't for them to say
    bool wanted(ssize16* out_size) const;
    // the text's size, once it's been fitted
    ssize16 measured() const;
    // draws the text, once it's been fitted. The icon's at icon_at()
    template <typename SurfaceType>
    void paint(SurfaceType& destination, const uix_paint& paint, const srect16& fit, const paint_context& context) const {
        if (has_text() && m_text_at.x2 >= m_text_at.x1 && m_text_at.y2 >= m_text_at.y1) helpers::text(destination, m_text_at, m_info, m_layout, paint, fit, context);
    }
    spoint16 icon_at() const { return m_icon_at; }
    const text_info& info() const { return m_info; }
    fixed24_8 size() const { return m_size; }
    bool autosize() const { return m_autosize; }
    text_orientation orientation() const { return m_orientation; }
    uix::text_justify justify() const { return m_layout.justify; }
    uix::text_wrap wrap() const { return m_layout.wrap; }
    const smargins16& margins() const { return m_margins; }
    icon_side side() const { return m_side; }
    int16_t gap() const { return m_gap; }
    void dirty() { m_dirty = true; }
    void text(const char* value) { m_info.set_text(value); }
    void font(const uix::font& value) { m_info.text_font = &value; }
    void size(fixed24_8 value) { m_size = value.raw < 0 ? fixed24_8() : value; }
    void autosize(bool value) { m_autosize = value; }
    void orientation(text_orientation value);
    void justify(uix::text_justify value) { m_layout.justify = value; }
    void wrap(uix::text_wrap value) { m_layout.wrap = value; }
    void margins(const smargins16& value) { m_margins = value; }
    void cache(text_layout_cache* value) { m_layout.cache = value; }
    void icon(size16 size, icon_side side, int16_t gap) {
        m_icon = size;
        m_side = side;
        m_gap = gap;
    }

   private:
    smargins16 m_margins;
};

/// @brief Text, in any font that gfx has, and an icon beside it if you like. It's drawn with gfx's fast text and the display's
/// glyph cache, whichever way it's turned.
///
/// | font_size() | autosize() | |
/// | --- | --- | --- |
/// | 0 | either | the text is the largest that fits the control |
/// | a size | false | the text is that size, and cut off if it's too big |
/// | a size | true | the control is the size of its text. Its top left stays where it is |
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class label : public control<SurfaceType> {
    label_text m_text;
    helpers::any_icon<SurfaceType> m_icon;
    uix_paint m_color, m_background;
    bool m_colored;

    void changed() {
        m_text.dirty();
        ssize16 size;
        if (m_text.wanted(&size)) {
            const srect16 b = this->bounds();
            this->bounds(srect16(b.x1, b.y1, int16_t(b.x1 + size.width - 1), int16_t(b.y1 + size.height - 1)));
        }
        this->invalidate();
    }

   protected:
    void on_resize() override { m_text.dirty(); }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const srect16 all(spoint16(0, 0), this->dimensions());
        helpers::fill(destination, context.clip, m_background, all, context.scratch());
        m_text.fit(this->dimensions());
        m_text.paint(destination, color(), all, context);
        m_icon.draw(destination, m_text.icon_at(), color(), all, context);
    }

   public:
    /// @brief A label with no text and no font. The text's in the center, on one line, and as big as fits.
    label() : m_colored(false) { this->touchable(false); }

    /// @brief The text.
    /// @return the text, or null
    const char* text() const { return (const char*)m_text.info().text; }
    /// @brief Sets the text. **It isn't copied**, so it has to stay where it is. Set it again when
    /// what's there changes.
    /// @param value the text, in UTF-8, or null for none
    void text(const char* value) {
        m_text.text(value);
        changed();
    }
    /// @brief The font.
    /// @return the font, or null
    const uix::font* font() const { return m_text.info().text_font; }
    /// @brief Sets the font.
    /// @param value the font (it must outlive the label)
    void font(const uix::font& value) {
        m_text.font(value);
        changed();
    }
    /// @brief The size that was asked for.
    /// @return the size in pixels, or 0 to fit the text to the control
    fixed24_8 font_size() const { return m_text.size(); }
    /// @brief Sets the size.
    /// @param value the size in pixels, or 0 for the largest that fits the control
    void font_size(coord value) {
        m_text.size(value);
        changed();
    }
    /// @brief The size that the text is drawn at: font_size(), or what fits.
    /// @return the size in pixels
    fixed24_8 actual_font_size() {
        m_text.fit(this->dimensions());
        return m_text.info().font_size;
    }
    /// @brief Whether the control takes the size of its text.
    /// @return true if it does
    bool autosize() const { return m_text.autosize(); }
    /// @brief Sets whether the control takes the size of its text. It needs a font_size().
    /// @param value true if it does
    void autosize(bool value) {
        m_text.autosize(value);
        changed();
    }
    /// @brief The room that the text takes, without the margins.
    /// @return the size in pixels
    ssize16 text_dimensions() {
        m_text.fit(this->dimensions());
        return m_text.measured();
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
    /// @brief Where the text sits, as it's read: text that runs up a control and is top_center is
    /// at its left edge, halfway up.
    /// @return the justification
    uix::text_justify text_justify() const { return m_text.justify(); }
    /// @brief Sets where the text sits.
    /// @param value the justification
    void text_justify(uix::text_justify value) {
        m_text.justify(value);
        changed();
    }
    /// @brief How long lines are broken.
    /// @return the wrapping
    uix::text_wrap text_wrap() const { return m_text.wrap(); }
    /// @brief Sets how long lines are broken. (An autosize() label is as wide as its longest line,
    /// so it has nothing to break.)
    /// @param value the wrapping
    void text_wrap(uix::text_wrap value) {
        m_text.wrap(value);
        changed();
    }
    /// @brief The space at each edge of the control. They're the control's edges, whichever way the text's turned.
    /// @return the margins in pixels
    const smargins16& margins() const { return m_text.margins(); }
    /// @brief Sets the space at each edge.
    /// @param value the margins in pixels
    void margins(const smargins16& value) {
        m_text.margins(value);
        changed();
    }
    /// @brief Puts an icon beside the text, in the text's color. They're justified together, and text that's fitted
    /// leaves room for it.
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
    /// @brief Sets where the text's measurements are kept from one time to the next, for text that changes a lot.
    /// Several labels can share one.
    /// @param value the cache, or null
    void layout_cache(text_layout_cache* value) { m_text.cache(value); }
    /// @brief What the text and the icon are painted with.
    /// @return the paint
    const uix_paint& color() const { return m_colored ? m_color : this->style().foreground; }
    /// @brief Sets the text's color. Until then it's the theme's foreground.
    /// @param value the color, or a gradient or a texture. A color is a lot faster
    void color(const uix_paint& value) {
        if (m_colored && value == m_color) return;
        m_color = value;
        m_colored = true;
        this->invalidate();
    }
    /// @brief What's behind the text.
    /// @return the paint
    const uix_paint& background() const { return m_background; }
    /// @brief Sets what's behind the text: a color, a gradient or a texture. It's transparent to begin with.
    /// @param value the paint
    void background(const uix_paint& value) {
        if (value == m_background) return;
        m_background = value;
        this->invalidate();
    }
    bool opaque() const override { return m_background.opaque(); }
};
}  // namespace uix
#endif
