// Encoders, editing, and what's shown over everything
#include "test_rig.hpp"

namespace {
struct wheel_rig : rig {
    encoder_data turned = {};
    bool held = false;
    encoder_input wheel;
    int escapes = 0, enters = 0, focuses = 0;
    wheel_rig()
        : wheel([](encoder_data& d, void* s) {
              wheel_rig& r = *(wheel_rig*)s;
              d.turned = r.turned.turned, r.turned.turned = 0;
              d.pressed = r.held;
          }, this) {
        disp.add(wheel);
        root.on_event_callback([](const event& e, control_base&, void* s) {
            wheel_rig& r = *(wheel_rig*)s;
            r.changes += e.type == event_type::value_changed;
            r.clicks += e.type == event_type::click;
            r.escapes += e.type == event_type::key_press && e.key == key_code::escape;
            r.enters += e.type == event_type::key_press && e.key == key_code::enter;
            r.focuses += e.type == event_type::focus;
            return false;
        }, this);
    }
    void turn(int by) { turned.turned = int16_t(by), (void)update(); }
    void push() {
        held = true;
        wait(32);
        held = false;
        wait(48);
    }
    void hold(int ms = 900) {
        held = true;
        wait(ms);
        held = false;
        wait(48);
    }
};
using button_type = button<surface_type>;
using slider_type = slider<surface_type>;
}  // namespace

TEST(encoder_moves_the_focus_and_presses) {
    wheel_rig r;
    button_type a, b;
    switch_control<surface_type> s;
    a.bounds({0, 0, 39, 29});
    b.bounds({40, 0, 79, 29});
    s.bounds({80, 0, 119, 19});
    r.root.controls({&a, &b, &s});
    r.push();  // (there's nothing to press yet, so it finds something)
    CHECK(a.focused() && r.clicks == 0 && &a.style() == &default_theme.focused);
    r.turn(1);
    CHECK(b.focused());
    r.push();
    CHECK(r.clicks == 1 && b.focused() && !b.editing() && !b.pressed());
    r.turn(1);
    r.push();
    CHECK(s.focused() && s.value() && !s.editing() && r.changes == 1);
    r.turn(-2);
    CHECK(a.focused());
    r.turn(4);  // all the way round, and one more
    CHECK(b.focused() && r.right());
    // holding it isn't a press
    r.hold();
    CHECK(r.clicks == 1 && r.escapes == 1);
    // at once, if holding it means nothing
    r.wheel.hold_delay(0);
    r.held = true;
    r.wait(1000);
    CHECK(b.pressed() && r.clicks == 1);
    r.held = false;
    (void)r.update();
    CHECK(!b.pressed() && r.clicks == 2 && r.escapes == 1);
    r.held = true;
    (void)r.update();
    r.disp.remove(r.wheel);
    r.held = false;
    (void)r.update();
    CHECK_EQ(r.clicks, 2);
}

TEST(encoder_edits_values) {
    wheel_rig r;
    button_type a;
    slider_type s, upright;
    knob<surface_type> k;
    a.bounds({0, 0, 19, 19});
    s.bounds({20, 0, 79, 19});
    upright.orientation(uix_orientation::vertical);
    upright.bounds({100, 0, 119, 89});
    k.bounds({0, 30, 49, 79});
    r.root.controls({&a, &s, &upright, &k});
    CHECK(!a.editable() && s.editable() && !a.editing(true) && !s.editing());
    CHECK(s.focus());
    r.turn(1);
    CHECK(upright.focused() && s.value() == 0);
    r.turn(-1);
    r.push();
    CHECK(s.editing() && s.focused() && &s.style() == &default_theme.pressed && r.enters == 0 && r.right());
    r.turn(5);
    r.turn(-2);
    CHECK(s.value() == 3 && r.changes == 7 && s.focused());
    r.turn(-10);  // it stays at the end, and doesn't go off it
    CHECK(s.value() == 0 && s.editing());
    r.push();
    CHECK(!s.editing() && s.focused() && &s.style() == &default_theme.focused && r.enters == 0 && r.right());
    r.turn(1);
    r.push();
    r.turn(4);
    CHECK_EQ(upright.value(), 4);  // clockwise is up
    r.hold();
    CHECK(!upright.editing() && upright.focused() && r.escapes == 0);
    r.hold();
    CHECK_EQ(r.escapes, 1);
    r.turn(1);
    r.push();
    r.turn(2);
    CHECK(k.value() == 2 && k.editing());
    // it's over when the focus goes, or it's touched, or it can't be used
    CHECK(a.focus() && !k.editing());
    CHECK(k.editing(true) && k.focused());
    r.at(5, 5);
    r.up();
    CHECK(!k.editing() && a.focused());
    CHECK(s.editing(true));
    s.enabled(false);
    CHECK(!s.editing() && r.disp.focused() == nullptr && !s.editing(true));
    r.turn(1);
    CHECK(a.focused() && r.right());
    // by code, as well
    CHECK(k.editing(true) && k.editing(false) && !k.editing() && k.focused());
}

TEST(encoder_in_lists_and_drop_downs) {
    wheel_rig r;
    list<surface_type> l;
    button_type b;
    drop_down<surface_type> d;
    static const char* const rows[] = {"a", "b", "c", "d", "e"};
    l.font(test_font());
    l.font_size(8);
    l.items(rows);
    l.selectable(true);
    l.bounds({0, 0, 59, 47});
    b.bounds({0, 60, 59, 89});
    d.items().font(test_font());
    d.items().font_size(8);
    d.items().items(rows);
    d.bounds({62, 0, 119, 19});
    r.root.controls({&l, &b, &d});
    r.turn(1);
    r.turn(1);
    CHECK(b.focused() && l.selected() == -1);  // it doesn't get stuck in it
    r.turn(-1);
    r.push();
    r.turn(20);
    CHECK(l.editing() && l.selected() == 4 && r.changes == 5 && r.right());
    r.push();
    CHECK(!l.editing() && l.focused() && r.clicks == 1);
    // one that opens is chosen from at once
    r.turn(2);
    CHECK(d.focused());
    r.push();
    CHECK(d.is_open() && d.items().focused() && d.items().editing());
    r.turn(3);
    CHECK(d.is_open() && d.selected() == 2);
    r.push();
    CHECK(!d.is_open() && d.focused() && !d.editing() && d.selected() == 2);
    r.push();
    CHECK(d.is_open());
    r.turn(1);
    r.hold();
    CHECK(!d.is_open() && d.focused() && r.escapes == 0 && r.right());
    // text on several lines is gone through, and a press doesn't put a new one in it
    text_box<surface_type> t;
    t.font(test_font());
    t.font_size(8);
    t.multiline(true);
    t.text("a\nb\nc");
    t.caret(0);
    t.bounds({0, 0, 59, 47});
    r.root.controls({&t});
    r.turn(1);
    r.push();
    r.turn(2);
    r.push();
    CHECK(!strcmp(t.text(), "a\nb\nc") && t.caret() >= 4 && !t.editing() && t.focused());
}

namespace {
// Something to show over everything
struct popup_type final : panel<surface_type> {
    bool modal() const override { return true; }
};
}  // namespace
TEST(the_focus_stays_in_what_is_over_everything) {
    wheel_rig r;
    button_type under, a, b;
    popup_type over;
    under.bounds({0, 0, 39, 29});
    a.bounds({0, 40, 39, 69});
    b.bounds({60, 40, 99, 69});
    r.root.controls({&under});
    over.controls({&a, &b});
    r.turn(1);
    CHECK(under.focused());
    CHECK(r.disp.show_over(over) && over.dimensions().width == W && over.dimensions().height == H);
    CHECK(a.focus());
    for (int i = 0; i < 5; ++i) {
        r.turn(1);
        CHECK(!under.focused() && (a.focused() || b.focused()));
    }
    // nothing under it hears of what's in it
    r.clicks = r.escapes = 0;
    r.push();
    r.hold();
    CHECK(r.clicks == 0 && r.escapes == 0);
    CHECK(r.disp.focus(nullptr));
    r.turn(1);
    CHECK(a.focused() && r.disp.focus_toward(1, 0) && b.focused() && !r.disp.focus_toward(0, -1));
    r.root.controls().remove(over);
    CHECK(r.disp.focused() == nullptr && r.disp.focus_again(&under) && under.focused());
    CHECK(!r.disp.focus_again(nullptr) && !r.disp.focus_again(&a) && r.right());
    const control_base* was;
    {
        button_type gone;
        was = &gone;
    }
    CHECK(!r.disp.focus_again(was) && !r.disp.show_over(r.root));
}
