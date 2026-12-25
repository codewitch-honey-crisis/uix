#include <uix_label.hpp>

namespace uix {
namespace {
// where a part goes in a space: at its start, in its middle or at its end
int32_t justified(int32_t space, int which) { return which == 0 ? 0 : which == 1 ? space / 2 : space; }
}  // namespace

label_text::label_text()
    : m_info(), m_layout(gfx::text_justify::center, gfx::text_wrap::none), m_size(), m_icon(0, 0), m_gap(0), m_side(icon_side::left), m_orientation(uix::text_orientation::horizontal), m_autosize(false), m_dirty(true),
      m_text_at(0, 0, -1, -1), m_icon_at(0, 0), m_margins() {}
ssize16 label_text::measured() const {
    srect16 area;
    if (!has_text() || m_text_at.x2 < m_text_at.x1 || m_text_at.y2 < m_text_at.y1 || m_layout.measure(m_info, m_text_at, &area) != uix_result::success) return ssize16(0, 0);
    return ssize16(int16_t(area.width()), int16_t(area.height()));
}
void label_text::fit(ssize16 dimensions) {
    if (!m_dirty) return;
    m_dirty = false;
    m_info.font_size = m_size;
    // inside the margins
    srect16 in(m_margins.x1, m_margins.y1, int16_t(dimensions.width - 1 - m_margins.x2), int16_t(dimensions.height - 1 - m_margins.y2));
    m_text_at = in;
    const int32_t w = int32_t(in.x2) - in.x1 + 1, h = int32_t(in.y2) - in.y1 + 1;
    const bool icon = has_icon(), side = beside(), text = has_text();
    const int32_t taken = icon ? (side ? m_icon.width : m_icon.height) + (text ? m_gap : 0) : 0;
    int32_t tw = 0, th = 0;
    if (text) {
        const int32_t rw = side ? w - taken : w, rh = side ? h : h - taken;
        if (rw < 1 || rh < 1) {
            m_text_at = srect16(0, 0, -1, -1);  // there's no room for it
        } else if (m_size.raw == 0 || icon) {
            // (here, once, rather than each time that a part of it's drawn)
            srect16 area;
            gfx::fixed24_8 fitted;
            if (m_layout.measure(m_info, srect16(in.x1, in.y1, int16_t(in.x1 + rw - 1), int16_t(in.y1 + rh - 1)), &area, &fitted) == uix_result::success) {
                if (m_size.raw == 0) m_info.font_size = fitted;
                tw = area.width();
                th = area.height();
            }
        }
    }
    if (!icon) return;
    // Which way the two are justified, on the control: the text's own way is turned with it
    // (an icon by itself is in the middle, wherever the text would be)
    const int across = text ? int(m_layout.justify) % 3 : 1, down = text ? int(m_layout.justify) / 3 : 1;
    const bool up = m_orientation == uix::text_orientation::vertical_up;
    const int x = m_orientation == uix::text_orientation::horizontal ? across : up ? down : 2 - down;
    const int y = m_orientation == uix::text_orientation::horizontal ? down : up ? 2 - across : across;
    const bool first = m_side == icon_side::left || m_side == icon_side::top;
    if (side) {
        const int32_t at = in.x1 + justified(w - taken - tw, x);
        m_icon_at = spoint16(int16_t(first ? at : at + taken + tw - m_icon.width), int16_t(in.y1 + justified(h - m_icon.height, y)));
        if (m_text_at.x2 >= m_text_at.x1) m_text_at = srect16(int16_t(first ? at + taken : at), in.y1, int16_t((first ? at + taken : at) + tw - 1), in.y2);
    } else {
        const int32_t at = in.y1 + justified(h - taken - th, y);
        m_icon_at = spoint16(int16_t(in.x1 + justified(w - m_icon.width, x)), int16_t(first ? at : at + taken + th - m_icon.height));
        if (m_text_at.x2 >= m_text_at.x1) m_text_at = srect16(in.x1, int16_t(first ? at + taken : at), in.x2, int16_t((first ? at + taken : at) + th - 1));
    }
}
bool label_text::wanted(ssize16* out_size) const {
    if (!m_autosize || m_size.raw == 0) return false;
    int32_t w = 0, h = 0;
    if (has_text()) {
        gfx::text_info info = m_info;
        info.font_size = m_size;
        gfx::default_text_layout all(gfx::text_justify::top_left, gfx::text_wrap::none, m_layout.turned);
        all.cache = m_layout.cache;
        srect16 area;
        if (all.measure(info, srect16(0, 0, 16383, 16383), &area) == uix_result::success) {
            w = area.width();
            h = area.height();
        }
    }
    if (has_icon()) {
        const int32_t gap = has_text() ? m_gap : 0, iw = m_icon.width, ih = m_icon.height;
        w = beside() ? w + iw + gap : w > iw ? w : iw;
        h = beside() ? (h > ih ? h : ih) : h + ih + gap;
    }
    w += int32_t(m_margins.x1) + m_margins.x2;
    h += int32_t(m_margins.y1) + m_margins.y2;
    *out_size = ssize16(int16_t(w < 0 ? 0 : w > 32767 ? 32767 : w), int16_t(h < 0 ? 0 : h > 32767 ? 32767 : h));
    return true;
}
void label_text::orientation(uix::text_orientation value) {
    m_orientation = value;
    m_layout.turned = value == uix::text_orientation::horizontal ? gfx::rotation::none : value == uix::text_orientation::vertical_up ? gfx::rotation::rotate270 : gfx::rotation::rotate90;
}
}  // namespace uix
