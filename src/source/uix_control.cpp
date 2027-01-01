#include <uix_display.hpp>

namespace uix {
control_base::~control_base() {
    if (m_parent == nullptr) return;
    // (there's no telling it about it: what was made from this is gone already)
    m_on_event = nullptr;
    m_parent->container()->unlink(*this);
}
// its top left, on what it's in
spoint16 control_base::origin() const {
    const container_base* const in = m_parent != nullptr ? m_parent->container() : nullptr;
    return in == nullptr ? m_bounds.point1() : spoint16(int16_t(m_bounds.x1 - in->m_offset.x), int16_t(m_bounds.y1 - in->m_offset.y));
}
bool control_base::show_over(control_base& popup) {
    display_base* const d = display();
    return d != nullptr && d->show_over(popup);
}
void control_base::hide_over(control_base& popup) {
    if (popup.m_parent != nullptr) popup.m_parent->container()->unlink(popup);
}
display_base* control_base::display() const {
    const control_base* c = this;
    while (c->m_parent != nullptr) c = c->m_parent;
    const container_base* const top = c->container();
    return top != nullptr ? top->m_display : nullptr;
}
// Nothing's touching it any more, or anything in it
void control_base::forget() {
    display_base* const d = display();
    if (d != nullptr) d->forget(*this);
}
const control_theme& control_base::theme() const {
    for (const control_base* c = this; c != nullptr; c = c->m_parent)
        if (c->m_theme != nullptr) return *c->m_theme;
    return default_theme;
}
const control_style& control_base::style(bool pressed) const {
    const control_theme& t = theme();
    for (const control_base* c = this; c != nullptr; c = c->m_parent)
        if (!c->m_enabled) return t.disabled;
    return pressed || m_editing ? t.pressed : m_focus_shown ? t.focused : m_hovered ? t.hovered : t.normal;
}
void control_base::focusable(bool value) {
    m_focusable = value;
    display_base* const d = !value && m_focused ? display() : nullptr;
    if (d != nullptr) (void)d->focus(nullptr);
}
bool control_base::focus() {
    display_base* const d = display();
    return d != nullptr && d->focus(this);
}
bool control_base::editing(bool value) {
    if (value && !editable()) return false;
    if (value && !focus()) return false;
    if (value == m_editing) return true;
    if (value) {
        display_base* const d = display();
        // (a handler can move the focus as soon as it's had)
        if (d == nullptr || !m_focused) return false;
        d->show_focus(true);
    }
    m_editing = value;
    invalidate();
    on_editing();
    return true;
}
// How far outside of its bounds it's drawn, in any of its states
int control_base::reach() const {
    if (shadowed() == nullptr) return 0;
    const control_theme& t = theme();
    int most = 0;
    const control_style* const all[] = {&t.normal, &t.pressed, &t.disabled, &t.focused, &t.hovered};
    for (const control_style* s : all) {
        const int far = helpers::shadow_reach(*s);
        if (far > most) most = far;
    }
    return most;
}
void control_base::enabled(bool value) {
    if (value == m_enabled) return;
    if (!value) forget();
    m_enabled = value;
    invalidate();
}
spoint16 control_base::to_local(spoint16 location) const {
    int32_t x = location.x, y = location.y;
    for (const control_base* c = this; c != nullptr; c = c->m_parent) {
        const spoint16 at = c->origin();
        x -= at.x;
        y -= at.y;
    }
    return spoint16(int16_t(x), int16_t(y));
}
control_base* control_base::control_at(spoint16 location) {
    if (!m_visible || !hit(location)) return nullptr;
    // (a disabled one keeps what's in it from being found)
    container_base* const in = m_enabled ? container() : nullptr;
    control_base* found = nullptr;
    // the last one is in front
    for (control_base* c = in != nullptr ? in->m_first : nullptr; c != nullptr; c = c->m_next) {
        const spoint16 at = c->origin();
        control_base* const f = c->control_at(spoint16(int16_t(location.x - at.x), int16_t(location.y - at.y)));
        if (f != nullptr) found = f;
    }
    return found != nullptr ? found : m_touchable ? this : nullptr;
}
bool control_base::raise(const event& e) {
    for (control_base* c = this; c != nullptr;) {
        control_base* const outer = c->m_parent;  // (a handler can take it out)
        if (!c->m_enabled && e.type != event_type::cancel && e.type != event_type::blur && e.type != event_type::leave) return true;
        bool handled = c->on_event(e);
        if (c->m_on_event != nullptr && c->m_on_event(e, *c, c->m_on_event_state)) handled = true;
        if (handled) return true;
        // (what's under one that's over everything doesn't hear of what's in it)
        c = c->modal() ? nullptr : outer;
    }
    return false;
}
void control_base::bounds(const srect16& value) {
    if (value.x1 == m_bounds.x1 && value.y1 == m_bounds.y1 && value.x2 == m_bounds.x2 && value.y2 == m_bounds.y2) return;
    invalidate();
    const ssize16 was = dimensions();
    m_bounds = value;
    const ssize16 is = dimensions();
    if (was.width != is.width || was.height != is.height) on_resize();
    invalidate();
}
void control_base::visible(bool value) {
    if (value == m_visible) return;
    if (!value) forget();
    invalidate();  // (while it still is, or once it's going to be: a hidden one's not drawn)
    m_visible = value;
    invalidate();
}
void control_base::invalidate() {
    const int far = m_parent != nullptr && m_visible ? reach() : 0;
    if (far == 0) return invalidate(srect16(0, 0, int16_t(m_bounds.x2 - m_bounds.x1), int16_t(m_bounds.y2 - m_bounds.y1)));
    // (with its shadow, which is on what it's in)
    if (m_bounds.x2 < m_bounds.x1 || m_bounds.y2 < m_bounds.y1) return;
    const spoint16 at = origin();
    m_parent->invalidate(srect16(int16_t(at.x - far), int16_t(at.y - far), int16_t(at.x + m_bounds.x2 - m_bounds.x1 + far), int16_t(at.y + m_bounds.y2 - m_bounds.y1 + far)));
}
void control_base::invalidate(const srect16& area) {
    if (area.x2 < area.x1 || area.y2 < area.y1) return;
    int32_t x1 = area.x1, y1 = area.y1, x2 = area.x2, y2 = area.y2;
    for (control_base* c = this;; c = c->m_parent) {
        if (!c->m_visible) return;
        // cut off at its edges, and into what it's in
        const ssize16 d = c->dimensions();
        const spoint16 at = c->origin();
        x1 = (x1 < 0 ? 0 : x1) + at.x;
        y1 = (y1 < 0 ? 0 : y1) + at.y;
        x2 = (x2 >= d.width ? d.width - 1 : x2) + at.x;
        y2 = (y2 >= d.height ? d.height - 1 : y2) + at.y;
        if (x2 < x1 || y2 < y1) return;
        if (c->m_parent != nullptr) continue;
        container_base* const top = c->container();
        if (top != nullptr && top->m_display != nullptr) top->m_display->invalidate(srect16(int16_t(x1), int16_t(y1), int16_t(x2), int16_t(y2)));
        return;
    }
}

void container_base::link(control_base& self, control_base& child, control_base* before) {
    if (before == &child) return;  // (it's there)
    for (;;) {
        // (not into itself, or into something in it)
        for (const control_base* c = &self; c != nullptr; c = c->m_parent)
            if (c == &child) return;
        if (child.m_parent == nullptr) break;
        // This can send a cancel, and a handler can put things anywhere: this in the child, even, or the child in something
        // else. So it's all looked at again. (It ends, as there are only so many contacts to cancel)
        child.m_parent->container()->unlink(child);
    }
    child.m_parent = &self;
    control_base** p = &m_first;
    while (*p != before && *p != nullptr) p = &(*p)->m_next;
    child.m_next = *p;
    *p = &child;
    ++m_count;
    child.invalidate();
}
void container_base::unlink(control_base& child) {
    if (child.m_parent == nullptr || child.m_parent->container() != this) return;
    child.forget();  // (while events still go to what it's in)
    for (control_base** p = &m_first; *p != nullptr; p = &(*p)->m_next) {
        if (*p != &child) continue;
        child.invalidate();
        *p = child.m_next;
        child.m_parent = nullptr;
        child.m_next = nullptr;
        --m_count;
        return;
    }
}
void container_base::unlink_all() {
    while (m_first != nullptr) unlink(*m_first);
}
void container_base::detach() {
    if (m_display != nullptr) m_display->root(nullptr, nullptr);
}
}  // namespace uix
