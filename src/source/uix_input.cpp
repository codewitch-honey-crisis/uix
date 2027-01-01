#include <uix_display.hpp>
#include <uix_input.hpp>

namespace uix {
input::~input() {
    if (m_display != nullptr) m_display->remove(*this);
}

pointer_input::pointer_input(on_read_callback_type callback, void* state) : m_slots(), m_on_read(callback), m_on_read_state(state), m_release_delay(0), m_now(0), m_hover(nullptr), m_hover_location(0, 0) {}

pointer_input::~pointer_input() {
    if (display() != nullptr) display()->remove(*this);
}
void pointer_input::on_remove() {
    hover(nullptr);
    for (size_t i = 0; i < capacity; ++i) {
        capture(i, nullptr);
        m_slots[i].down = false;
        m_slots[i].target = nullptr;
    }
}

void pointer_input::send(size_t index, event_type type) {
    control_base* const target = m_slots[index].target;
    if (target == nullptr || m_slots[index].mute || m_slots[index].scrolling) return;
    event e = {};
    e.type = type;
    e.target = target;
    e.device = e.pointer = this;
    e.contact = uint8_t(index);
    e.location = m_slots[index].location;
    e.time = m_now;
    target->raise(e);
}
// The mouse is over something else
void pointer_input::hover(control_base* target) {
    if (target == m_hover) return;
    control_base* const was = m_hover;
    m_hover = target;
    event e = {};
    e.device = e.pointer = this;
    e.location = m_hover_location;
    e.time = m_now;
    if (was != nullptr) {
        was->m_hovered = false;
        was->invalidate();
        e.type = event_type::leave;
        e.target = was;
        was->raise(e);
    }
    // (unless a handler took it away)
    if (target == nullptr || m_hover != target) return;
    target->m_hovered = true;
    target->invalidate();
    e.type = event_type::enter;
    e.target = target;
    target->raise(e);
}
size_t pointer_input::count(const control_base& target) const {
    size_t n = 0;
    for (const slot& s : m_slots) n += s.down && s.target == &target;
    return n;
}
void pointer_input::capture(size_t contact, control_base* target) {
    if (contact >= capacity || !m_slots[contact].down || m_slots[contact].target == target) return;
    end_scroll(m_slots[contact]);
    send(contact, event_type::cancel);
    // (unless the handler's given it to something else)
    if (!m_slots[contact].down) return;
    m_slots[contact].target = target;
    m_slots[contact].taken = m_slots[contact].decided = true;
    m_slots[contact].mute = false;
}
void pointer_input::end_scroll(slot& s) {
    if (!s.scrolling) return;
    s.scrolling = false;
    scroll_area* const area = s.target != nullptr ? s.target->scrolled_area() : nullptr;
    if (area != nullptr) area->let_go(m_now, s.seen);
}
// Whether a contact that's moved has begun to scroll something that it's in
bool pointer_input::scroll(size_t index) {
    slot& s = m_slots[index];
    if (s.decided || s.target == nullptr) return false;
    const int dx = int(s.location.x) - s.from.x, dy = int(s.location.y) - s.from.y;
    const int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax < UIX_SCROLL_DISTANCE && ay < UIX_SCROLL_DISTANCE) return false;
    const bool across = ax > ay;
    // the innermost with somewhere to go, or else the innermost that can be pulled
    for (int pass = 0; pass < 2; ++pass)
        for (control_base* c = s.target; c != nullptr; c = c->parent()) {
            if (c->holds(across)) {
                s.decided = true;
                return false;
            }
            scroll_area* const area = c->scrolled_area();
            if (area == nullptr || area->m_dragging || !area->wants(across, across ? dx : dy, pass == 0)) continue;
            send(index, event_type::cancel);
            if (!s.down) return true;
            s.target = c;
            s.taken = s.decided = s.scrolling = true;
            area->grab(s.location, m_now, across, !across);
            return true;
        }
    return false;
}
void pointer_input::on_forget(control_base& target) {
    for (const control_base* c = m_hover; c != nullptr; c = c->parent())
        if (c == &target) {
            hover(nullptr);
            break;
        }
    for (size_t i = 0; i < capacity; ++i) {
        for (const control_base* c = m_slots[i].target; c != nullptr; c = c->parent()) {
            if (c != &target) continue;
            capture(i, nullptr);
            m_slots[i].target = nullptr;
            m_slots[i].scrolling = false;
            break;
        }
    }
}
void pointer_input::report(const pointer_data& data) {
    // which contact each point is: by its number, and otherwise the nearest pairs first
    int8_t from[UIX_CONTACTS];  // point to contact
    uint32_t used = 0;
    const size_t count = data.count < capacity ? data.count : capacity;
    for (size_t p = 0; p < count; ++p) {
        from[p] = -1;
        if (data.points[p].id < 0) continue;
        for (size_t i = 0; i < capacity; ++i) {
            if (!m_slots[i].down || (used >> i & 1u) || m_slots[i].id != data.points[p].id) continue;
            from[p] = int8_t(i);
            used |= uint32_t(1) << i;
            break;
        }
    }
    for (;;) {
        int64_t least = -1;
        size_t point = 0, contact = 0;
        for (size_t p = 0; p < count; ++p) {
            if (from[p] >= 0 || data.points[p].id >= 0) continue;
            for (size_t i = 0; i < capacity; ++i) {
                if (!m_slots[i].down || (used >> i & 1u) || m_slots[i].id >= 0) continue;
                const int64_t dx = int32_t(data.points[p].location.x) - m_slots[i].location.x, dy = int32_t(data.points[p].location.y) - m_slots[i].location.y;
                const int64_t d = dx * dx + dy * dy;
                if (least >= 0 && d >= least) continue;
                least = d;
                point = p;
                contact = i;
            }
        }
        if (least < 0) break;
        from[point] = int8_t(contact);
        used |= uint32_t(1) << contact;
    }
    // The ones that are gone, first, so that there's room for new ones
    uint32_t gone = 0;
    for (size_t i = 0; i < capacity; ++i)
        if (m_slots[i].down && !(used >> i & 1u) && (m_release_delay == 0 || m_now - m_slots[i].seen >= m_release_delay)) gone |= uint32_t(1) << i;
    for (size_t i = 0; i < capacity; ++i) {
        if (!(gone >> i & 1u)) continue;
        control_base* const target = m_slots[i].target;
        m_slots[i].down = false;
        if (m_slots[i].scrolling) {
            end_scroll(m_slots[i]);
            m_slots[i].target = nullptr;
            continue;
        }
        send(i, event_type::release);
        // a click's the last of its contacts lifted inside of it
        if (!m_slots[i].taken && target != nullptr && m_slots[i].target == target && this->count(*target) == 0 && target->hit(target->to_local(m_slots[i].location))) send(i, event_type::click);
        m_slots[i].target = nullptr;
    }
    for (size_t p = 0; p < count; ++p) {
        const spoint16 at = data.points[p].location;
        if (from[p] >= 0) {
            slot& s = m_slots[from[p]];
            s.seen = m_now;
            if (s.location.x == at.x && s.location.y == at.y) continue;
            s.location = at;
            if (!s.down) continue;
            scroll_area* const area = s.scrolling && s.target != nullptr ? s.target->scrolled_area() : nullptr;
            if (area != nullptr) area->drag(at, m_now);
            else if (!scroll(size_t(from[p]))) send(size_t(from[p]), event_type::move);
            continue;
        }
        size_t i = 0;
        while (i < capacity && m_slots[i].down) ++i;
        if (i == capacity || display() == nullptr) continue;
        control_base* const target = display()->control_at(at);
        // (it's nobody's if what's there can't be used, even if it can be before it's lifted)
        m_slots[i] = slot{target, at, m_now, data.points[p].id, at, true, target != nullptr && !target->enabled(), false, false, false};
        // touching something that's still going stops it, and does nothing else
        for (control_base* c = target; c != nullptr; c = c->parent()) {
            scroll_area* const area = c->scrolled_area();
            if (area == nullptr || !area->moving()) continue;
            m_slots[i].target = c;
            m_slots[i].taken = m_slots[i].decided = m_slots[i].scrolling = true;
            area->grab(at, m_now, true, true);
            break;
        }
        // what's touched has the focus, but it doesn't look any different for it
        if (!m_slots[i].scrolling) {
            display()->show_focus(false);
            for (control_base* c = target; c != nullptr; c = c->parent())
                if (c->focusable() && display()->focus(c, false)) break;
            if (!m_slots[i].down) continue;  // (a handler took it away)
        }
        send(i, event_type::press);
    }
    // (while it's pressing something, it's over nothing else)
    if (!data.hovering) return hover(nullptr);
    m_hover_location = data.hover_location;
    if (!on_active() && display() != nullptr) hover(display()->control_at(data.hover_location));
}
void pointer_input::on_update(uint32_t now) {
    m_now = now;
    if (m_on_read == nullptr) return;
    for (int i = 0; i < UIX_INPUT_READS; ++i) {
        pointer_data data;
        data.count = 0;
        data.hovering = false;
        data.more = false;
        m_on_read(data, m_on_read_state);
        report(data);
        if (!data.more || display() == nullptr) break;
    }
}

// ---- keys ----
key_source::~key_source() {
    if (display() != nullptr) display()->remove(*this);
}
bool key_source::send(key_code key, uint32_t character, uint8_t modifiers, bool down, bool moves) {
    if (key == key_code::none || display() == nullptr) return false;
    event e = {};
    e.type = down ? event_type::key_press : event_type::key_release;
    e.device = this;
    e.time = m_now;
    e.key = key;
    e.character = character;
    e.modifiers = modifiers;
    if (down) {
        // (a driver may repeat them itself)
        e.repeat = key == m_key && character == m_character;
        m_key = key;
        m_character = character;
        m_modifiers = modifiers;
        m_next_repeat = m_now + (e.repeat ? m_interval : m_delay);
    } else if (key == m_key && (key != key_code::character || character == m_character || character == 0)) {
        m_key = key_code::none;
    }
    return display()->key(e, moves);
}
void key_source::repeat_keys(uint32_t now) {
    m_now = now;
    // one at a time, however long it's been: a slow display mustn't run on after the key's let go of
    if (m_key == key_code::none || m_delay == 0 || int32_t(now - m_next_repeat) < 0) return;
    (void)send(m_key, m_character, m_modifiers, true);
}
void key_input::on_update(uint32_t now) {
    if (m_on_read == nullptr) return repeat_keys(now);
    bool first = true;
    for (int i = 0; i < UIX_INPUT_READS; ++i) {
        key_data data;
        data.count = 0;
        data.more = false;
        m_on_read(data, m_on_read_state);
        // (a key that's just come up doesn't repeat again first)
        if (first && data.count == 0) repeat_keys(now);
        if (first && data.count != 0) set_now(now);
        first = false;
        for (size_t k = 0; k < data.count && k < key_data::capacity; ++k) {
            const key_data::change& c = data.changes[k];
            (void)send(c.key, c.character, c.modifiers, c.down);
        }
        if (!data.more || display() == nullptr) break;
    }
}
void joypad_input::on_update(uint32_t now) {
    static constexpr key_code keys[16] = {key_code::left,     key_code::right, key_code::up,     key_code::down,   key_code::enter,  key_code::escape, key_code::pad_x,     key_code::pad_y,
                                          key_code::previous, key_code::next,  key_code::pad_l2, key_code::pad_r2, key_code::pad_l3, key_code::pad_r3, key_code::pad_start, key_code::pad_select};
    if (m_on_read == nullptr) return;
    m_data = joypad_data{};
    m_on_read(m_data, m_on_read_state);
    uint32_t held = m_data.buttons & 0xFFFFu;
    if (m_threshold > 0) {
        for (int a = 0; a < 2; ++a) {
            const int32_t v = m_data.axes[a], other = m_data.axes[1 - a], off = v < 0 ? -v : v, across = other < 0 ? -other : other;
            const uint32_t button = (a == 0 ? uint32_t(pad_left) : uint32_t(pad_up)) << (v > 0 ? 1 : 0);
            // (one way at a time: the way that it's furthest)
            const bool was = (m_keys & button) != 0;
            if (off >= (was ? m_threshold * 3 / 4 : int32_t(m_threshold)) && (off > across || (off == across && a == 0))) held |= button;
        }
    }
    const uint32_t changed = held ^ m_keys;
    if (changed == 0) return repeat_keys(now);
    set_now(now);
    m_keys = held;
    // what's come up first
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < 16; ++i)
            if ((changed >> i & 1u) && (held >> i & 1u) == uint32_t(pass)) send(keys[i], 0, modifier_none, pass != 0);
}

// ---- encoders ----
void encoder_input::tap(key_code key, bool moves, bool* out_used) {
    const bool used = send(key, 0, 0, true, moves);
    if (out_used != nullptr) *out_used = used;
    (void)send(key, 0, 0, false);
}
void encoder_input::turn(bool more) {
    control_base* const at = display()->focused();
    edit_keys keys;
    if (at != nullptr && at->editing() && at->editable(&keys)) tap(more ? keys.more : keys.less, false, nullptr);
    else tap(more ? key_code::next : key_code::previous, true, nullptr);
}
void encoder_input::press() {
    control_base* const at = display()->focused();
    if (at == nullptr) {
        display()->show_focus(true);
        (void)display()->focus_next();
        return;
    }
    edit_keys keys;
    if (at->editing() && at->editable(&keys)) {
        bool used = false;
        if (keys.press != key_code::none) tap(keys.press, false, &used);
        // (unless the press took the focus away, and then it may be gone)
        if (display() != nullptr && display()->focused() == at && !(keys.stays && used)) (void)at->editing(false);
        return;
    }
    if (at->editing(true)) return;
    m_entered = true;
    (void)send(key_code::enter, 0, 0, true);
    // what it opened, to choose from
    control_base* const now = display() != nullptr ? display()->focused() : nullptr;
    if (now != nullptr && now != at && now->editing(true)) m_opened = now;
}
void encoder_input::back() {
    control_base* const at = display()->focused();
    if (at != nullptr && at->editing() && at != m_opened) (void)at->editing(false);
    else tap(key_code::escape, true, nullptr);
}
void encoder_input::on_update(uint32_t now) {
    set_now(now);
    if (m_on_read == nullptr) return;
    encoder_data data = {};
    m_on_read(data, m_on_read_state);
    const auto release = [&]() {
        if (!m_entered) return;
        m_entered = false;
        (void)send(key_code::enter, 0, 0, false);
    };
    // (a press that was sent when it was let go of is one that's been seen by now)
    if (m_hold_delay != 0) release();
    for (int i = data.turned < 0 ? -int(data.turned) : data.turned; i > 0 && display() != nullptr; --i) turn(data.turned > 0);
    if (display() == nullptr) return;
    if (data.pressed && !m_down) {
        m_down = true;
        m_held = false;
        m_since = now;
        if (m_hold_delay == 0) press();
    } else if (data.pressed && !m_held && m_hold_delay != 0 && now - m_since >= m_hold_delay) {
        m_held = true;
        back();
    } else if (!data.pressed && m_down) {
        m_down = false;
        if (m_hold_delay == 0) release();
        else if (!m_held) press();
    }
}
void encoder_input::on_remove() {
    key_source::on_remove();
    m_opened = nullptr;
    m_down = m_held = m_entered = false;
}

// ---- the focus ----
namespace {
bool usable(const control_base& c) { return c.visible() && c.enabled(); }
srect16 on_display(const control_base& c) {
    const spoint16 zero = c.to_local(spoint16(0, 0));
    const ssize16 d = c.dimensions();
    return srect16(int16_t(-zero.x), int16_t(-zero.y), int16_t(d.width - 1 - zero.x), int16_t(d.height - 1 - zero.y));
}
int gap(int a1, int a2, int b1, int b2) { return b1 > a2 ? b1 - a2 : a1 > b2 ? a1 - b2 : 0; }
}  // namespace
// Goes over what can have the focus, from the back to the front
template <typename Visit>
void container_base::each_focusable(control_base& c, const Visit& visit) {
    if (!usable(c)) return;
    if (c.m_focusable && c.dimensions().width > 0 && c.dimensions().height > 0) visit(c);
    const container_base* const in = c.container();
    for (control_base* i = in != nullptr ? in->m_first : nullptr; i != nullptr; i = i->m_next) each_focusable(*i, visit);
}
void display_base::show_focus(bool value) {
    m_keys_used = value;
    if (m_focus == nullptr || m_focus->m_focus_shown == value) return;
    m_focus->m_focus_shown = value;
    m_focus->invalidate();
    if (!value) (void)m_focus->editing(false);
}
bool display_base::focus(control_base* value, bool reveal) {
    if (value == m_focus) return true;
    if (value != nullptr) {
        if (!value->m_focusable || value->display() != this) return false;
        for (const control_base* c = value; c != nullptr; c = c->m_parent)
            if (!usable(*c)) return false;
    }
    control_base* const was = m_focus;
    m_focus = value;
    event e = {};
    e.time = now();
    if (was != nullptr) {
        was->m_focused = was->m_focus_shown = false;
        was->invalidate();
        (void)was->editing(false);
        e.type = event_type::blur;
        e.target = was;
        was->raise(e);
    }
    // (unless a handler's moved it already)
    if (value == nullptr || m_focus != value) return true;
    value->m_focused = true;
    value->m_focus_shown = m_keys_used;
    value->invalidate();
    // to where it can be seen, in each thing that scrolls that it's in
    srect16 at(spoint16(0, 0), value->dimensions());
    for (control_base* c = value; reveal && c->m_parent != nullptr; c = c->m_parent) {
        at = at.offset(c->m_bounds.x1, c->m_bounds.y1);
        scroll_area* const area = c->m_parent->scrolled_area();
        if (area != nullptr) area->scroll_to(at);
        const spoint16 off = c->m_parent->container()->m_offset;
        at = at.offset(int16_t(-off.x), int16_t(-off.y));
    }
    e.type = event_type::focus;
    e.target = value;
    value->raise(e);
    return true;
}
// What the focus moves about in: the last thing that's shown over everything and keeps it, or else all of it
control_base* display_base::scope() const {
    control_base* in = m_root;
    for (control_base* c = m_root_container != nullptr ? m_root_container->m_first : nullptr; c != nullptr; c = c->m_next)
        if (c->m_visible && c->modal()) in = c;
    return in;
}
bool display_base::focus_again(const control_base* value) {
    control_base* found = nullptr;
    if (value != nullptr && m_root != nullptr) container_base::each_focusable(*m_root, [&](control_base& c) { found = &c == value ? &c : found; });
    return found != nullptr && focus(found);
}
bool display_base::show_over(control_base& popup) {
    if (m_root == nullptr || &popup == m_root) return false;
    popup.bounds(srect16(m_root_container->m_offset, m_root->dimensions()));
    m_root_container->link(*m_root, popup);
    return popup.m_parent == m_root;
}
bool display_base::focus_next(bool backward) {
    if (m_root == nullptr) return false;
    control_base *first = nullptr, *last = nullptr, *before = nullptr, *after = nullptr;
    bool passed = false;
    container_base::each_focusable(*scope(), [&](control_base& c) {
        if (first == nullptr) first = &c;
        if (&c == m_focus) passed = true;
        else if (!passed) before = &c;
        else if (after == nullptr) after = &c;
        last = &c;
    });
    control_base* const to = m_focus == nullptr ? (backward ? last : first) : backward ? (before != nullptr ? before : last) : (after != nullptr ? after : first);
    return to != nullptr && focus(to);
}
bool display_base::focus_toward(int across, int down) {
    if (m_root == nullptr) return false;
    if (m_focus == nullptr) return focus_next();
    const srect16 from = on_display(*m_focus);
    control_base* best = nullptr;
    int32_t least = 0;
    container_base::each_focusable(*scope(), [&](control_base& c) {
        if (&c == m_focus) return;
        const srect16 r = on_display(c);
        // (twice the distance between their middles)
        const int32_t dx = (int32_t(r.x1) + r.x2) - (int32_t(from.x1) + from.x2), dy = (int32_t(r.y1) + r.y2) - (int32_t(from.y1) + from.y2);
        if (dx * across + dy * down <= 0) return;
        const int32_t along = across != 0 ? gap(from.x1, from.x2, r.x1, r.x2) : gap(from.y1, from.y2, r.y1, r.y2);
        const int32_t aside = across != 0 ? gap(from.y1, from.y2, r.y1, r.y2) : gap(from.x1, from.x2, r.x1, r.x2);
        // beside it, more than that way from it
        if (along == 0 && aside > 0) return;
        const int32_t off = across != 0 ? dy : dx, score = along * 8 + aside * 24 + (off < 0 ? -off : off);
        if (best != nullptr && score >= least) return;
        best = &c;
        least = score;
    });
    return best != nullptr && focus(best);
}
bool display_base::key(event& e, bool moves) {
    e.target = m_focus != nullptr ? m_focus : scope();
    if (e.target == nullptr) return false;
    if (e.type == event_type::key_press) show_focus(true);
    if (e.target->raise(e)) return true;
    if (!moves || e.type != event_type::key_press) return false;
    switch (e.key) {
        case key_code::tab: (void)focus_next((e.modifiers & modifier_shift) != 0); break;
        case key_code::next: (void)focus_next(); break;
        case key_code::previous: (void)focus_next(true); break;
        case key_code::left: (void)focus_toward(-1, 0); break;
        case key_code::right: (void)focus_toward(1, 0); break;
        case key_code::up: (void)focus_toward(0, -1); break;
        case key_code::down: (void)focus_toward(0, 1); break;
        default: break;
    }
    return false;
}
}  // namespace uix
