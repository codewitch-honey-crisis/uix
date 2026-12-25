#ifndef UIX_IMAGE_BOX_HPP
#define UIX_IMAGE_BOX_HPP
/// @file uix_image_box.hpp
/// Pictures and icons.
#include "uix_control.hpp"

namespace uix {
/// @brief How a picture's sized to its control.
enum struct image_fit : uint8_t {
    /// @brief As big as it can be with all of it showing.
    contain,
    /// @brief As small as it can be with no gaps, and cut off at the edges.
    cover,
    /// @brief Its own size.
    none
};
/// @brief A picture: PNG, JPEG, SVG or TinyVG, in the middle of the control.
///
/// It's decoded each time that it's drawn, and in partial mode that's once for each strip that it's in. From
/// something slow, or if what's over it changes, give it a cache_allocator(). It's drawn into
/// memory once then, and copied from there: the control's width times its height, in CachePixelType.
/// The memory's given back when anything about it changes, and when it goes away.
/// @tparam SurfaceType what it's painted on: the display's surface_type
/// @tparam CachePixelType the cache's pixels. The display's can't be seen through, so a picture that can be
///   needs a background_color() for them, or a type with alpha here: uix_pixel
template <typename SurfaceType, typename CachePixelType = typename SurfaceType::pixel_type>
class image_box : public control<SurfaceType> {
    using bitmap_type = bitmap<CachePixelType>;
    const uix::image* m_image;
    allocator* m_alloc;
    void* m_cache;
    size_t m_cache_size;
    uix_pixel m_background;
    image_fit m_fit;
    uix::rotation m_rotation;
    bool m_failed;

    static constexpr bool k_see_through = CachePixelType::has_alpha;

    void release() {
        if (m_cache != nullptr) m_alloc->deallocate(m_alloc->state, m_cache, m_cache_size);
        m_cache = nullptr;
        m_failed = false;
    }
    void changed() {
        release();
        this->invalidate();
    }
    template <typename Destination>
    uix_result draw(Destination& to) const {
        const size16 room(uint16_t(this->dimensions().width), uint16_t(this->dimensions().height));
        const size16 own = gfx::image_size(*m_image, 1, m_rotation);
        if (own.width == 0 || own.height == 0) return uix_result::success;
        scalar scale = 1;
        if (m_fit != image_fit::none) {
            const auto ratio = [](uint32_t a, uint32_t b) { return int32_t((uint64_t(a) * 65536u + b / 2) / b); };
            const int32_t x = ratio(room.width, own.width), y = ratio(room.height, own.height);
            scale = fixed16_16::from_raw((m_fit == image_fit::contain) == (x < y) ? x : y);
        }
        const size16 size = gfx::image_size(*m_image, scale, m_rotation);
        return gfx::draw::fast_image(to, spoint16(int16_t((int(room.width) - size.width) / 2), int16_t((int(room.height) - size.height) / 2)), *m_image, scale, m_rotation);
    }
    bool fill_cache() {
        // (pixels that are indices need the display's palette, so they aren't cached)
        if constexpr (!CachePixelType::is_indexed) {
            if (m_cache != nullptr) return true;
            if (m_alloc == nullptr || m_failed || (!k_see_through && helpers::alpha_of(m_background) != 255)) return false;
            const size16 d(uint16_t(this->dimensions().width), uint16_t(this->dimensions().height));
            m_cache_size = size_t(bitmap_type::sizeof_buffer(d));
            m_cache = m_alloc->allocate(m_alloc->state, m_cache_size, gfx::max_align);
            if (m_cache != nullptr) {
                bitmap_type bmp(d, m_cache);
                (void)bmp.fill(gfx::convert<CachePixelType>(m_background));
                if (draw(bmp) == uix_result::success) return true;
                release();
            }
            m_failed = true;  // (there's no use trying every time)
        }
        return false;
    }

   protected:
    void on_resize() override { release(); }
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        if (m_image == nullptr) return helpers::fill(destination, context.clip, m_background);
        if constexpr (!CachePixelType::is_indexed) {
            if (fill_cache()) {
                const const_bitmap<CachePixelType> bmp(size16(uint16_t(this->dimensions().width), uint16_t(this->dimensions().height)), m_cache);
                (void)gfx::draw::copy(destination, spoint16(context.clip.x1, context.clip.y1), bmp, rect16(context.clip));
                return;
            }
        }
        helpers::fill(destination, context.clip, m_background);
        (void)draw(destination);
    }

   public:
    /// @brief One with no picture. It lets touches through.
    image_box() : m_image(nullptr), m_alloc(nullptr), m_cache(nullptr), m_cache_size(0), m_background(0, 0, 0, 0), m_fit(image_fit::contain), m_rotation(uix::rotation::none), m_failed(false) { this->touchable(false); }
    ~image_box() override { release(); }
    /// @brief The picture.
    /// @return the picture, or null
    const uix::image* image() const { return m_image; }
    /// @brief Sets the picture. Set it again if what's in it changes.
    /// @param value the picture (it must outlive the control, with its decoder and stream), or null for none
    void image(const uix::image* value) {
        m_image = value;
        changed();
    }
    /// @brief How it's sized.
    /// @return how it's sized
    image_fit fit() const { return m_fit; }
    /// @brief Sets how it's sized.
    /// @param value how
    void fit(image_fit value) {
        m_fit = value;
        changed();
    }
    /// @brief Which way it's turned.
    /// @return the rotation
    uix::rotation rotation() const { return m_rotation; }
    /// @brief Turns it by quarter turns, or mirrors it.
    /// @param value the rotation
    void rotation(uix::rotation value) {
        m_rotation = value;
        changed();
    }
    /// @brief The color behind it.
    /// @return the color
    uix_pixel background_color() const { return m_background; }
    /// @brief Sets the color behind it. It's transparent to begin with.
    /// @param value the color
    void background_color(uix_pixel value) {
        m_background = value;
        changed();
    }
    /// @brief Where the cache comes from.
    /// @return the allocator, or null
    allocator* cache_allocator() const { return m_alloc; }
    /// @brief Sets where the cache comes from. PSRAM is a good place for it.
    /// @param value the allocator (it must outlive the control), or null to have no cache
    void cache_allocator(allocator* value) {
        release();
        m_alloc = value;
        this->invalidate();
    }
    /// @brief Whether it's drawn from its cache now. If there wasn't the memory, it's decoded each time.
    /// @return true if it is
    bool cached() const { return m_cache != nullptr; }
    bool opaque() const override { return helpers::alpha_of(m_background) == 255; }
};

/// @brief An icon: a bitmap that says how much of a color goes where, such as one from gfx's tools. It's in
/// the middle of the control, at its own size. Its color is the theme's foreground, unless it's given one.
///
/// A label or a button can have an icon beside its text without one of these.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class icon_box : public control<SurfaceType> {
    helpers::any_icon<SurfaceType> m_icon;
    uix_paint m_color;
    uix::rotation m_rotation;
    bool m_colored;

   protected:
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        const size16 s = gfx::rotate_size(m_icon.dimensions(), m_rotation);
        const ssize16 d = this->dimensions();
        m_icon.draw(destination, spoint16(int16_t((d.width - int(s.width)) / 2), int16_t((d.height - int(s.height)) / 2)), color(), srect16(spoint16(0, 0), d), context, m_rotation);
    }

   public:
    /// @brief One with no icon. It lets touches through, so it can go on a button.
    icon_box() : m_icon(), m_color(), m_rotation(uix::rotation::none), m_colored(false) { this->touchable(false); }
    /// @brief Sets the icon.
    /// @param value a bitmap with only alpha, of any depth. Its pixels aren't copied
    template <typename IconType>
    void icon(const IconType& value) {
        m_icon = helpers::any_icon<SurfaceType>(value);
        this->invalidate();
    }
    /// @brief Takes the icon away.
    void clear_icon() {
        m_icon = helpers::any_icon<SurfaceType>();
        this->invalidate();
    }
    /// @brief The icon's size, before it's turned.
    /// @return the size in pixels, or 0 by 0 for none
    size16 icon_dimensions() const { return m_icon.dimensions(); }
    /// @brief Which way it's turned.
    /// @return the rotation
    uix::rotation rotation() const { return m_rotation; }
    /// @brief Turns it by quarter turns, or mirrors it.
    /// @param value the rotation
    void rotation(uix::rotation value) {
        m_rotation = value;
        this->invalidate();
    }
    /// @brief Its color.
    /// @return the paint
    const uix_paint& color() const { return m_colored ? m_color : this->style().foreground; }
    /// @brief Sets its color. Until then it's the theme's foreground.
    /// @param value the color, or a gradient or a texture. (If it's turned, a gradient's first color is all of it)
    void color(const uix_paint& value) {
        m_color = value;
        m_colored = true;
        this->invalidate();
    }
};
}  // namespace uix
#endif
