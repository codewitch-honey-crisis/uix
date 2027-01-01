#include <uix_display.hpp>
#include <uix_scroll.hpp>

namespace uix {
namespace {
constexpr uint32_t k_bar_time = 700;
// What's left after a millisecond of something that dies away, with 30 bits after the point. (The compiler works these out:
// there's no floating point in the program)
constexpr uint32_t left_each(double v) { return uint32_t(v * 1073741824.0 + .5); }
constexpr uint32_t k_seek = left_each(.98895027);   // e to the -1/90
constexpr uint32_t k_back = left_each(.98581582);   // e to the -1/70
constexpr uint32_t k_slow = left_each(.99680511);   // e to the -.0032
constexpr uint32_t k_stop = left_each(.96078944);   // e to the -.04
// and after some of them, with 16 bits after the point
int32_t left_after(uint32_t each, uint32_t ms) {
    uint64_t left = uint64_t(1) << 30, by = each;
    for (; ms != 0; ms >>= 1) {
        if (ms & 1u) left = left * by >> 30;
        by = by * by >> 30;
    }
    return int32_t((left + 8192) >> 14);
}
int32_t absolute(int32_t v) { return v < 0 ? -v : v; }
int64_t scaled(int64_t v, int32_t by) { return v * by / 65536; }
// past an end, it goes a third as far as the finger does
int64_t pulled(int64_t at, int64_t most) { return at < 0 ? at / 3 : at > most ? most + (at - most) / 3 : at; }
int64_t unpulled(int64_t at, int64_t most) { return at < 0 ? at * 3 : at > most ? most + (at - most) * 3 : at; }
// how far past an end
int64_t past(int64_t at, int64_t most) { return at < 0 ? at : at > most ? at - most : 0; }
// the nearest multiple, or the end if that's nearer
int32_t snapped(int32_t at, int32_t apart, int32_t most) {
    if (apart <= 0) return at;
    const int64_t near = (int64_t(at) + apart / 2) / apart * apart, off = near < at ? at - near : near - at;
    return near > most || most - at < off ? most : int32_t(near);
}
bool under_half(int64_t v) { return v < 128 && v > -128; }
}  // namespace

ticker::~ticker() {
    if (m_display != nullptr) m_display->stop(*this);
}

namespace helpers {
bool blinker::on_tick(uint32_t now) {
    bool seen = m_wanted && m_control.display() != nullptr;
    for (const control_base* c = &m_control; seen && c != nullptr; c = c->parent()) seen = c->visible();
    const bool on = !seen || (now - m_from) / period % 2 == 0;
    if (on != m_on) {
        m_on = on;
        m_on_change(m_control);
    }
    return seen;
}
void blinker::go() {
    display_base* const d = m_wanted && !ticking() ? m_control.display() : nullptr;
    if (d == nullptr) return;
    m_from = d->now();
    m_on = true;
    d->start(*this);
}
void blinker::restart() {
    const display_base* const d = m_control.display();
    if (d != nullptr) m_from = d->now();
    if (m_on) return;
    m_on = true;
    m_on_change(m_control);
}
}  // namespace helpers

scroll_area::scroll_area()
    : m_x(0), m_y(0), m_vx(0), m_vy(0), m_from_x(0), m_from_y(0), m_goal_x(0), m_goal_y(0), m_grabbed(0, 0), m_finger(0, 0), m_time(0), m_moved(0), m_shown(0), m_snap_x(0), m_snap_y(0), m_dragging(false), m_seeking(false), m_bar(false), m_flung_x(false), m_flung_y(false),
      m_across(true), m_down(true), m_drag_across(false), m_drag_down(false) {}
ssize32 scroll_area::scroll_dimensions() {
    int32_t w, h;
    content_dimensions(&w, &h);
    const ssize16 d = scrolled_control().dimensions();
    w -= d.width;
    h -= d.height;
    return ssize32(!m_across || w < 0 ? 0 : w, !m_down || h < 0 ? 0 : h);
}
void scroll_area::limits(int64_t* out_x, int64_t* out_y) {
    const ssize32 most = scroll_dimensions();
    *out_x = int64_t(most.width) * 256;
    *out_y = int64_t(most.height) * 256;
}
void scroll_area::begin(uint32_t now) {
    display_base* const d = scrolled_control().display();
    if (d == nullptr) return;
    if (!ticking()) {
        m_time = now;
        d->start(*this);
    }
    m_shown = now;
}
bool scroll_area::wants(bool across, int moved, bool room) {
    const ssize32 all = scroll_dimensions();
    const int32_t most = across ? all.width : all.height, at = across ? scroll_x() : scroll_y();
    if (most <= 0) return false;
    // (a finger going right shows what's to the left)
    return !room || (moved > 0 ? at > 0 : at < most);
}
void scroll_area::grab(spoint16 at, uint32_t now, bool across, bool down) {
    int64_t mx, my;
    limits(&mx, &my);
    m_from_x = unpulled(m_x, mx);
    m_from_y = unpulled(m_y, my);
    m_grabbed = m_finger = at;
    m_moved = now;
    m_vx = m_vy = 0;
    m_drag_across = across;
    m_drag_down = down;
    m_dragging = true;
    m_seeking = false;
    begin(now);
}
void scroll_area::drag(spoint16 at, uint32_t now) {
    // how fast it's going, mostly by the last few reads
    const int32_t t = now - m_moved < 1 ? 1 : now - m_moved > 10000 ? 10000 : int32_t(now - m_moved), part = t >= 40 ? 40 : t;
    const auto follow = [&](int32_t& v, int moved) { v += int32_t((int64_t(moved) * 65536 / t - v) * part / 40); };
    if (m_drag_across) follow(m_vx, int(m_finger.x) - at.x);
    if (m_drag_down) follow(m_vy, int(m_finger.y) - at.y);
    m_finger = at;
    m_moved = now;
    begin(now);
}
void scroll_area::let_go(uint32_t now, uint32_t seen) {
    if (!m_dragging) return;
    m_dragging = false;
    // It had stopped. (By when the finger was last seen: on a slow display it's a while before it's seen to be gone)
    if (seen - m_moved > 80) m_vx = m_vy = 0;
    // where it would stop: its speed times 1 / .0032
    const ssize32 most = scroll_dimensions();
    const auto rest = [](int64_t at, int32_t v, int32_t end) {
        const int64_t to = (at + int64_t(v) * 625 / 512 + 128) >> 8;
        return to < 0 ? 0 : to > end ? end : int32_t(to);
    };
    int32_t x = rest(m_x, m_vx, most.width), y = rest(m_y, m_vy, most.height);
    if (!settle(&x, &y)) return begin(now);
    scroll_to(x, y);
    const ssize16 d = scrolled_control().dimensions();
    m_flung_x = (m_goal_x > m_x ? m_goal_x - m_x : m_x - m_goal_x) > int64_t(d.width) * 256;
    m_flung_y = (m_goal_y > m_y ? m_goal_y - m_y : m_y - m_goal_y) > int64_t(d.height) * 256;
    on_settle();
}
bool scroll_area::settle(int32_t* x, int32_t* y) {
    if (m_snap_x == 0 && m_snap_y == 0) return false;
    const ssize32 most = scroll_dimensions();
    *x = snapped(*x, m_snap_x, most.width);
    *y = snapped(*y, m_snap_y, most.height);
    return true;
}
bool scroll_area::on_tick(uint32_t now) {
    const uint32_t t = now - m_time > 250 ? 250u : now - m_time;
    m_time = now;
    int64_t mx, my;
    limits(&mx, &my);
    const int32_t was_x = scroll_x(), was_y = scroll_y();
    bool going = true;
    if (m_dragging) {
        if (m_drag_across) m_x = pulled(m_from_x + (int64_t(m_grabbed.x) - m_finger.x) * 256, mx);
        if (m_drag_down) m_y = pulled(m_from_y + (int64_t(m_grabbed.y) - m_finger.y) * 256, my);
        m_shown = now;
    } else if (m_seeking) {
        if (m_goal_x > mx) m_goal_x = mx;
        if (m_goal_y > my) m_goal_y = my;
        const auto seek = [&](int64_t& at, int64_t goal, bool flung) {
            const int64_t off = goal - at;
            at = goal - scaled(off, left_after(flung && (off > 24 * 256 || off < -24 * 256) ? k_slow : k_seek, t));
        };
        seek(m_x, m_goal_x, m_flung_x);
        seek(m_y, m_goal_y, m_flung_y);
        if (under_half(m_goal_x - m_x) && under_half(m_goal_y - m_y)) {
            m_x = m_goal_x;
            m_y = m_goal_y;
            m_seeking = false;
        }
        m_shown = now;
    } else {
        going = false;
        const auto coast = [&](int64_t& at, int32_t& v, int64_t most) {
            if (v != 0) {
                // the distance that it goes as it slows, whatever the time between frames: v times (1 - left) / .0032, or / .04
                const bool in = past(at, most) == 0;
                const int32_t left = left_after(in ? k_slow : k_stop, t);
                at += int64_t(v) * (65536 - left) / 65536 * (in ? 625 : 50) / (2 * 256);
                v = int32_t(scaled(v, left));
                if (absolute(v) < 1311) v = 0;  // .02
            }
            const int64_t over = past(at, most);
            if (over != 0) {
                at -= under_half(over) ? over : over - scaled(over, left_after(k_back, t));
                if (absolute(v) > 65536) v = v < 0 ? -65536 : 65536;
                if (under_half(past(at, most)) && absolute(v) < 3277) {  // .05
                    at = at < 0 ? 0 : at > most ? most : at;
                    v = 0;
                }
            }
            going = going || v != 0 || past(at, most) != 0;
        };
        coast(m_x, m_vx, mx);
        coast(m_y, m_vy, my);
        if (going) m_shown = now;
    }
    const bool showing = going || now - m_shown < k_bar_time;
    if (was_x != scroll_x() || was_y != scroll_y() || showing != m_bar) {
        m_bar = showing;
        on_scroll();
    }
    return showing;
}
void scroll_area::content_changed() {
    if (m_dragging || ticking()) return;  // (the next tick does it)
    int64_t mx, my;
    limits(&mx, &my);
    const int64_t x = m_x < 0 ? 0 : m_x > mx ? mx : m_x, y = m_y < 0 ? 0 : m_y > my ? my : m_y;
    if (x == m_x && y == m_y) return;
    m_x = x;
    m_y = y;
    on_scroll();
}
void scroll_area::scroll_to(int32_t x, int32_t y, bool smooth) {
    if (m_dragging) return;
    int64_t mx, my;
    limits(&mx, &my);
    m_goal_x = x < 0 ? 0 : int64_t(x) * 256 > mx ? mx : int64_t(x) * 256;
    m_goal_y = y < 0 ? 0 : int64_t(y) * 256 > my ? my : int64_t(y) * 256;
    m_vx = m_vy = 0;
    m_flung_x = m_flung_y = false;
    display_base* const d = scrolled_control().display();
    if (smooth && d != nullptr) {
        m_seeking = true;
        begin(d->now());
        return;
    }
    m_seeking = false;
    if (m_x == m_goal_x && m_y == m_goal_y) return;
    m_x = m_goal_x;
    m_y = m_goal_y;
    on_scroll();
}
void scroll_area::scroll_to(const srect16& area, bool smooth) {
    const ssize16 d = scrolled_control().dimensions();
    // (from where it's going to, if it's on its way somewhere)
    const int32_t x = m_seeking ? int32_t(m_goal_x >> 8) : scroll_x(), y = m_seeking ? int32_t(m_goal_y >> 8) : scroll_y();
    // the start of it, if there isn't room for all of it
    const auto to = [](int32_t at, int32_t room, int32_t from, int32_t end) { return from < at || end - from + 1 > room ? from : end - room + 1 > at ? end - room + 1 : at; };
    int32_t tx = to(x, d.width, area.x1, area.x2), ty = to(y, d.height, area.y1, area.y2);
    // (to the place before it that it can rest at. If it's further on than that shows, it's the next)
    const auto onto = [](int32_t at, int32_t was, int32_t apart, int32_t room, int32_t end) {
        if (apart <= 0 || at == was || at < 0) return at;
        const int32_t before = at / apart * apart;
        return end - before < room ? before : before + apart;
    };
    tx = onto(tx, x, m_snap_x, d.width, area.x2 - area.x1 + 1 > d.width ? area.x1 : area.x2);
    ty = onto(ty, y, m_snap_y, d.height, area.y2 - area.y1 + 1 > d.height ? area.y1 : area.y2);
    if (tx != x || ty != y) scroll_to(tx, ty, smooth);
}
bool scroll_area::scroll_key(const event& e) {
    const ssize32 most = scroll_dimensions();
    const int32_t at = m_seeking ? int32_t(m_goal_y >> 8) : scroll_y(), high = scrolled_control().dimensions().height;
    const int32_t page = m_snap_y <= 0 ? high * 7 / 8 : high < m_snap_y ? m_snap_y : high / m_snap_y * m_snap_y;
    int32_t to = at;
    switch (e.key) {
        case key_code::page_up: to = at - page; break;
        case key_code::page_down: to = at + page; break;
        case key_code::home: to = 0; break;
        case key_code::end: to = most.height; break;
        default: return false;
    }
    to = to < 0 ? 0 : to > most.height ? most.height : to;
    if (to == at) return false;
    scroll_to(scroll_x(), to);
    return true;
}
bool scroll_area::bar(bool across, srect16* out_bar) {
    if (!m_bar) return false;
    const ssize32 all = scroll_dimensions();
    const int32_t most = across ? all.width : all.height;
    const ssize16 d = scrolled_control().dimensions();
    const int length = across ? d.width : d.height, side = across ? d.height : d.width;
    if (most <= 0 || length < 24 || side < 12) return false;
    const int thick = side < 200 ? 3 : side < 500 ? 4 : 6, room = length - 4;
    int size = int(int64_t(room) * length / (int64_t(length) + most));
    if (size < 12) size = 12;
    const int32_t at = across ? scroll_x() : scroll_y();
    // (it gets shorter past an end, rather than going off it)
    int from = int(int64_t(room - size) * at / most), to = from + size - 1;
    if (from < 0) from = 0, to = to < 5 ? 5 : to;
    if (to > room - 1) to = room - 1, from = from > room - 6 ? room - 6 : from;
    *out_bar = across ? srect16(int16_t(2 + from), int16_t(side - thick - 2), int16_t(2 + to), int16_t(side - 3)) : srect16(int16_t(side - thick - 2), int16_t(2 + from), int16_t(side - 3), int16_t(2 + to));
    return true;
}
}  // namespace uix
