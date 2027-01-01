#include <uix_display.hpp>

namespace uix {
namespace {
uint16_t gcd(uint16_t a, uint16_t b) {
    while (b != 0) {
        const uint16_t r = uint16_t(a % b);
        a = b;
        b = r;
    }
    return a;
}
}  // namespace

display_base::display_base(size16 dimensions, uint8_t bits)
    : m_dimensions(dimensions),
      m_align(uint16_t(bits < 8 ? 8 / bits : 1), 1),
      m_root(nullptr),
      m_root_container(nullptr),
      m_inputs(nullptr),
      m_tickers(nullptr),
      m_on_clock(nullptr),
      m_on_clock_state(nullptr),
      m_updating(false),
      m_focus(nullptr),
      m_keys_used(false),
      m_mode(update_mode::partial),
      m_bits(bits),
      m_count(0),
      m_buffers(),
      m_buffer_size(0),
      m_slice(16384),
      m_on_flush(nullptr),
      m_on_flush_state(nullptr),
      m_on_poll(nullptr),
      m_on_poll_state(nullptr),
      m_pending(),
      m_stale(),
      m_queue(),
      m_queue_size(0),
      m_started(0),
      m_finished(0),
      m_active(-1),
      m_shown(-1),
      m_last(0),
      m_in_frame(false),
      m_target(0),
      m_index(0),
      m_changed(),
      m_drawn(),
      m_x(0),
      m_y(0),
      m_tw(0),
      m_th(0) {}

display_base::~display_base() {
    for (input* i = m_inputs; i != nullptr;) {
        input* const next = i->m_next;
        i->m_display = nullptr;
        i->m_next = nullptr;
        i = next;
    }
    while (m_tickers != nullptr) stop(*m_tickers);
    if (m_focus != nullptr) m_focus->m_focused = m_focus->m_focus_shown = m_focus->m_editing = false;
    if (m_root_container != nullptr) m_root_container->m_display = nullptr;
}
void display_base::start(ticker& value) {
    if (value.m_display == this) return;
    if (value.m_display != nullptr) value.m_display->stop(value);
    value.m_display = this;
    value.m_next = m_tickers;
    m_tickers = &value;
}
void display_base::stop(ticker& value) {
    for (ticker** p = &m_tickers; *p != nullptr; p = &(*p)->m_next) {
        if (*p != &value) continue;
        *p = value.m_next;
        value.m_next = nullptr;
        value.m_display = nullptr;
        break;
    }
}
void display_base::tick() {
    if (m_tickers == nullptr) return;
    const uint32_t time = now();
    for (ticker* t = m_tickers; t != nullptr;) {
        ticker* const next = t->m_next;
        if (!t->on_tick(time)) stop(*t);
        t = next;
    }
}
void display_base::add(input& value) {
    if (value.m_display == this) return;
    if (value.m_display != nullptr) value.m_display->remove(value);
    value.m_display = this;
    input** p = &m_inputs;
    while (*p != nullptr) p = &(*p)->m_next;
    *p = &value;
}
void display_base::remove(input& value) {
    for (input** p = &m_inputs; *p != nullptr; p = &(*p)->m_next) {
        if (*p != &value) continue;
        value.on_remove();
        *p = value.m_next;
        value.m_next = nullptr;
        value.m_display = nullptr;
        break;
    }
}
bool display_base::pointer_down() const {
    for (const input* i = m_inputs; i != nullptr; i = i->m_next)
        if (i->on_active()) return true;
    return false;
}
void display_base::forget(control_base& target) {
    for (input* i = m_inputs; i != nullptr; i = i->m_next) i->on_forget(target);
    for (const control_base* c = m_focus; c != nullptr; c = c->m_parent)
        if (c == &target) {
            (void)focus(nullptr);
            break;
        }
}
void display_base::read_inputs() {
    if (m_inputs == nullptr) return;
    const uint32_t time = now();
    for (input* i = m_inputs; i != nullptr;) {
        input* const next = i->m_next;  // (a handler can take it off)
        i->on_update(time);
        i = next;
    }
}
void display_base::root(control_base* value, container_base* container) {
    if (value == m_root) return;
    if (m_root != nullptr) forget(*m_root);
    if (m_root_container != nullptr) m_root_container->m_display = nullptr;
    // (it may be another display's)
    if (container != nullptr && container->m_display != nullptr) container->m_display->root(nullptr, nullptr);
    m_root = value;
    m_root_container = container;
    if (value != nullptr) {
        container->m_display = this;
        value->bounds(srect16(bounds()));
    }
    invalidate();
}

// takes everything back to the start, with all of it to draw
void display_base::restart() {
    m_in_frame = false;
    m_shown = -1;
    m_last = uint8_t(m_count - 1);
    m_pending.clear();
    for (dirty_rects& s : m_stale) s.clear();
    invalidate();
}
uix_result display_base::buffers(update_mode mode, size_t size, void* buffer1, void* buffer2, void* buffer3) {
    settle();
    if (sending() || m_queue_size != 0) return uix_result::invalid_state;
    if (buffer1 == nullptr || (buffer3 != nullptr && buffer2 == nullptr)) return uix_result::invalid_argument;
    const uint32_t least = mode == update_mode::direct ? bytes(m_dimensions.width, m_dimensions.height) : bytes(m_align.width, m_align.height);
    if (size < least) return uix_result::out_of_memory;
    m_mode = mode;
    m_buffer_size = size;
    m_buffers[0] = buffer1;
    m_buffers[1] = buffer2;
    m_buffers[2] = buffer3;
    m_count = buffer3 != nullptr ? 3 : buffer2 != nullptr ? 2 : 1;
    restart();
    return uix_result::success;
}
uix_result display_base::dimensions(size16 value) {
    settle();
    if (sending() || m_queue_size != 0) return uix_result::invalid_state;
    if (value.width == 0 || value.height == 0) return uix_result::invalid_argument;
    const size16 was = m_dimensions;
    m_dimensions = value;
    if (m_count != 0) {
        if (m_mode == update_mode::direct && m_buffer_size < bytes(value.width, value.height)) {
            m_dimensions = was;
            return uix_result::out_of_memory;
        }
        restart();
    }
    if (m_root != nullptr) m_root->bounds(srect16(bounds()));
    return uix_result::success;
}
uix_result display_base::alignment(size16 value) {
    settle();
    if (sending() || m_queue_size != 0) return uix_result::invalid_state;
    if (value.width == 0 || value.height == 0) return uix_result::invalid_argument;
    // whole bytes across, whatever's asked for
    const uint16_t byte = uint16_t(m_bits < 8 ? 8 / m_bits : 1);
    value.width = uint16_t(value.width / gcd(value.width, byte) * byte);
    if (m_count != 0 && m_mode == update_mode::partial && m_buffer_size < bytes(value.width, value.height)) return uix_result::out_of_memory;
    m_align = value;
    if (m_count != 0) restart();
    return uix_result::success;
}

rect16 display_base::snap(const rect16& r) const {
    const uint32_t w = m_align.width, h = m_align.height;
    const uint32_t x2 = (r.x2 / w + 1u) * w - 1u, y2 = (r.y2 / h + 1u) * h - 1u;
    return rect16(uint16_t(r.x1 - r.x1 % w), uint16_t(r.y1 - r.y1 % h), uint16_t(x2 < m_dimensions.width ? x2 : m_dimensions.width - 1u),
                  uint16_t(y2 < m_dimensions.height ? y2 : m_dimensions.height - 1u));
}
void display_base::invalidate(const srect16& area) {
    srect16 r = area.normalize();
    const int32_t w = m_dimensions.width, h = m_dimensions.height;
    if (r.x2 < 0 || r.y2 < 0 || r.x1 >= w || r.y1 >= h) return;
    if (r.x1 < 0) r.x1 = 0;
    if (r.y1 < 0) r.y1 = 0;
    if (r.x2 >= w) r.x2 = int16_t(w - 1);
    if (r.y2 >= h) r.y2 = int16_t(h - 1);
    m_pending.add(snap(rect16(r)));
}

// takes in what the panel has finished since the last time
void display_base::settle() {
    if (m_active < 0) return;
    if (sending() && m_on_poll != nullptr && m_on_poll(m_on_poll_state)) flush_complete();
    if (sending()) return;
    if (m_mode == update_mode::direct) m_shown = m_active;
    m_active = -1;
}
// A buffer that can be drawn in, or -1. The panel has the one that it's being sent and, in
// direct mode, the one it's showing until the next one takes its place
int display_base::free_buffer() const {
    for (int k = 1; k <= m_count; ++k) {
        const int i = (m_last + k) % m_count;
        if (i == m_active) continue;
        if (m_mode == update_mode::direct && m_count > 1 && i == m_shown) continue;
        bool waiting = false;
        for (int q = 0; q < m_queue_size; ++q) waiting = waiting || m_queue[q].buffer == i;
        if (!waiting) return i;
    }
    return -1;
}
// sends the first flush that's waiting
void display_base::start() {
    const flush_info info = m_queue[0];
    --m_queue_size;
    for (int i = 0; i < m_queue_size; ++i) m_queue[i] = m_queue[i + 1];
    m_active = int8_t(info.buffer);
    // (first, as it can be done before the callback returns)
    ++m_started;
    m_on_flush(info, m_on_flush_state);
    settle();
}
bool display_base::begin_frame() {
    if (m_mode == update_mode::direct) {
        const int b = free_buffer();
        if (b < 0) return false;
        m_target = uint8_t(b);
        for (int i = 0; i < m_count; ++i) m_stale[i].add(m_pending);
        (void)m_stale[b].bounds(&m_drawn);
    } else {
        m_stale[0] = m_pending;
    }
    (void)m_pending.bounds(&m_changed);
    m_pending.clear();
    m_in_frame = true;
    m_index = 0;
    m_tw = 0;
    return true;
}
// the next piece of the frame to draw. False after the last one
bool display_base::next_tile(bool full, rect16* out_tile) {
    const dirty_rects& f = frame();
    if (m_index >= f.size()) return false;
    const rect16& r = f[m_index];
    const uint32_t w = uint32_t(r.x2 - r.x1) + 1u, h = uint32_t(r.y2 - r.y1) + 1u;
    if (m_tw == 0) {
        m_x = r.x1;
        m_y = r.y1;
    }
    if (m_tw == 0 || m_mode == update_mode::direct) {
        // as many rows as there's room for, or as few columns as leave room for one
        uint32_t room = 0xFFFFFFFFu;
        if (m_mode == update_mode::partial) room = uint32_t(m_buffer_size) * 8u / m_bits;
        else if (!full && m_slice != 0) room = m_slice;
        uint32_t rows = room / w;
        rows -= rows % m_align.height;
        if (rows == 0 && m_mode == update_mode::direct) rows = m_align.height;
        if (rows != 0) {
            m_tw = uint16_t(w);
            m_th = uint16_t(rows < h ? rows : h);
        } else {
            uint32_t columns = room / m_align.height;
            columns -= columns % m_align.width;
            m_tw = uint16_t(columns < w ? columns : w);
            m_th = uint16_t(m_align.height < h ? m_align.height : h);
        }
    }
    const uint32_t x2 = uint32_t(m_x) + m_tw - 1u, y2 = uint32_t(m_y) + m_th - 1u;
    *out_tile = rect16(m_x, m_y, uint16_t(x2 < r.x2 ? x2 : r.x2), uint16_t(y2 < r.y2 ? y2 : r.y2));
    if (out_tile->x2 < r.x2) {
        m_x = uint16_t(out_tile->x2 + 1);
    } else {
        m_x = r.x1;
        if (out_tile->y2 < r.y2) {
            m_y = uint16_t(out_tile->y2 + 1);
        } else {
            ++m_index;
            m_tw = 0;
        }
    }
    return true;
}
// Does one thing: starts a flush that was waiting, or draws a tile. False if there's nothing
// to do, or nothing that can be done yet
bool display_base::step(bool full, bool* may_begin) {
    settle();
    if (m_queue_size != 0 && !sending()) {
        start();
        return true;
    }
    if (!m_in_frame) {
        if (!*may_begin || m_pending.empty() || !begin_frame()) return false;
        *may_begin = false;
    }
    int b = m_target;
    if (m_mode == update_mode::partial) {
        b = free_buffer();
        if (b < 0) return false;
    }
    rect16 tile;
    if (!next_tile(full, &tile)) return false;  // (a frame has at least one)
    const bool last = m_index >= frame().size();
    paint(m_buffers[b], m_mode == update_mode::partial ? tile : bounds(), tile);
    if (m_mode == update_mode::direct) {
        if (!last) return true;
        m_stale[m_target].clear();
    }
    if (last) m_in_frame = false;
    m_last = uint8_t(b);
    flush_info info;
    info.bounds = m_mode == update_mode::partial ? tile : m_changed;
    info.drawn = m_mode == update_mode::partial ? tile : m_drawn;
    info.data = m_buffers[b];
    info.buffer = uint8_t(b);
    info.last = last;
    m_queue[m_queue_size++] = info;
    settle();
    if (!sending()) start();
    return true;
}
uix_result display_base::update(bool full) {
    if (m_count == 0 || m_on_flush == nullptr) return uix_result::invalid_state;
    if (m_updating) return uix_result::success;
    m_updating = true;
    read_inputs();
    // (between frames, so that the parts of one are all of the same moment)
    if (!m_in_frame) tick();
    // one frame at most. (What's invalidated in it is for the next, so this comes to an end
    // even if a control invalidates itself every time it's painted)
    bool may_begin = true;
    while (step(full, &may_begin) && full) {
    }
    m_updating = false;
    return uix_result::success;
}
update_state display_base::state() const {
    if (!dirty()) return m_tickers != nullptr ? update_state::busy : update_state::idle;
    if (m_queue_size != 0 && !sending()) return update_state::busy;
    if (m_in_frame && m_mode == update_mode::direct) return update_state::busy;
    if (free_buffer() >= 0) return update_state::busy;
    // (the panel may have finished since: the buffers are only looked at by update())
    return sending() ? update_state::waiting : update_state::busy;
}
}  // namespace uix
