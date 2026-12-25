#ifndef UIX_DIRTY_RECTS_HPP
#define UIX_DIRTY_RECTS_HPP
/// @file uix_dirty_rects.hpp
/// The areas of a display that have to be drawn again.
#include "uix_core.hpp"

/// @def UIX_DIRTY_RECTS
/// @brief How many areas a display keeps track of, each way it needs to: 1 to 255. There are
/// four lists, of 8 bytes an area. When one's full, the two areas that waste the least by it
/// become one. More of them draw less, when a lot of small things change at once.
#ifndef UIX_DIRTY_RECTS
#define UIX_DIRTY_RECTS 16
#endif

namespace uix {
/// @brief A list of areas, of a fixed size: it takes no memory but its own, and never refuses
/// one. Areas that are cheaper drawn together than apart are joined.
class dirty_rects final {
    static_assert(UIX_DIRTY_RECTS > 0 && UIX_DIRTY_RECTS < 256, "UIX_DIRTY_RECTS must be 1 to 255");
    rect16 m_rects[UIX_DIRTY_RECTS];
    uint8_t m_size;

    void remove(size_t index);

   public:
    /// @brief The element type: an area.
    using value_type = rect16;
    /// @brief The type of sizes and indexes.
    using size_type = size_t;
    /// @brief Signed distance between iterators.
    using difference_type = gfx::index_diff_t;
    /// @brief What an area is returned as. They can't be changed in place, as they're kept from being wasteful together.
    using reference = const rect16&;
    /// @brief The same.
    using const_reference = const rect16&;
    /// @brief The iterator type (a pointer).
    using iterator = const rect16*;
    /// @brief The same.
    using const_iterator = const rect16*;
    /// @brief The most areas it holds.
    static constexpr size_t capacity = UIX_DIRTY_RECTS;
    /// @brief An empty list.
    dirty_rects() : m_rects(), m_size(0) {}
    /// @brief The number of areas.
    /// @return the number of areas
    size_t size() const { return m_size; }
    /// @brief Whether there are none.
    /// @return true if there are none
    bool empty() const { return m_size == 0; }
    /// @brief An area.
    /// @param index which one, under size()
    /// @return the area
    const rect16& operator[](size_t index) const { return m_rects[index]; }
    /// @brief The first area. There has to be one. (They're in no order.)
    /// @return the area
    const rect16& front() const { return m_rects[0]; }
    /// @brief The last area. There has to be one.
    /// @return the area
    const rect16& back() const { return m_rects[m_size - 1]; }
    /// @brief The areas, one after another.
    /// @return a pointer to the first
    const rect16* data() const { return m_rects; }
    /// @brief The first area. Adding one can move the others, and so can end what an iterator's good for.
    /// @return a pointer to it
    const rect16* begin() const { return m_rects; }
    /// @brief Past the last area.
    /// @return a pointer past it
    const rect16* end() const { return m_rects + m_size; }
    /// @brief The first area.
    /// @return a pointer to it
    const rect16* cbegin() const { return begin(); }
    /// @brief Past the last area.
    /// @return a pointer past it
    const rect16* cend() const { return end(); }
    /// @brief Forgets them all.
    void clear() { m_size = 0; }
    /// @brief Adds an area. (It can be joined to others, so the list can get shorter.)
    /// @param value the area, normalized
    void add(rect16 value);
    /// @brief Adds all of another list's areas.
    /// @param value the list
    void add(const dirty_rects& value);
    /// @brief The smallest area that has all of them in it.
    /// @param out_bounds receives the area
    /// @return false if there are none
    bool bounds(rect16* out_bounds) const;
    /// @brief The pixels in all of them. (Ones that are in two areas count twice: they're drawn twice.)
    /// @return the number of pixels
    uint32_t pixels() const;
};
}  // namespace uix
#endif
