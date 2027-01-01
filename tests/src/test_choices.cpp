// Ticks, numbers, wheels and questions
#include "test_rig.hpp"

namespace {
struct choice_rig : rig {
    key_data waiting = {};
    key_input keys;
    encoder_data spun = {};
    encoder_input wheel;
    choice_rig()
        : keys([](key_data& d, void* s) { d = ((choice_rig*)s)->waiting, ((choice_rig*)s)->waiting = key_data{}; }, this),
          wheel([](encoder_data& d, void* s) { d = ((choice_rig*)s)->spun, ((choice_rig*)s)->spun.turned = 0; }, this) {
        disp.add(keys);
        disp.add(wheel);
    }
    void tap(key_code k) { (void)waiting.press(k), (void)waiting.release(k), (void)update(); }
    void touch_at(int x, int y) { at(x, y), up(); }
    void turn(int by) { spun.turned = int16_t(by), (void)update(); }
    void push() { spun.pressed = true, wait(32), spun.pressed = false, wait(48); }
    void hold() { spun.pressed = true, wait(900), spun.pressed = false, wait(48); }
};
}  // namespace

TEST(check_box_ticks) {
    choice_rig r;
    check_box<surface_type> c;
    c.font(test_font());
    c.font_size(12);
    c.text("Yes");
    c.bounds({10, 10, 99, 39});
    r.root.controls({&c});
    CHECK(c.box_size() == 15 && r.right());
    const int off = r.lit();
    CHECK(off > 0);
    r.at(80, 25);  // the text's as good as the box
    CHECK(r.right());
    r.up();
    CHECK(c.value() && r.changes == 1 && r.clicks == 0 && r.right());
    r.at(20, 20);
    r.at(20, 80);
    r.up();
    CHECK(c.value() && r.changes == 1);
    r.tap(key_code::enter);
    CHECK(!c.value() && r.changes == 2 && r.right());
    c.value(true);
    c.value(true);
    CHECK(c.value() && r.changes == 2 && r.right());
    // any size, with text or without
    for (int size = 0; size < 40; size += 3) {
        c.box_size(size);
        c.bounds(srect16(10, 10, int16_t(10 + size * 2), int16_t(10 + size)));
        CHECK(r.right() && c.box_size() <= size + 1);
    }
    c.box_size(0);
    c.font_size(0);
    c.text(nullptr);
    CHECK(r.right());
    c.enabled(false);
    r.touch_at(12, 12);
    CHECK(c.value() && r.changes == 2);
}

TEST(radio_buttons_are_one_or_another) {
    choice_rig r;
    radio_group g;
    CHECK(g.count() == 0 && g.selected() == -1);
    radio_button<surface_type> a, b;
    a.bounds({0, 0, 59, 19});
    b.bounds({0, 20, 59, 39});
    {
        radio_button<surface_type> c;
        c.bounds({0, 40, 59, 59});
        r.root.controls({&a, &b, &c});
        g.buttons({&a, &b, &c});
        CHECK(g.count() == 3 && g.selected() == -1 && r.right());
        r.touch_at(10, 10);
        CHECK(a.value() && g.selected() == 0 && r.changes == 1 && r.right());
        r.touch_at(10, 30);
        CHECK(!a.value() && b.value() && g.selected() == 1 && r.changes == 2 && r.right());
        r.touch_at(10, 30);  // it's that already
        CHECK(b.value() && r.changes == 2);
        g.selected(2);
        CHECK(c.value() && !b.value() && g.selected() == 2 && r.changes == 2 && r.right());
        g.selected(99);
        CHECK(!c.value() && g.selected() == -1);
        c.value(true);
        CHECK(g.selected() == 2);
    }
    // the one that was chosen has gone
    CHECK(g.count() == 2 && g.selected() == -1);
    CHECK(a.focus());
    r.tap(key_code::down);
    CHECK(b.focused() && !b.value());  // (going over it doesn't choose it)
    r.tap(key_code::enter);
    CHECK(b.value() && r.changes == 3);
    b.value(false);
    CHECK(g.selected() == -1 && !b.value());
    {
        radio_group other;
        other.add(a);
        CHECK(a.group() == &other && g.count() == 1 && other.count() == 1 && !g.select(&a));
    }
    CHECK(a.group() == nullptr);
    r.touch_at(10, 10);  // one on its own can be chosen, and not cleared
    r.touch_at(10, 10);
    CHECK(a.value() && r.changes == 4);
}

TEST(numbers_are_written_out) {
    using helpers::number_text;
    const auto is = [](const number_text& n, const char* text) { return strlen(text) == n.length && !strcmp(n.text, text); };
    CHECK(is(number_text(0, 0, 0), "0") && is(number_text(-5, 0, 0), "-5") && is(number_text(215, 1, 0), "21.5"));
    CHECK(is(number_text(5, 2, 0), "0.05") && is(number_text(-5, 2, 0), "-0.05") && is(number_text(5, 0, 3), "005") && is(number_text(5, 1, 3), "00.5"));
    CHECK(is(number_text(INT32_MIN, 0, 0), "-2147483648") && is(number_text(INT32_MAX, 9, 0), "2.147483647") && is(number_text(INT32_MIN, 9, 10), "-2.147483648"));
    const number_text n(-1234, 2, 0);  // -12.34
    CHECK(n.text[n.index_of(0)] == '4' && n.text[n.index_of(1)] == '3' && n.text[n.index_of(2)] == '2' && n.text[n.index_of(3)] == '1');
}

TEST(spin_box_steps_by_touch) {
    choice_rig r;
    spin_box<surface_type> s;
    s.font(test_font());
    s.bounds({10, 10, 109, 39});
    s.range(-20, 500);
    r.root.controls({&s});
    CHECK(r.right());
    r.touch_at(100, 25);
    r.touch_at(100, 25);
    r.touch_at(15, 25);
    CHECK(s.value() == 1 && r.changes == 3 && r.right());
    r.touch_at(60, 25);
    CHECK_EQ(s.value(), 1);
    r.at(100, 25);
    CHECK(s.value() == 1 && r.right());
    r.at(100, 80);  // (off it, and it's no press)
    r.up();
    CHECK_EQ(s.value(), 1);
    // held, it goes on, and then by tens
    r.at(100, 25);
    r.wait(480);
    CHECK_EQ(s.value(), 1);
    r.wait(480);
    CHECK(s.value() > 4 && s.value() < 9);
    r.wait(2400);
    CHECK(s.value() > 40 && s.value() % 10 == 0 && r.right());
    const int32_t v = s.value();
    r.up();
    CHECK_EQ(s.value(), v);  // (that's not a press too)
    r.wait(1000);
    CHECK_EQ(s.value(), v);
    r.at(15, 25);
    r.wait(20000);
    CHECK(s.value() == -20 && r.right());
    r.up();
    s.range(INT32_MIN, INT32_MAX);
    s.value(INT32_MAX);
    r.touch_at(100, 25);
    CHECK(s.value() == INT32_MAX && r.right());
    s.value(INT32_MIN);
    r.touch_at(15, 25);
    CHECK(s.value() == INT32_MIN && r.right());
    for (int w = 0; w < 60; w += 7) {
        s.bounds(srect16(0, 0, int16_t(w), int16_t(w / 2)));
        CHECK(r.right());
    }
    // hidden while it's held
    s.bounds({10, 10, 109, 39});
    s.value(0);
    r.at(100, 25);
    s.visible(false);
    r.wait(2000);
    CHECK_EQ(s.value(), 0);
}

TEST(spin_box_goes_by_digits) {
    choice_rig r;
    spin_box<surface_type> s;
    button<surface_type> left;
    s.font(test_font());
    s.decimals(1);
    s.range(0, 3000);
    s.bounds({20, 10, 119, 39});
    left.bounds({0, 10, 9, 39});
    r.root.controls({&left, &s});
    CHECK(s.focus());
    r.tap(key_code::up);
    CHECK_EQ(s.value(), 1);
    r.tap(key_code::left);
    r.tap(key_code::up);
    CHECK(s.value() == 11 && r.right());
    r.tap(key_code::left);
    r.tap(key_code::left);
    r.tap(key_code::up);
    r.tap(key_code::up);
    CHECK(s.value() == 2011 && s.focused() && r.right());
    r.tap(key_code::up);
    CHECK_EQ(s.value(), 3000);
    r.tap(key_code::left);  // there's no more, so that's for the focus
    CHECK(left.focused() && r.right());
    CHECK(s.focus());
    r.tap(key_code::down);  // it begins again from the last
    CHECK_EQ(s.value(), 2999);
    r.tap(key_code::home);
    CHECK_EQ(s.value(), 0);
    // an encoder goes on through them
    r.push();
    CHECK(s.editing() && r.right());
    r.turn(4);
    r.push();
    r.turn(3);
    r.push();
    r.turn(2);
    r.push();
    r.turn(1);
    CHECK(s.value() == 1234 && s.editing() && r.right());
    r.push();
    CHECK(!s.editing() && s.focused() && s.value() == 1234 && r.right());
    r.push();
    r.turn(-1);
    CHECK_EQ(s.value(), 1233);
    r.hold();
    CHECK(!s.editing() && s.focused());
    // with so few that there's only one digit, a press leaves off
    s.range(0, 11);
    s.decimals(0);
    r.push();
    r.turn(-1);
    r.push();
    CHECK(!s.editing() && s.value() == 10);
    // steps of more than one
    s.range(0, 1000);
    s.step(50);
    r.push();
    r.turn(-1);
    CHECK(s.value() == 0 && r.right());
    r.turn(3);
    r.push();
    r.turn(1);
    CHECK(s.value() == 650 && r.right());
}

TEST(roller_rests_on_a_row) {
    choice_rig r;
    roller<surface_type> w;
    static const char* const rows[] = {"a", "b", "c", "d", "e", "f", "g", "h"};
    w.bounds({10, 5, 69, 84});
    r.root.controls({&w});
    CHECK(w.selected() == -1 && r.right());
    r.touch_at(30, 40);
    w.font(test_font());
    w.font_size(8);
    w.items(rows);
    CHECK(w.selected() == 0 && w.row_height() == 16 && w.scroll_dimensions().height == 7 * 16 && r.right());
    // slowly, and let go of between two
    r.drag(30, 60, 30, 20, 20, 50);
    r.wait(160);
    CHECK_EQ(r.changes, 0);
    r.up();
    CHECK_EQ(r.changes, 1);
    const int32_t to = w.selected();
    CHECK(to == 2 || to == 3);
    r.wait(2000);
    CHECK(w.selected() == to && w.scroll_y() == to * 16 && r.changes == 1 && r.right());
    // a flick goes further, and is still on one
    w.selected(0);
    r.drag(30, 60, 30, 40, 2, 16);
    r.up();
    CHECK(w.selected() > 3 && r.changes == 2);
    r.wait(3000);
    CHECK(w.scroll_y() == w.selected() * 16 && r.right());
    // past the end, and back
    r.drag(30, 80, 30, 6, 4, 16);
    r.up();
    r.wait(3000);
    CHECK(w.selected() == 7 && w.scroll_y() == 7 * 16);
    // a tap on one that shows
    r.changes = 0;
    r.touch_at(30, 45 - 16);
    CHECK(w.selected() == 6 && r.changes == 1);
    r.wait(2000);
    CHECK(w.scroll_y() == 6 * 16 && r.right());
    r.touch_at(30, 45 + 33);  // there's nothing there
    r.touch_at(30, 45);
    CHECK(w.selected() == 6 && r.changes == 1);
    // keys
    CHECK(w.focus());
    r.tap(key_code::up);
    CHECK(w.selected() == 5 && r.changes == 2);
    r.tap(key_code::home);
    r.tap(key_code::up);
    CHECK(w.selected() == 0 && r.changes == 3);
    r.push();
    r.turn(2);
    r.push();
    CHECK(w.selected() == 2 && !w.editing() && w.focused());
    r.wait(2000);
    CHECK(w.scroll_y() == 32 && r.right());
    // what's chosen stays in the middle
    w.row_height(24);
    w.bounds({10, 5, 69, 60});
    CHECK(w.scroll_y() == 48 && w.selected() == 2 && r.changes == 5 && r.right());
    w.items([](size_t i, void*) { return i % 2 ? "odd" : "even"; }, 2);
    CHECK(w.selected() == 1 && w.scroll_y() == 24 && !strcmp(w.item(1), "odd") && w.item(2) == nullptr && r.right());
    w.items((const char* const*)nullptr, 0);
    CHECK(w.selected() == -1 && r.right());
    // it's taken off while it's being turned
    w.items(rows);
    r.drag(30, 50, 30, 30, 4, 30);
    r.root.controls().remove(w);
    r.up();
    r.wait(1000);
    CHECK(r.right());
}

TEST(message_box_has_to_be_answered) {
    choice_rig r;
    button<surface_type> ask;
    message_box<surface_type> m;
    static int answers, answer;
    answers = 0, answer = -2;
    ask.bounds({0, 0, 119, 89});
    r.root.controls({&ask});
    m.font(test_font());
    m.font_size(8);
    m.title("Delete?");
    m.text("There's no getting it back.");
    m.buttons({"No", "Yes"});
    m.on_event_callback([](const event& e, control_base& sender, void*) {
        if (e.type != event_type::value_changed) return false;
        ++answers;
        answer = static_cast<message_box<surface_type>&>(sender).answer();
        CHECK(!static_cast<message_box<surface_type>&>(sender).is_open());
        return true;
    });
    CHECK(r.right() && !m.is_open());
    const uint16_t lit = r.glass[2 * W + 2];
    CHECK(ask.focus() && m.open(r.disp) && m.is_open() && m.button_at(0).focused() && r.right());
    CHECK(m.open(r.disp) && r.glass[2 * W + 2] != lit);
    CHECK_EQ(m.dimensions().width, W);
    // nothing under it can be touched, or had with keys
    r.clicks = 0;
    r.touch_at(2, 2);
    CHECK(m.is_open() && r.clicks == 0 && answers == 0);
    r.tap(key_code::right);
    CHECK(m.button_at(1).focused());
    r.tap(key_code::tab);
    CHECK(m.button_at(0).focused());
    r.tap(key_code::tab);
    r.tap(key_code::enter);
    CHECK(!m.is_open() && answers == 1 && answer == 1 && ask.focused() && r.right() && r.glass[2 * W + 2] != 0);
    // by touch
    CHECK(m.open(r.disp) && m.answer() == -1);
    (void)r.update();
    const spoint16 zero = m.button_at(0).to_local(spoint16(0, 0));
    r.touch_at(4 - zero.x, 4 - zero.y);
    CHECK(answers == 2 && answer == 0 && !m.is_open() && r.clicks == 0);
    // escape, and an encoder that's held
    CHECK(m.open(r.disp));
    r.tap(key_code::escape);
    CHECK(answers == 3 && answer == -1 && !m.is_open());
    CHECK(m.open(r.disp));
    r.turn(1);
    CHECK(m.button_at(1).focused());
    r.hold();
    CHECK(answers == 4 && answer == -1);
    m.escapes(false);
    CHECK(m.open(r.disp));
    r.tap(key_code::escape);
    CHECK(m.is_open() && answers == 4);
    r.push();
    CHECK(answers == 5 && answer == 0 && ask.focused());
    // closed by code, it says nothing
    CHECK(m.open(r.disp));
    m.close();
    m.close();
    CHECK(answers == 5 && !m.is_open() && r.right());
    // more than there's room for scrolls
    m.text("One two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen twenty");
    CHECK(m.open(r.disp) && r.right());
    const srect16 last = m.button_at(1).bounds();
    CHECK(last.y2 < H && m.button_at(1).visible() && !m.button_at(2).visible());
    uint16_t was[W * H];
    memcpy(was, r.glass, sizeof(was));
    r.tap(key_code::down);
    r.wait(1500);
    CHECK(memcmp(was, r.glass, sizeof(was)) != 0 && r.right());
    m.close();
    // what had the focus is gone
    {
        button<surface_type> gone;
        gone.bounds({0, 0, 9, 9});
        r.root.controls().push_back(gone);
        CHECK(gone.focus() && m.open(r.disp));
    }
    m.close();
    CHECK(r.disp.focused() == nullptr && r.right());
    // with nothing in it
    message_box<surface_type> bare;
    CHECK(bare.open(r.disp) && r.right());
    r.tap(key_code::escape);
    CHECK(!bare.is_open() && bare.answer() == -1);
    {
        message_box<surface_type> leaves;
        CHECK(leaves.open(r.disp));
    }
    CHECK(r.right() && r.root.controls().size() == 1);
}
TEST(message_box_can_ask_again) {
    choice_rig r;
    static message_box<surface_type>* box;
    static int asked;
    message_box<surface_type> m;
    box = &m, asked = 0;
    m.buttons({"OK"});
    m.on_event_callback([](const event& e, control_base&, void* d) {
        if (e.type == event_type::value_changed && ++asked < 3) (void)box->open(*(display_base*)d);
        return false;
    }, &r.disp);
    CHECK(m.open(r.disp));
    for (int i = 1; i <= 3; ++i) {
        CHECK(m.is_open() && m.button_at(0).focused());
        r.tap(key_code::enter);
        CHECK_EQ(asked, i);
    }
    CHECK(!m.is_open() && r.right());
}
