#ifndef UIX_THEME_HPP
#define UIX_THEME_HPP
/// @file uix_theme.hpp
/// How controls look.
#include "uix_core.hpp"

/// @def UIX_NO_PAINTS
/// @brief Define it for the whole build, and a uix_paint can only be a color. It leaves out what draws gradients and textures.
/// @def UIX_NO_SHADOWS
/// @brief Define it for the whole build, and nothing has a shadow. It leaves out what draws them.

namespace uix {
/// @brief Which way a control runs.
enum struct uix_orientation : uint8_t {
    /// @brief Left to right.
    horizontal,
    /// @brief Bottom to top.
    vertical
};
#ifndef UIX_NO_PAINTS
/// @brief Which way a gradient that fits itself to what it's on goes.
enum struct gradient_fit : uint8_t {
    /// @brief From the left to the right.
    across,
    /// @brief From the top to the bottom.
    down,
    /// @brief From the top left to the bottom right.
    diagonal,
    /// @brief From the middle out to the corners.
    outward
};
/// @brief A bitmap, or anything else that gfx can draw from, as a paint for controls. It's what a uix_paint takes for a texture.
///
///     static uix::texture_paint wood(wood_bitmap);      // it repeats
///     mine.normal.background = wood;
///
/// The bitmap can have any kind of pixel. It isn't copied.
/// @tparam SourceType what it's drawn from: a bitmap, usually
template <typename SourceType>
class texture_paint final {
    // the same picture, in uix's pixels
    struct source_type final {
        using pixel_type = uix_pixel;
        using palette_type = gfx::palette_none<uix_pixel>;
        const SourceType& from;
        size16 dimensions() const { return from.dimensions(); }
        rect16 bounds() const { return from.dimensions().bounds(); }
        const palette_type* palette() const { return nullptr; }
        uix_result point(point16 location, uix_pixel* out_pixel) const {
            typename SourceType::pixel_type px;
            const uix_result r = from.point(location, &px);
            if (r != uix_result::success) return r;
            if constexpr (SourceType::pixel_type::is_indexed) *out_pixel = gfx::convert<uix_pixel>(px, from.palette());
            else *out_pixel = gfx::convert<uix_pixel>(px);
            return r;
        }
    };
    source_type m_source;
    any_paint<uix_pixel> m_paint;

   public:
    /// @brief A texture with its top left at the control's.
    /// @param source what it's drawn from (it must outlive this)
    /// @param spread what there is past its edges. It repeats, to begin with
    /// @param opacity how solid it is, from 0 to 255
    explicit texture_paint(const SourceType& source, spread_method spread = spread_method::repeat, uint8_t opacity = 255)
        : m_source{source}, m_paint(texture<source_type>(m_source, spread, resample_mode::automatic, opacity)) {}
    /// @brief Not copyable, as a uix_paint points at it.
    texture_paint(const texture_paint&) = delete;
    /// @brief Not copyable, as a uix_paint points at it.
    /// @return *this
    texture_paint& operator=(const texture_paint&) = delete;
    /// @brief It as one of gfx's paints.
    /// @return the paint
    const any_paint<uix_pixel>& paint() const { return m_paint; }
};
#endif

/// @brief What something's painted with: a color, a gradient or a texture. It's small, and can be constexpr.
///
/// It's made from any of these, without a cast, so whatever takes a uix_paint takes a color:
///
///     static constexpr uix::uix_stop sky[] = {{0, uix::uix_pixel(10, 40, 90, 255)}, {1, uix::uix_pixel(90, 160, 230, 255)}};
///     main_panel.background(uix::uix_pixel(16, 18, 22, 255));          // a color, in any kind of pixel
///     main_panel.background({sky, uix::gradient_fit::down});           // a gradient that's as big as what it's on
///
/// or from one of gfx's gradients, an any_paint or a texture_paint. **Those are pointed at, and not copied**, so they
/// have to outlive it, and a temporary one doesn't compile. Their coordinates are the control's: (0, 0) is its top left.
///
/// To paint with one in an on_paint(), give a draw `paint.in(bounds)`.
class uix_paint final {
    enum struct kind : uint8_t { color, fitted, linear, radial, conic, any };
    const void* m_data;
    uix_pixel m_color;
    uint16_t m_count;
    kind m_kind;
    uint8_t m_fit;

    constexpr uix_paint(const void* data, uix_pixel color, kind k, size_t count = 0, uint8_t fit = 0) : m_data(data), m_color(color), m_count(uint16_t(count)), m_kind(k), m_fit(fit) {}

   public:
    /// @brief Nothing: it can't be seen.
    constexpr uix_paint() : uix_paint(nullptr, uix_pixel(0, 0, 0, 0), kind::color) {}
    /// @brief A color.
    /// @param color the color, in any kind of pixel that isn't an index
    template <typename PixelType, typename = gfx::helpers::enable_if_t<gfx::is_pixel_v<PixelType>>>
    constexpr uix_paint(PixelType color) : uix_paint(nullptr, gfx::convert<uix_pixel>(color), kind::color) {}
#ifndef UIX_NO_PAINTS
    /// @brief A gradient that's as big as whatever it's painted on.
    /// @param stops its colors (a view: they must outlive this)
    /// @param fit which way it goes
    template <size_t Count>
    constexpr uix_paint(const uix_stop (&stops)[Count], gradient_fit fit = gradient_fit::down) : uix_paint(&stops[0], stops[0].color, kind::fitted, Count, uint8_t(fit)) {}
    /// @brief Not a temporary array: it's pointed at.
    /// @param stops the array
    /// @param fit which way it goes
    template <size_t Count>
    uix_paint(const uix_stop (&&stops)[Count], gradient_fit fit = gradient_fit::down) = delete;
    /// @brief One of gfx's gradients, in the control's coordinates.
    /// @param paint the gradient (it must outlive this)
    uix_paint(const gfx::linear_gradient<uix_pixel>& paint) : uix_paint(&paint, uix_pixel(0, 0, 0, 0), kind::linear) {}
    /// @brief One of gfx's gradients, in the control's coordinates.
    /// @param paint the gradient (it must outlive this)
    uix_paint(const gfx::radial_gradient<uix_pixel>& paint) : uix_paint(&paint, uix_pixel(0, 0, 0, 0), kind::radial) {}
    /// @brief One of gfx's gradients, in the control's coordinates.
    /// @param paint the gradient (it must outlive this)
    uix_paint(const gfx::conic_gradient<uix_pixel>& paint) : uix_paint(&paint, uix_pixel(0, 0, 0, 0), kind::conic) {}
    /// @brief Any of gfx's paints, in the control's coordinates.
    /// @param paint the paint (it must outlive this)
    uix_paint(const any_paint<uix_pixel>& paint) : uix_paint(&paint, uix_pixel(0, 0, 0, 0), kind::any) {}
    /// @brief A texture, in the control's coordinates.
    /// @param paint the texture (it must outlive this)
    template <typename SourceType>
    uix_paint(const texture_paint<SourceType>& paint) : uix_paint(paint.paint()) {}
    /// @brief Not a temporary one: it's pointed at.
    uix_paint(const gfx::linear_gradient<uix_pixel>&&) = delete;
    /// @brief Not a temporary one: it's pointed at.
    uix_paint(const gfx::radial_gradient<uix_pixel>&&) = delete;
    /// @brief Not a temporary one: it's pointed at.
    uix_paint(const gfx::conic_gradient<uix_pixel>&&) = delete;
    /// @brief Not a temporary one: it's pointed at.
    uix_paint(const any_paint<uix_pixel>&&) = delete;
    /// @brief Not a temporary one: it's pointed at.
    template <typename SourceType>
    uix_paint(const texture_paint<SourceType>&&) = delete;
#endif
    /// @brief Whether it's only a color.
    /// @return true if it is
    constexpr bool solid() const { return m_kind == kind::color; }
    /// @brief The color, for what can only be drawn in one.
    /// @return the color. For a gradient of colors that fits itself, that's the first of them, and for gfx's paints it's transparent
    constexpr uix_pixel color() const { return m_color; }
    /// @brief Whether nothing shows through it.
    /// @return true if nothing does. gfx's own paints are taken to be ones that something does
    bool opaque() const {
#ifndef UIX_NO_PAINTS
        if (m_kind == kind::fitted) {
            for (size_t i = 0; i < m_count; ++i)
                if (((const uix_stop*)m_data)[i].color.template channel<channel_name::A>() != 255) return false;
            return m_count != 0;
        }
#endif
        return solid() && m_color.template channel<channel_name::A>() == 255;
    }
    /// @brief Whether it can't be seen at all.
    /// @return true if it can't
    bool empty() const { return solid() && m_color.template channel<channel_name::A>() == 0; }
    /// @brief The same paint, in the type that gfx's anti-aliased draws take:
    ///
    ///     gfx::draw::filled_ellipse(destination, all, this->style().accent.in(all), context.scratch(), context.clip);
    /// @param bounds what's being painted, in the control's coordinates, for a gradient that fits itself to it
    /// @return the paint. (With UIX_NO_PAINTS, it's a uix_pixel)
#ifdef UIX_NO_PAINTS
    uix_pixel in(const srect16& bounds) const {
        (void)bounds;
        return m_color;
    }
#else
    any_paint<uix_pixel> in(const srect16& bounds) const {
        switch (m_kind) {
            case kind::linear: return *(const gfx::linear_gradient<uix_pixel>*)m_data;
            case kind::radial: return *(const gfx::radial_gradient<uix_pixel>*)m_data;
            case kind::conic: return *(const gfx::conic_gradient<uix_pixel>*)m_data;
            case kind::any: return *(const any_paint<uix_pixel>*)m_data;
            case kind::fitted: {
                const uix_stop* const stops = (const uix_stop*)m_data;
                if (gradient_fit(m_fit) == gradient_fit::outward) {
                    const int32_t w = int32_t(bounds.x2) - bounds.x1 + 1, h = int32_t(bounds.y2) - bounds.y1 + 1;
                    const scalar_point middle(fixed24_8::from_raw((int32_t(bounds.x1) + bounds.x2) * 128), fixed24_8::from_raw((int32_t(bounds.y1) + bounds.y2) * 128));
                    return gfx::radial_gradient<uix_pixel>(middle, fixed24_8::from_raw(int32_t(gfx::math::isqrt(uint64_t(int64_t(w) * w + int64_t(h) * h) * 16384u))), stops, m_count);
                }
                const spoint16 to(gradient_fit(m_fit) == gradient_fit::down ? bounds.x1 : bounds.x2, gradient_fit(m_fit) == gradient_fit::across ? bounds.y1 : bounds.y2);
                return gfx::linear_gradient<uix_pixel>(srect16(bounds.point1(), to), stops, m_count);
            }
            default: return any_paint<uix_pixel>(m_color);
        }
    }
#endif
    /// @brief Whether two are the same: the same color, or the same gradient or texture and not just one like it.
    /// @param rhs the other
    /// @return true if they are
    constexpr bool operator==(const uix_paint& rhs) const { return m_data == rhs.m_data && m_color == rhs.m_color && m_count == rhs.m_count && m_kind == rhs.m_kind && m_fit == rhs.m_fit; }
    /// @brief Whether two are different.
    /// @param rhs the other
    /// @return true if they are
    constexpr bool operator!=(const uix_paint& rhs) const { return !(*this == rhs); }
};

/// @brief How a box looks: its face, its outline, its corners and its shadow. A control has one, and so does the part of it that's held.
struct box_style {
    /// @brief What it's on: a button's face, a slider's track.
    uix_paint background;
    /// @brief Its outline.
    uix_paint border;
    /// @brief The outline's width in pixels, or 0 for none.
    uint8_t border_width = 0;
    /// @brief The corners' radius in pixels: 0 for square ones, and 255 for as round as can be.
    uint8_t radius = 0;
    /// @brief The shadow's color. Its alpha is how strong it is, and transparent is no shadow.
    uix_pixel shadow_color = uix_pixel(0, 0, 0, 0);
    /// @brief The shadow's offset, blur and the rest. as_inset() makes it one that's cast into the box, for what looks pressed in.
    shadow_style shadow;

    /// @brief A box that can't be seen.
    constexpr box_style() = default;
    /// @brief A box with no shadow.
    /// @param background what it's on
    /// @param border its outline
    /// @param border_width the outline's width in pixels, or 0 for none
    /// @param radius the corners' radius in pixels: 0 for square ones, and 255 for as round as can be
    constexpr box_style(uix_paint background, uix_paint border, uint8_t border_width, uint8_t radius) : background(background), border(border), border_width(border_width), radius(radius) {}
};

/// @brief How a control looks in one state. To change a thing or two, copy one that there is:
///
///     static uix::control_theme mine = uix::default_theme;
///     mine.normal.accent = uix::uix_pixel(255, 128, 0, 255);
///     mine.normal.handle.radius = 3;
///     main_panel.theme(&mine);
struct control_style final : box_style {
    /// @brief Text and icons.
    uix_paint foreground;
    /// @brief What stands out: the filled part of a slider, a switch that's on.
    uix_paint accent;
    /// @brief What's held: the end of a slider, the round part of a switch, the mark on a knob. It's a box with a style
    /// of its own. (A switch doesn't draw the border, and a knob's mark and a check_box's tick are only its background.)
    box_style handle;
    /// @brief The corners' radius of what a handle goes along: all of a switch, and the line of a slider. It's as round as can be to
    /// begin with, whatever radius is. With a handle that's square, or nearly, make it about the same as the handle's.
    uint8_t track_radius = 255;

    /// @brief One that can't be seen.
    constexpr control_style() = default;
    /// @brief One with no shadows, and a handle that's as round as can be.
    /// @param background what it's on
    /// @param border its outline
    /// @param foreground text and icons
    /// @param accent what stands out, and the handle's outline
    /// @param handle what's held
    /// @param border_width the outline's width in pixels, or 0 for none. The handle's is one more than that
    /// @param radius the corners' radius in pixels
    constexpr control_style(uix_paint background, uix_paint border, uix_paint foreground, uix_paint accent, uix_paint handle, uint8_t border_width, uint8_t radius)
        : box_style(background, border, border_width, radius), foreground(foreground), accent(accent), handle(handle, accent, uint8_t(border_width == 0 ? 0 : border_width + 1), 255) {}
};
/// @brief How a control looks. One theme does for all of them, and can be constexpr, in flash.
///
/// When it's in more than one of these states, the first of them that it's in is the one it's drawn with:
/// disabled, pressed, focused, hovered, normal.
struct control_theme final {
    /// @brief When nothing's happening to it.
    control_style normal;
    /// @brief While it's pressed, or an encoder's editing it.
    control_style pressed;
    /// @brief When it isn't enabled(), or something that it's in isn't.
    control_style disabled;
    /// @brief When it has the focus, and there are keys to use it with. (A finger doesn't bring it out.)
    control_style focused;
    /// @brief While a mouse is over it.
    control_style hovered;
};
/// @brief The theme of controls that aren't given one, and aren't in anything that has one: light on dark.
inline constexpr control_theme default_theme = {
    {uix_pixel(44, 50, 60, 255), uix_pixel(84, 94, 110, 255), uix_pixel(240, 244, 248, 255), uix_pixel(33, 150, 243, 255), uix_pixel(250, 250, 250, 255), 1, 6},
    {uix_pixel(25, 103, 170, 255), uix_pixel(33, 150, 243, 255), uix_pixel(255, 255, 255, 255), uix_pixel(66, 170, 255, 255), uix_pixel(200, 228, 255, 255), 1, 6},
    {uix_pixel(32, 35, 41, 255), uix_pixel(52, 57, 66, 255), uix_pixel(104, 112, 124, 255), uix_pixel(72, 82, 94, 255), uix_pixel(112, 120, 132, 255), 1, 6},
    {uix_pixel(50, 60, 74, 255), uix_pixel(255, 202, 40, 255), uix_pixel(255, 255, 255, 255), uix_pixel(66, 170, 255, 255), uix_pixel(255, 236, 179, 255), 2, 6},
    {uix_pixel(56, 64, 76, 255), uix_pixel(110, 124, 144, 255), uix_pixel(255, 255, 255, 255), uix_pixel(66, 170, 255, 255), uix_pixel(255, 255, 255, 255), 1, 6},
};
/// @brief The same, dark on light.
inline constexpr control_theme light_theme = {
    {uix_pixel(228, 232, 238, 255), uix_pixel(176, 184, 196, 255), uix_pixel(28, 32, 38, 255), uix_pixel(25, 118, 210, 255), uix_pixel(255, 255, 255, 255), 1, 6},
    {uix_pixel(173, 210, 247, 255), uix_pixel(25, 118, 210, 255), uix_pixel(10, 14, 20, 255), uix_pixel(13, 92, 172, 255), uix_pixel(236, 246, 255, 255), 1, 6},
    {uix_pixel(240, 242, 245, 255), uix_pixel(214, 219, 226, 255), uix_pixel(160, 168, 178, 255), uix_pixel(190, 198, 208, 255), uix_pixel(248, 249, 251, 255), 1, 6},
    {uix_pixel(236, 240, 246, 255), uix_pixel(230, 81, 0, 255), uix_pixel(10, 14, 20, 255), uix_pixel(13, 92, 172, 255), uix_pixel(255, 243, 224, 255), 2, 6},
    {uix_pixel(218, 225, 234, 255), uix_pixel(140, 152, 170, 255), uix_pixel(10, 14, 20, 255), uix_pixel(13, 92, 172, 255), uix_pixel(255, 255, 255, 255), 1, 6},
};
}  // namespace uix
#endif
