#ifndef UIX_CODES_HPP
#define UIX_CODES_HPP
/// @file uix_codes.hpp
/// Codes to scan: qr_code and barcode.
#include "uix_control.hpp"

namespace uix {
/// @brief How much of a QR code can be dirty or missing. More of it makes a bigger code.
enum struct qr_correction : uint8_t {
    /// @brief About 7%.
    low,
    /// @brief About 15%.
    medium,
    /// @brief About 25%.
    quartile,
    /// @brief About 30%.
    high
};
/// @brief The kinds of barcode.
enum struct barcode_type : uint8_t {
    /// @brief Any ASCII text, up to 43 characters or 86 digits.
    code128,
    /// @brief A product's number: 12 digits, or 13 with the check digit, which has to be right.
    ean13
};

namespace helpers {
// A QR code's squares. (Its working memory's on the stack, if it's a small one)
class qr_grid final {
    allocator& m_alloc;
    uint8_t* m_data;
    size_t m_capacity;
    uint8_t m_size;

    void set(int x, int y, bool on);
    bool reserve(size_t bytes);

   public:
    explicit qr_grid(allocator& alloc) : m_alloc(alloc), m_data(nullptr), m_capacity(0), m_size(0) {}
    qr_grid(const qr_grid&) = delete;
    qr_grid& operator=(const qr_grid&) = delete;
    ~qr_grid();
    int size() const { return m_size; }
    bool get(int x, int y) const {
        const size_t i = size_t(y) * m_size + size_t(x);
        return (m_data[i >> 3] >> (i & 7u) & 1u) != 0;
    }
    uix_result encode(const uint8_t* text, size_t length, qr_correction correction);
};
// A barcode's bars, from left to right. false if the text can't be one
struct bar_row final {
    static constexpr size_t capacity = 512;
    uint8_t bits[capacity / 8];
    uint16_t size;
    bar_row() : bits(), size(0) {}
    bool get(int i) const { return (bits[i >> 3] >> (i & 7) & 1) != 0; }
    void add(unsigned value, int count);     // the last count bits, the highest first
    void add_widths(unsigned digits, int count);  // bars and spaces by turns, each a decimal digit wide
    uix_result encode(const char* text, barcode_type type);
};
}  // namespace helpers

/// @brief A QR code of some text, as big as fits in whole pixels, in the middle of the control. It takes the
/// smallest size of code that holds it.
///
/// It's black on white whatever the theme, as not every reader takes them any other way. The margin that
/// readers need is part of it.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class qr_code : public control<SurfaceType> {
    helpers::qr_grid m_grid;
    uix_pixel m_color, m_background;
    qr_correction m_correction;

   protected:
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        helpers::fill(destination, context.clip, m_background);
        const int n = m_grid.size();
        if (n == 0) return;
        const int w = this->dimensions().width, h = this->dimensions().height, scale = (w < h ? w : h) / (n + 8);
        if (scale < 1) return;
        const int left = (w - n * scale) / 2, top = (h - n * scale) / 2;
        const srect16& c = context.clip;
        for (int y = 0; y < n; ++y) {
            const int y1 = top + y * scale;
            if (y1 > c.y2 || y1 + scale - 1 < c.y1) continue;
            for (int x = 0; x < n;) {
                // a run at a time
                const int from = x;
                const bool on = m_grid.get(x, y);
                while (x < n && m_grid.get(x, y) == on) ++x;
                if (on) helpers::fill(destination, srect16(int16_t(left + from * scale), int16_t(y1), int16_t(left + x * scale - 1), int16_t(y1 + scale - 1)), m_color);
            }
        }
    }

   public:
    /// @brief One with nothing in it.
    /// @param alloc where its squares are kept: 56 bytes for 14 characters, 211 for 100, and 3917 at the most
    explicit qr_code(allocator& alloc = gfx::default_allocator()) : m_grid(alloc), m_color(0, 0, 0, 255), m_background(255, 255, 255, 255), m_correction(qr_correction::medium) {}
    /// @brief Sets the text. It isn't needed afterward.
    /// @param value the text, in UTF-8
    /// @param correction how much of it can be dirty or missing
    /// @return out_of_memory if there's too much of it (2953 bytes is the most there can be), or there isn't the memory. There's no code then
    uix_result text(const char* value, qr_correction correction = qr_correction::medium) {
        m_correction = correction;
        this->invalidate();
        return m_grid.encode((const uint8_t*)value, value != nullptr ? strlen(value) : 0, correction);
    }
    /// @brief How many squares it is across, without the margin of 4 at each side.
    /// @return the number of squares, or 0 for none. With a scale of n, a control n * (modules() + 8) across just fits it
    int modules() const { return m_grid.size(); }
    /// @brief The squares' color.
    /// @return the color
    uix_pixel color() const { return m_color; }
    /// @brief Sets the squares' color.
    /// @param value the color. Keep it darker than what's behind it
    void color(uix_pixel value) {
        m_color = value;
        this->invalidate();
    }
    /// @brief The color behind them.
    /// @return the color
    uix_pixel background_color() const { return m_background; }
    /// @brief Sets the color behind them.
    /// @param value the color
    void background_color(uix_pixel value) {
        m_background = value;
        this->invalidate();
    }
    bool opaque() const override { return helpers::alpha_of(m_background) == 255; }
};

/// @brief A barcode, as big as fits in whole pixels, in the middle of the control. The margin that readers need
/// is part of it.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class barcode : public control<SurfaceType> {
    static constexpr int k_margin = 10;
    helpers::bar_row m_row;
    uix_pixel m_color, m_background;
    uix_orientation m_orientation;

   protected:
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        helpers::fill(destination, context.clip, m_background);
        if (m_row.size == 0) return;
        const bool upright = m_orientation == uix::uix_orientation::vertical;
        const int l = upright ? this->dimensions().height : this->dimensions().width, t = upright ? this->dimensions().width : this->dimensions().height;
        const int scale = l / (m_row.size + k_margin * 2);
        if (scale < 1) return;
        const int start = (l - m_row.size * scale) / 2;
        for (int i = 0; i < m_row.size;) {
            const int from = i;
            const bool on = m_row.get(i);
            while (i < m_row.size && m_row.get(i) == on) ++i;
            if (!on) continue;
            const int a = start + from * scale, b = start + i * scale - 1;
            const srect16 r = upright ? srect16(0, int16_t(l - 1 - b), int16_t(t - 1), int16_t(l - 1 - a)) : srect16(int16_t(a), 0, int16_t(b), int16_t(t - 1));
            if (r.intersects(context.clip)) helpers::fill(destination, r, m_color);
        }
    }

   public:
    /// @brief One with nothing in it.
    barcode() : m_row(), m_color(0, 0, 0, 255), m_background(255, 255, 255, 255), m_orientation(uix::uix_orientation::horizontal) {}
    /// @brief Sets the text. It isn't needed afterward.
    /// @param value the text
    /// @param type the kind of barcode
    /// @return invalid_argument if it can't be that kind, or out_of_memory if there's too much of it. There's no code then
    uix_result text(const char* value, barcode_type type = barcode_type::code128) {
        this->invalidate();
        return m_row.encode(value, type);
    }
    /// @brief How many of its narrowest bars it is across, without the margin of 10 at each end.
    /// @return the number of them, or 0 for none. With a scale of n, a control n * (modules() + 20) long just fits it
    int modules() const { return m_row.size; }
    /// @brief Which way it runs.
    /// @return the orientation
    uix_orientation orientation() const { return m_orientation; }
    /// @brief Sets which way it runs.
    /// @param value the orientation
    void orientation(uix_orientation value) {
        m_orientation = value;
        this->invalidate();
    }
    /// @brief The bars' color.
    /// @return the color
    uix_pixel color() const { return m_color; }
    /// @brief Sets the bars' color.
    /// @param value the color. Keep it darker than what's behind it
    void color(uix_pixel value) {
        m_color = value;
        this->invalidate();
    }
    /// @brief The color behind them.
    /// @return the color
    uix_pixel background_color() const { return m_background; }
    /// @brief Sets the color behind them.
    /// @param value the color
    void background_color(uix_pixel value) {
        m_background = value;
        this->invalidate();
    }
    bool opaque() const override { return helpers::alpha_of(m_background) == 255; }
};
}  // namespace uix
#endif
