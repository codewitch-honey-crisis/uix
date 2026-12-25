#include <uix_dirty_rects.hpp>

namespace uix {
namespace {
uint32_t area(const rect16& r) { return (uint32_t(r.x2 - r.x1) + 1u) * (uint32_t(r.y2 - r.y1) + 1u); }
}  // namespace
void dirty_rects::remove(size_t index) {
    // (their order doesn't matter)
    m_rects[index] = m_rects[--m_size];
}
void dirty_rects::add(rect16 value) {
    // anything that's no dearer to draw along with it is taken in, until nothing more is
    for (size_t i = 0; i < m_size;) {
        const rect16 both = m_rects[i].merge(value);
        if (area(both) <= area(m_rects[i]) + area(value)) {
            value = both;
            remove(i);
            i = 0;
        } else {
            ++i;
        }
    }
    if (m_size < capacity) {
        m_rects[m_size++] = value;
        return;
    }
    // full: of all the pairs, the new one's included, the two that waste the least
    size_t a = 0, b = capacity;
    uint32_t least = 0xFFFFFFFFu;
    for (size_t i = 0; i < capacity; ++i) {
        for (size_t j = i + 1; j <= capacity; ++j) {
            const rect16& other = j < capacity ? m_rects[j] : value;
            const uint32_t waste = area(m_rects[i].merge(other)) - area(m_rects[i]) - area(other);
            if (waste < least) {
                least = waste;
                a = i;
                b = j;
            }
        }
    }
    const rect16 joined = m_rects[a].merge(b < capacity ? m_rects[b] : value);
    if (b < capacity) m_rects[b] = value;
    remove(a);
    // (there's room now, and it can take others in)
    add(joined);
}
void dirty_rects::add(const dirty_rects& value) {
    for (size_t i = 0; i < value.m_size; ++i) add(value.m_rects[i]);
}
bool dirty_rects::bounds(rect16* out_bounds) const {
    if (m_size == 0) return false;
    rect16 r = m_rects[0];
    for (size_t i = 1; i < m_size; ++i) r = r.merge(m_rects[i]);
    *out_bounds = r;
    return true;
}
uint32_t dirty_rects::pixels() const {
    uint32_t n = 0;
    for (size_t i = 0; i < m_size; ++i) n += area(m_rects[i]);
    return n;
}
}  // namespace uix
