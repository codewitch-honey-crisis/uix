#include <uix_display.hpp>
#include <uix_keyboard.hpp>

namespace uix {
namespace {
// what's on the first three rows of each page
const uint16_t k_page0[] = {'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', 'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', 'z', 'x', 'c', 'v', 'b', 'n', 'm'};
const uint16_t k_page1[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '@', '#', '$', '%', '&', '-', '+', '(', ')', '/', '*', '"', '\'', ':', ';', '!', '?'};
const uint16_t k_page2[] = {'[', ']', '{', '}', '<', '>', '^', '=', '_', '\\', '`', '~', '|', 0xB0, 0xB1, 0xA2, 0xA3, 0xA5, 0x20AC, 0xB5, '*', '"', '\'', ':', ';', '!', '?'};
constexpr uint32_t k_repeat_delay = 500, k_repeat_interval = 80, k_double_tap = 400;
}  // namespace

uix_result qwerty_layout::layout(const keyboard_state& state, const srect16& bounds, keyboard_key_callback callback, void* callback_state) const {
    if (callback == nullptr) return uix_result::invalid_argument;
    // four rows, 20 halves of a key across. The gaps are taken off the edges between them, so that they're all the same
    const int32_t x0 = bounds.x1 + margins.x1, y0 = bounds.y1 + margins.y1, w = bounds.x2 + 1 - margins.x2 - x0 + gap, h = bounds.y2 + 1 - margins.y2 - y0 + gap;
    const auto at = [&](int row, int from, int to) {
        return srect16(int16_t(x0 + w * from / 20), int16_t(y0 + h * row / 4), int16_t(x0 + w * to / 20 - gap - 1), int16_t(y0 + h * (row + 1) / 4 - gap - 1));
    };
    uix_result r = uix_result::success;
    const auto put = [&](const keyboard_key& k) {
        if (r == uix_result::success) r = callback(k, callback_state);
    };
    const bool letters = state.page != 1 && state.page != 2;
    const uint16_t* c = letters ? k_page0 : state.page == 1 ? k_page1 : k_page2;
    const auto row = [&](int which, int count, int from) {
        for (int i = 0; i < count; ++i, from += 2, ++c) put(keyboard_key(at(which, from, from + 2), letters && state.shifted() ? uint32_t(*c) - 32u : uint32_t(*c)));
    };
    row(0, 10, 0);
    if (letters) row(1, 9, 1);
    else row(1, 10, 0);
    if (letters) put(keyboard_key(at(2, 0, 3), keyboard_action::shift, 0, nullptr, keyboard_icon::shift));
    else put(keyboard_key(at(2, 0, 3), keyboard_action::page, uint8_t(3 - state.page), state.page == 1 ? "=\\<" : "?123"));
    row(2, 7, 3);
    put(keyboard_key(at(2, 17, 20), key_code::backspace, keyboard_icon::backspace, true));
    put(keyboard_key(at(3, 0, 3), keyboard_action::page, letters ? uint8_t(1) : uint8_t(0), letters ? "?123" : "ABC"));
    put(keyboard_key(at(3, 3, 5), uint32_t(',')));
    put(keyboard_key(at(3, 5, 15), uint32_t(' ')));
    put(keyboard_key(at(3, 15, 17), uint32_t('.')));
    put(keyboard_key(at(3, 17, 20), key_code::enter, keyboard_icon::enter));
    return r;
}

namespace helpers {
qwerty_layout keyboard_keys::qwerty;

keyboard_picture keyboard_picture::of(keyboard_icon icon, bool locked) {
    static const uint8_t shift_sizes[] = {8, 2, 0}, shift_off[] = {8, 0}, backspace_sizes[] = {6, 2, 2, 0}, enter_sizes[] = {3, 3, 0}, tab_sizes[] = {2, 3, 2, 0}, arrow_sizes[] = {2, 3, 0};
    static const int8_t shift[] = {8, 0, 15, 7, 11, 7, 11, 13, 5, 13, 5, 7, 1, 7, 8, 0, 5, 16, 11, 16};
    static const int8_t backspace[] = {5, 2, 17, 2, 17, 14, 5, 14, -1, 8, 5, 2, 8, 5, 13, 11, 13, 5, 8, 11};
    static const int8_t enter[] = {15, 3, 15, 9, 1, 9, 6, 4, 1, 9, 6, 14};
    static const int8_t tab[] = {0, 8, 12, 8, 8, 4, 12, 8, 8, 12, 16, 3, 16, 13};
    static const int8_t left[] = {15, 8, 1, 8, 6, 3, 1, 8, 6, 13}, right[] = {1, 8, 15, 8, 10, 3, 15, 8, 10, 13};
    static const int8_t up[] = {8, 15, 8, 1, 3, 6, 8, 1, 13, 6}, down[] = {8, 1, 8, 15, 3, 10, 8, 15, 13, 10};
    switch (icon) {
        case keyboard_icon::shift: return keyboard_picture{locked ? shift_sizes : shift_off, shift};
        case keyboard_icon::backspace: return keyboard_picture{backspace_sizes, backspace};
        case keyboard_icon::enter: return keyboard_picture{enter_sizes, enter};
        case keyboard_icon::tab: return keyboard_picture{tab_sizes, tab};
        case keyboard_icon::left: return keyboard_picture{arrow_sizes, left};
        case keyboard_icon::right: return keyboard_picture{arrow_sizes, right};
        case keyboard_icon::up: return keyboard_picture{arrow_sizes, up};
        case keyboard_icon::down: return keyboard_picture{arrow_sizes, down};
        default: return keyboard_picture{nullptr, nullptr};
    }
}

keyboard_keys::keyboard_keys(control_base& control)
    : m_control(control), m_layout(&qwerty), m_target(nullptr), m_device(nullptr), m_state{0, keyboard_shift::off, 0}, m_at(0), m_tapped(false), m_tap(0), m_repeating(none), m_next(0) {
    for (held_key& h : m_held) h = held_key{none, false};
}
void keyboard_keys::layout(const keyboard_layout& value) {
    m_layout = &value;
    m_at = 0;
    state(keyboard_state{0, keyboard_shift::off, 0});
}
void keyboard_keys::state(const keyboard_state& value) {
    if (value.page != m_state.page) {
        // (what's under a finger isn't what it was)
        for (held_key& h : m_held) h = held_key{none, true};
        m_repeating = none;
    }
    m_state = value;
    m_tapped = false;
    changed();
}
void keyboard_keys::changed() { m_control.invalidate(); }
bool keyboard_keys::find(uint8_t index, keyboard_key* out_key) const {
    bool found = false;
    each([&](const keyboard_key& k, uint8_t i) {
        if (i != index) return;
        *out_key = k;
        found = true;
    });
    return found;
}
bool keyboard_keys::pressed(uint8_t index) const {
    for (const held_key& h : m_held)
        if (h.index == index) return true;
    return false;
}
uint8_t keyboard_keys::nearest(const event& e) const {
    const spoint16 p = m_control.to_local(e.location);
    if (!m_control.hit(p)) return none;
    uint8_t best = none;
    int64_t least = 0;
    each([&](const keyboard_key& k, uint8_t i) {
        const srect16& r = k.bounds;
        if (r.x2 < r.x1 || r.y2 < r.y1) return;
        const int32_t x = p.x < r.x1 ? r.x1 - p.x : p.x > r.x2 ? p.x - r.x2 : 0, y = p.y < r.y1 ? r.y1 - p.y : p.y > r.y2 ? p.y - r.y2 : 0;
        const int64_t d = int64_t(x) * x + int64_t(y) * y;
        if (best != none && d >= least) return;
        best = i;
        least = d;
    });
    return best;
}
void keyboard_keys::invalidate(uint8_t index) {
    keyboard_key k;
    if (index == none || !find(index, &k)) return;
    const int a = shadow_reach(m_control.style(true)), b = shadow_reach(m_control.style()), c = shadow_reach(m_control.theme().normal);
    const int16_t far = int16_t(a > b ? (a > c ? a : c) : (b > c ? b : c));
    m_control.invalidate(k.bounds.inflate(far, far));
}
void keyboard_keys::hold(size_t contact, uint8_t index) {
    if (m_held[contact].index == index) return;
    const uint8_t was = m_held[contact].index;
    m_held[contact].index = index;
    invalidate(was);
    invalidate(index);
}
void keyboard_keys::send(const keyboard_key& key, uint32_t now, bool repeat) {
    display_base* const d = m_control.display();
    control_base* const to = m_target != nullptr ? m_target : d != nullptr ? d->focused() : nullptr;
    if (to == nullptr || to == &m_control || key.key == key_code::none) return;
    event e = {};
    e.type = event_type::key_press;
    e.target = to;
    e.device = m_device;
    e.time = now;
    e.key = key.key;
    e.character = key.character;
    e.modifiers = uint8_t(m_state.modifiers | (m_state.shifted() ? modifier_shift : modifier_none));
    e.repeat = repeat;
    const bool used = to->raise(e);
    // as a keyboard's would
    if (!used && d != nullptr && to->focused()) {
        switch (key.key) {
            case key_code::tab: (void)d->focus_next((e.modifiers & modifier_shift) != 0); return;
            case key_code::next: (void)d->focus_next(); return;
            case key_code::previous: (void)d->focus_next(true); return;
            case key_code::left: (void)d->focus_toward(-1, 0); return;
            case key_code::right: (void)d->focus_toward(1, 0); return;
            case key_code::up: (void)d->focus_toward(0, -1); return;
            case key_code::down: (void)d->focus_toward(0, 1); return;
            default: break;
        }
    }
    // (unless a handler's moved on)
    if (m_target != nullptr ? m_target != to : d == nullptr || d->focused() != to) return;
    e.type = event_type::key_release;
    e.repeat = false;
    (void)to->raise(e);
}
void keyboard_keys::act(uint8_t index, uint32_t now) {
    keyboard_key k;
    if (index == none || !find(index, &k)) return;
    const bool quick = m_tapped && now - m_tap < k_double_tap;
    m_tapped = false;
    switch (k.action) {
        case keyboard_action::key: {
            send(k, now, false);
            // (it was for one key)
            if (m_state.shift != keyboard_shift::once && m_state.modifiers == 0) return;
            if (m_state.shift == keyboard_shift::once) m_state.shift = keyboard_shift::off;
            m_state.modifiers = 0;
            break;
        }
        case keyboard_action::shift:
            if (m_state.shift == keyboard_shift::once && quick) {
                m_state.shift = keyboard_shift::locked;
            } else if (m_state.shift == keyboard_shift::off) {
                m_state.shift = keyboard_shift::once;
                m_tapped = true;
                m_tap = now;
            } else {
                m_state.shift = keyboard_shift::off;
            }
            break;
        case keyboard_action::page: return state(keyboard_state{k.value, keyboard_shift::off, m_state.modifiers});
        case keyboard_action::modifier: m_state.modifiers = uint8_t(m_state.modifiers ^ k.value); break;
    }
    changed();
}
bool keyboard_keys::on_tick(uint32_t now) {
    keyboard_key k;
    if (m_repeating == none || m_held[m_repeating].index == none || !find(m_held[m_repeating].index, &k)) return false;
    if (int32_t(now - m_next) < 0) return true;
    m_next = now + k_repeat_interval;
    send(k, now, true);
    return m_repeating != none;
}
// to the nearest key in a direction
bool keyboard_keys::toward(int across, int down) {
    keyboard_key from;
    if (!find(m_at, &from)) return false;
    uint8_t best = none;
    int32_t least = 0;
    const auto gap = [](int a1, int a2, int b1, int b2) { return b1 > a2 ? b1 - a2 : a1 > b2 ? a1 - b2 : 0; };
    each([&](const keyboard_key& k, uint8_t i) {
        if (i == m_at) return;
        const srect16 &a = from.bounds, &b = k.bounds;
        const int32_t dx = (int32_t(b.x1) + b.x2) - (int32_t(a.x1) + a.x2), dy = (int32_t(b.y1) + b.y2) - (int32_t(a.y1) + a.y2);
        const int32_t along = across != 0 ? gap(a.x1, a.x2, b.x1, b.x2) : gap(a.y1, a.y2, b.y1, b.y2), aside = across != 0 ? gap(a.y1, a.y2, b.y1, b.y2) : gap(a.x1, a.x2, b.x1, b.x2);
        if (dx * across + dy * down <= 0 || along == 0 || (across != 0 && aside > 0)) return;
        const int32_t off = across != 0 ? dy : dx, score = along * 8 + aside * 24 + (off < 0 ? -off : off);
        if (best != none && score >= least) return;
        best = i;
        least = score;
    });
    if (best == none) return false;
    const uint8_t was = m_at;
    m_at = best;
    invalidate(was);
    invalidate(best);
    return true;
}
bool keyboard_keys::on_event(const event& e) {
    if (e.target != &m_control) return false;
    m_device = e.device;
    if (e.type == event_type::key_press) {
        switch (e.key) {
            case key_code::left: return toward(-1, 0) || e.repeat;
            case key_code::right: return toward(1, 0) || e.repeat;
            case key_code::up: return toward(0, -1) || e.repeat;
            case key_code::down: return toward(0, 1) || e.repeat;
            default: break;
        }
        if (!e.activates()) return false;
        keyboard_key k;
        if (!find(m_at, &k)) m_at = 0;
        else if (!e.repeat || k.repeats) act(m_at, e.time);
        return true;
    }
    if (e.type == event_type::focus || e.type == event_type::blur) {
        changed();
        return false;
    }
    if (e.pointer == nullptr || e.contact >= UIX_CONTACTS) return false;
    const size_t c = e.contact;
    switch (e.type) {
        case event_type::press: {
            // a finger that's down already has done its typing, so that what's typed quickly is in order
            for (size_t i = 0; i < UIX_CONTACTS; ++i) {
                if (i == c || m_held[i].index == none || m_held[i].done) continue;
                m_held[i].done = true;
                act(m_held[i].index, e.time);
            }
            const uint8_t index = nearest(e);
            m_held[c] = held_key{none, false};
            hold(c, index);
            keyboard_key k;
            if (index == none || !find(index, &k)) return true;
            if (k.action == keyboard_action::shift || (k.action == keyboard_action::key && k.repeats)) {
                m_held[c].done = true;
                if (k.repeats) {
                    m_repeating = uint8_t(c);
                    m_next = e.time + k_repeat_delay;
                    if (m_control.display() != nullptr) m_control.display()->start(*this);
                }
                act(index, e.time);
            }
            return true;
        }
        case event_type::move:
            if (!m_held[c].done) hold(c, nearest(e));
            return true;
        case event_type::release:
        case event_type::cancel: {
            const held_key was = m_held[c];
            hold(c, none);
            m_held[c].done = false;
            if (m_repeating == c) m_repeating = none;
            if (e.type == event_type::release && !was.done) act(was.index, e.time);
            return true;
        }
        default: return false;
    }
}
}  // namespace helpers
}  // namespace uix
