// Keyboards, joypads, mice and the focus
#include "test_rig.hpp"

namespace {
// A rig with a keyboard and a joypad
struct key_rig : rig {
    key_data waiting = {};
    joypad_data held = {};
    key_input keys;
    joypad_input pad;
    int count[16] = {};
    key_code last = key_code::none;
    uint32_t typed = 0;
    key_rig()
        : keys([](key_data& d, void* s) { d = ((key_rig*)s)->waiting, ((key_rig*)s)->waiting = key_data{}; }, this),
          pad([](joypad_data& d, void* s) { d = ((key_rig*)s)->held; }, this) {
        disp.add(keys);
        disp.add(pad);
        root.on_event_callback([](const event& e, control_base&, void* s) {
            key_rig& r = *(key_rig*)s;
            ++r.count[int(e.type)];
            if (e.type == event_type::key_press) r.last = e.key, r.typed = e.character;
            return false;
        }, this);
    }
    int of(event_type t) const { return count[int(t)]; }
    void down(key_code k, uint8_t modifiers = 0) { (void)waiting.press(k, modifiers), (void)update(); }
    void release(key_code k) { (void)waiting.release(k), (void)update(); }
    void tap(key_code k, uint8_t modifiers = 0) { down(k, modifiers), release(k); }
    void push(uint32_t buttons) { held.buttons = buttons, (void)update(), held.buttons = 0, (void)update(); }
};
using button_type = button<surface_type>;
}  // namespace

TEST(focus_goes_round_and_comes_back) {
    key_rig r;
    button_type a, b, c, hidden, off;
    label<surface_type> text;
    a.bounds({0, 0, 19, 19});
    b.bounds({40, 0, 59, 19});
    c.bounds({0, 40, 19, 59});
    hidden.bounds({80, 0, 99, 19});
    off.bounds({80, 40, 99, 59});
    text.bounds({60, 60, 99, 80});
    r.root.controls({&a, &b, &hidden, &c, &off, &text});
    hidden.visible(false);
    off.enabled(false);
    CHECK(r.disp.focused() == nullptr && !hidden.focus() && !off.focus() && !text.focus());
    r.tap(key_code::tab);
    CHECK(a.focused() && r.disp.focused() == &a && r.of(event_type::focus) == 1);
    r.tap(key_code::tab);
    r.tap(key_code::tab);
    CHECK(c.focused() && !b.focused() && r.of(event_type::blur) == 2);
    r.tap(key_code::tab);
    CHECK(a.focused());  // round again
    r.tap(key_code::tab, modifier_shift);
    CHECK(c.focused());
    // towards something
    r.tap(key_code::up);
    CHECK(a.focused());
    r.tap(key_code::right);
    CHECK(b.focused());
    r.tap(key_code::right);  // (nothing there that can have it)
    CHECK(b.focused());
    r.tap(key_code::down);
    CHECK(c.focused());
    // it's lost when it can't be had any more
    c.visible(false);
    CHECK(r.disp.focused() == nullptr && !c.focused());
    CHECK(b.focus() && b.focused());
    b.enabled(false);
    CHECK(r.disp.focused() == nullptr);
    b.enabled(true);
    CHECK(b.focus());
    r.root.controls().remove(b);
    CHECK(r.disp.focused() == nullptr && !b.focused());
    {
        button_type gone;
        gone.bounds({40, 0, 59, 19});
        r.root.controls().push_back(gone);
        CHECK(gone.focus());
    }
    CHECK(r.disp.focused() == nullptr);
    r.tap(key_code::tab);
    CHECK(a.focused());
    panel<surface_type> other;
    r.disp.root(other);
    CHECK(r.disp.focused() == nullptr && !a.focused());
    r.disp.root(r.root);
    a.focusable(false);
    CHECK(!a.focus() && r.right());
}

TEST(focus_shows_with_keys_and_not_with_fingers) {
    key_rig r;
    button_type a, b;
    a.bounds({10, 10, 49, 39});
    b.bounds({60, 10, 99, 39});
    r.root.controls({&a, &b});
    r.at(20, 20);
    r.up();
    CHECK(a.focused() && &a.style() == &default_theme.normal);
    CHECK(r.right());
    r.tap(key_code::right);
    CHECK(b.focused() && &b.style() == &default_theme.focused && r.right());
    r.at(20, 20);
    r.up();
    CHECK(a.focused() && &a.style() == &default_theme.normal && &b.style() == &default_theme.normal && r.right());
}

TEST(keys_press_buttons_and_switches) {
    key_rig r;
    button_type a;
    switch_control<surface_type> s;
    a.bounds({10, 10, 49, 39});
    s.bounds({60, 10, 99, 29});
    r.root.controls({&a, &s});
    CHECK(a.focus());
    r.down(key_code::enter);
    CHECK(a.pressed() && r.of(event_type::click) == 0 && r.right());
    r.wait(2000);  // (it repeats, and that's not another)
    CHECK(a.pressed() && r.of(event_type::click) == 0);
    r.release(key_code::enter);
    CHECK(!a.pressed() && r.of(event_type::click) == 1 && r.of(event_type::key_press) == 0);
    (void)r.waiting.type(' ');
    (void)r.update();
    CHECK(a.pressed());
    (void)r.waiting.release(key_code::character, ' ');
    (void)r.update();
    CHECK(r.of(event_type::click) == 2);
    // it's let go of without a click if the focus goes
    r.down(key_code::enter);
    CHECK(s.focus() && !a.pressed());
    r.release(key_code::enter);
    CHECK(r.of(event_type::click) == 2 && !s.value());
    r.tap(key_code::enter);
    CHECK(s.value() && r.of(event_type::value_changed) == 1);
    // the application hears what nothing has a use for
    (void)r.waiting.type(0x20AC, modifier_alt);
    (void)r.update();
    CHECK(r.last == key_code::character && r.typed == 0x20AC);
}

TEST(keys_change_values) {
    key_rig r;
    slider<surface_type> across, upright;
    knob<surface_type> k;
    across.bounds({0, 0, 99, 19});
    upright.orientation(uix_orientation::vertical);
    upright.bounds({100, 0, 119, 89});
    k.bounds({0, 30, 49, 79});
    r.root.controls({&across, &upright, &k});
    across.range(0, 50);
    across.step(5);
    CHECK(across.focus());
    r.tap(key_code::right);
    r.tap(key_code::right);
    r.tap(key_code::left);
    CHECK(across.value() == 5 && r.of(event_type::value_changed) == 3);
    r.tap(key_code::end);
    CHECK_EQ(across.value(), 50);
    r.tap(key_code::right);
    CHECK(across.value() == 50 && across.focused());
    r.tap(key_code::page_down);
    CHECK_EQ(across.value(), 45);
    r.tap(key_code::home);
    CHECK_EQ(across.value(), 0);
    // held: after a while, and then over and over
    r.down(key_code::right);
    r.wait(400);
    CHECK_EQ(across.value(), 5);
    r.wait(320);
    CHECK(across.value() > 10 && across.value() < 30);
    r.release(key_code::right);
    const int32_t was = across.value();
    r.wait(1000);
    CHECK_EQ(across.value(), was);
    r.tap(key_code::down);  // that's for the focus
    CHECK(k.focused() && across.value() == was);
    r.tap(key_code::right);
    CHECK_EQ(k.value(), 1);
    CHECK(upright.focus());
    r.tap(key_code::up);
    r.tap(key_code::page_up);
    CHECK_EQ(upright.value(), 11);
    // the whole range of an int32_t
    upright.range(INT32_MIN, INT32_MAX);
    r.tap(key_code::end);
    CHECK_EQ(upright.value(), INT32_MAX);
    r.tap(key_code::home);
    CHECK(upright.value() == INT32_MIN && r.right());
}

TEST(joypads_are_keys) {
    key_rig r;
    button_type a, b;
    slider<surface_type> s;
    a.bounds({0, 0, 49, 29});
    b.bounds({60, 0, 109, 29});
    s.bounds({0, 40, 109, 59});
    r.root.controls({&a, &b, &s});
    r.push(pad_r1);
    CHECK(a.focused());
    r.push(pad_right);
    CHECK(b.focused());
    r.push(pad_a);
    CHECK_EQ(r.of(event_type::click), 1);
    r.push(pad_l1);
    CHECK(a.focused());
    // the stick, one way at a time
    r.held.axes[0] = 10000;
    (void)r.update();
    CHECK(a.focused());
    r.held.axes[0] = 32000, r.held.axes[1] = 20000;
    (void)r.update();
    CHECK(b.focused());
    r.held.axes[0] = 14000, r.held.axes[1] = 0;  // (it hasn't come back far enough to be let go of)
    r.wait(400);
    CHECK(b.focused());
    r.held.axes[0] = 0, r.held.axes[1] = 32767;
    (void)r.update();
    CHECK(s.focused());
    r.held.axes[1] = 0;
    r.held.buttons = pad_right;
    r.wait(1000);
    CHECK(s.value() > 4 && s.value() < 10);
    r.held.buttons = 0;
    r.push(pad_start);
    CHECK(r.last == key_code::pad_start);
    r.held.buttons = pad_x, r.held.axes[4] = 77;
    (void)r.update();
    CHECK(r.pad.down(pad_x) && !r.pad.down(pad_y) && r.pad.axis(4) == 77 && r.pad.axis(99) == 0);
}

TEST(keys_in_lists_and_drop_downs) {
    key_rig r;
    list<surface_type> l;
    button_type under;
    drop_down<surface_type> d;
    static const char* const rows[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j"};
    l.font(test_font());
    l.font_size(8);
    l.items(rows);
    l.selectable(true);
    l.bounds({0, 0, 59, 47});
    under.bounds({0, 60, 59, 89});
    d.items().font(test_font());
    d.items().font_size(8);
    d.items().items(rows);
    d.bounds({62, 0, 119, 19});
    r.root.controls({&l, &under, &d});
    CHECK(l.focus());
    r.tap(key_code::down);
    r.tap(key_code::down);
    CHECK(l.selected() == 1 && r.of(event_type::value_changed) == 2);
    r.tap(key_code::end);
    r.wait(1500);
    CHECK(l.selected() == 9 && l.scroll_y() == l.scroll_dimensions().height && r.right());
    r.tap(key_code::enter);
    CHECK(l.selected() == 9 && r.of(event_type::click) == 1);
    r.tap(key_code::down);  // past the last: on to the next control
    CHECK(under.focused());
    // one that opens has the keys until it's closed
    CHECK(d.focus());
    r.tap(key_code::enter);
    CHECK(d.is_open() && d.items().focused());
    r.tap(key_code::down);
    r.tap(key_code::down);
    CHECK(d.selected() == 1 && d.is_open());
    r.tap(key_code::up);
    r.tap(key_code::up);  // (it doesn't go out of the top)
    CHECK(d.is_open() && d.selected() == 0);
    r.tap(key_code::enter);
    CHECK(!d.is_open() && d.focused() && d.selected() == 0);
    r.push(pad_a);
    CHECK(d.is_open());
    r.push(pad_b);
    CHECK(!d.is_open() && d.focused() && r.right());
}

TEST(focus_scrolls_to_where_it_can_be_seen) {
    key_rig r;
    scroll_panel<surface_type> p;
    button_type b[6];
    p.bounds({0, 0, 99, 59});
    for (int i = 0; i < 6; ++i) {
        b[i].bounds(srect16(0, int16_t(i * 40), 59, int16_t(i * 40 + 29)));
        p.controls().push_back(b[i]);
    }
    r.root.controls({&p});
    for (int i = 0; i < 6; ++i) {
        r.tap(key_code::down);
        r.wait(1500);
        CHECK(b[i].focused() && p.scroll_y() <= i * 40 && p.scroll_y() + 59 >= i * 40 + 29);
    }
    CHECK_EQ(p.scroll_y(), p.scroll_dimensions().height);
    r.tap(key_code::home);
    r.wait(1500);
    CHECK_EQ(p.scroll_y(), 0);
    r.tap(key_code::page_down);
    r.wait(1500);
    CHECK_EQ(p.scroll_y(), 52);
    // a finger doesn't move what it's on
    r.at(10, 0);
    r.up();
    r.wait(1000);
    CHECK_EQ(p.scroll_y(), 52);
}

TEST(a_mouse_hovers) {
    rig r;
    button_type a, b;
    a.bounds({0, 0, 49, 29});
    b.bounds({60, 0, 109, 29});
    r.root.controls({&a, &b});
    static int entered, left;
    entered = left = 0;
    r.root.on_event_callback([](const event& e, control_base&, void*) {
        entered += e.type == event_type::enter;
        left += e.type == event_type::leave;
        return false;
    });
    const auto to = [&](int x, int y, bool button) {
        r.points = pointer_data{};
        r.points.hover(x, y);
        if (button) r.points.add(x, y);
        (void)r.update();
    };
    to(10, 10, false);
    CHECK(a.hovered() && r.touch.hovered() == &a && entered == 1 && left == 0 && &a.style() == &default_theme.hovered && r.right());
    to(12, 10, false);
    CHECK_EQ(entered, 1);
    to(12, 10, true);
    CHECK(a.pressed() && a.hovered());
    to(70, 10, true);  // it's still a's
    CHECK(a.hovered() && !b.hovered());
    to(70, 10, false);
    CHECK(!a.hovered() && b.hovered() && r.right());
    b.visible(false);
    CHECK(!b.hovered() && r.touch.hovered() == nullptr);
    b.visible(true);
    to(70, 10, false);
    CHECK(b.hovered());
    r.points = pointer_data{};  // the mouse has gone
    (void)r.update();
    CHECK(!b.hovered() && r.right());
    to(70, 10, false);
    r.root.controls().remove(b);
    CHECK(r.touch.hovered() == nullptr);
    r.disp.remove(r.touch);
    CHECK(entered == left);
}

TEST(a_handler_cant_put_a_panel_in_itself) {
    // moving a panel sends a cancel to what's pressed in it, and that handler puts where it's going into the panel that's moving
    rig r;
    static panel<surface_type> *moving, *going_to;
    panel<surface_type> a, b;
    button_type held;
    moving = &b, going_to = &a;
    a.bounds({0, 0, 59, 59});
    b.bounds({60, 0, 119, 59});
    held.bounds({0, 0, 40, 40});
    b.controls({&held});
    r.root.controls({&a, &b});
    held.on_event_callback([](const event& e, control_base&, void*) {
        if (e.type == event_type::cancel) moving->controls().push_back(*going_to);
        return false;
    });
    r.at(70, 10);
    CHECK(held.pressed());
    a.controls().push_back(b);
    // one's in the other, and not both
    CHECK(a.parent() == &b && b.parent() != &a);
    CHECK(b.controls().size() == 2 && a.controls().empty());
    r.up();
    r.root.controls().push_back(b);
    CHECK(r.right() && r.root.controls().size() == 1);
}
