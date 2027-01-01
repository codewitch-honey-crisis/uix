// Scrolling that comes to rest at certain places, and pages to swipe between
#include "test_rig.hpp"

namespace {
struct page_rig : rig {
    key_data waiting = {};
    key_input keys;
    encoder_data spun = {};
    encoder_input wheel;
    page_rig()
        : keys([](key_data& d, void* s) { d = ((page_rig*)s)->waiting, ((page_rig*)s)->waiting = key_data{}; }, this),
          wheel([](encoder_data& d, void* s) { d = ((page_rig*)s)->spun, ((page_rig*)s)->spun.turned = 0; }, this) {
        disp.add(keys);
        disp.add(wheel);
    }
    void tap(key_code k) { (void)waiting.press(k), (void)waiting.release(k), (void)update(); }
    void turn(int by) { spun.turned = int16_t(by), (void)update(); }
    void push() { spun.pressed = true, wait(32), spun.pressed = false, wait(48); }
    void swipe(int x1, int y1, int x2, int y2) {
        drag(x1, y1, x2, y2, 4, 16);
        up();
    }
};
using tile_type = tile<surface_type>;
using button_type = button<surface_type>;
}  // namespace

TEST(scrolling_rests_where_it_is_told_to) {
    page_rig r;
    scroll_panel<surface_type> p;
    button_type cards[5];
    p.bounds({0, 0, 99, 59});
    for (int i = 0; i < 5; ++i) {
        cards[i].bounds(srect16(int16_t(i * 50), 0, int16_t(i * 50 + 44), 59));
        p.controls().push_back(cards[i]);
    }
    p.margin(5);  // 250 across, so it can go 150
    p.scroll_ways(true, false);
    p.snap(50, 0);
    r.root.controls({&p});
    r.drag(90, 30, 50, 30, 40, 50);  // (the first 10 pixels are to see that it's scrolling)
    r.wait(160);
    r.up();
    r.wait(2000);
    CHECK(p.scroll_x() == 50 && !p.scrolling() && r.right());
    r.drag(50, 30, 75, 30, 25, 50);
    r.wait(160);
    r.up();
    r.wait(2000);
    CHECK_EQ(p.scroll_x(), 50);  // not far enough
    r.swipe(90, 30, 50, 30);
    r.wait(3000);
    CHECK(p.scroll_x() == 150 && r.right());
    // the focus goes to somewhere that it can rest, too
    p.scroll_to(0, 0, false);
    for (int i = 0; i < 5; ++i) {
        CHECK(cards[i].focus());
        r.wait(2000);
        CHECK(p.scroll_x() % 50 == 0 && p.scroll_x() <= i * 50 && p.scroll_x() + 99 >= i * 50 + 44);
    }
    // the end's somewhere to rest, if it isn't on one
    p.margin(25);
    r.drag(90, 30, 66, 30, 24, 50);
    r.wait(160);
    r.up();
    r.wait(2000);
    CHECK_EQ(p.scroll_x(), p.scroll_dimensions().width);
    // and without it, anywhere
    p.snap(0, 0);
    r.drag(50, 30, 70, 30, 20, 50);
    r.wait(160);
    r.up();
    r.wait(2000);
    CHECK(p.scroll_x() % 50 != 0 && p.scroll_x() != p.scroll_dimensions().width && r.right());
}

TEST(tiles_are_swiped_between) {
    page_rig r;
    tile_view<surface_type> v;
    tile_type a(0, 0), b(1, 0), c(2, 0), under(0, 1);
    button_type on_a, on_b;
    v.bounds({0, 0, 99, 79});
    for (button_type* x : {&on_a, &on_b}) x->bounds({10, 10, 59, 39});
    a.controls({&on_a});
    b.controls({&on_b});
    b.background(uix_pixel(0, 90, 0, 255));
    c.background(uix_pixel(0, 0, 90, 255));
    under.background(uix_pixel(90, 0, 0, 255));
    r.root.controls({&v});
    CHECK(v.current() == nullptr && r.right());
    v.tiles({&a, &b, &c, &under});
    CHECK(v.current() == &a && a.visible() && !b.visible() && !under.visible() && r.right());
    CHECK_EQ(b.bounds().x1, 100);
    // a slow drag of less than half goes back
    r.drag(90, 50, 55, 50, 35, 20);
    CHECK(a.visible() && b.visible() && !c.visible() && r.right());
    r.wait(160);
    r.up();
    r.wait(1500);
    CHECK(v.current() == &a && v.scroll_x() == 0 && !b.visible() && r.changes == 0);
    // and of more goes on
    r.drag(95, 50, 35, 50, 30, 20);
    r.wait(160);
    r.up();
    CHECK(v.current() == &b && r.changes == 1);
    r.wait(1500);
    CHECK(v.scroll_x() == 100 && !a.visible() && b.visible() && r.right());
    // a flick's one page, however fast. What it began on gets no click
    r.swipe(50, 20, 15, 20);
    CHECK(v.current() == &c && r.changes == 2 && r.clicks == 0);
    r.wait(1500);
    r.swipe(20, 50, 90, 50);
    r.wait(1500);
    CHECK(v.current() == &b && v.scroll_x() == 100);
    // there's nothing under b
    r.swipe(50, 70, 50, 20);
    r.wait(1500);
    CHECK(v.current() == &b && v.scroll_y() == 0 && r.changes == 3);
    r.swipe(20, 50, 90, 50);
    r.wait(1500);
    r.swipe(50, 70, 50, 20);
    r.wait(1500);
    CHECK(v.current() == &under && v.scroll_y() == 80 && v.scroll_x() == 0 && r.changes == 5 && r.right());
    // stopped on the way, and let go of
    v.current(a, false);
    CHECK(a.visible() && !under.visible() && r.right());
    r.swipe(90, 50, 40, 50);
    CHECK(v.current() == &b);
    r.at(50, 50);
    r.wait(200);
    r.up();
    r.wait(1500);
    CHECK(v.scroll_x() % 100 == 0 && v.scroll_x() == v.current()->column() * 100);
    // it's another size, and on the same one
    v.current(c, false);
    v.bounds({0, 0, 59, 39});
    CHECK(v.current() == &c && v.scroll_x() == 120 && c.dimensions().width == 60 && c.visible() && !b.visible() && r.right());
    v.remove(c);
    CHECK(v.current() == &a && v.scroll_x() == 0 && v.count() == 3 && r.right());
    {
        tile_type gone(2, 0);
        v.add(gone);
        v.current(gone, false);
        CHECK(v.current() == &gone);
    }
    CHECK(v.current() == nullptr && r.right());
    v.current(a, false);
    CHECK(v.current() == &a && r.right());
}

TEST(tiles_with_keys) {
    page_rig r;
    tile_view<surface_type> v;
    tile_type a(0, 0), b(1, 0), c(1, 1);
    button_type on_a, on_b, outside;
    v.bounds({0, 0, 99, 59});
    on_a.bounds({10, 10, 59, 39});
    on_b.bounds({10, 10, 59, 39});
    outside.bounds({0, 65, 49, 85});
    a.controls({&on_a});
    b.controls({&on_b});
    v.tiles({&a, &b, &c});
    r.root.controls({&v, &outside});
    CHECK(v.focus());
    r.tap(key_code::right);
    CHECK(v.current() == &b && r.changes == 1 && v.focused());
    r.wait(1500);
    r.tap(key_code::down);
    CHECK(v.current() == &c);
    r.wait(1500);
    CHECK(c.visible() && !b.visible() && !a.visible() && r.right());
    r.tap(key_code::left);  // there isn't one
    CHECK(v.current() == &c);
    r.tap(key_code::down);
    CHECK(outside.focused() && r.changes == 2);
    // from something in it
    v.current(a, false);
    CHECK(on_a.focus());
    r.tap(key_code::page_down);
    CHECK(v.current() == &b && v.focused());
    r.wait(1500);
    CHECK(!a.visible() && v.focused() && r.right());
    // an encoder gets to what shows, and no other
    v.current(a, false);
    CHECK(r.disp.focus(nullptr));
    r.turn(1);
    CHECK(v.focused());
    r.turn(1);
    CHECK(on_a.focused());
    r.turn(1);
    CHECK(outside.focused());
    r.turn(-2);
    r.push();
    CHECK(v.editing() && r.right());
    r.turn(1);
    CHECK(v.current() == &b);
    r.turn(5);
    CHECK(v.current() == &c && v.editing());
    r.turn(-1);
    r.push();
    r.wait(1500);
    CHECK(v.current() == &b && !v.editing());
    r.turn(1);
    CHECK(on_b.focused() && r.right());
}

TEST(what_is_in_a_tile_has_the_finger_first) {
    page_rig r;
    tile_view<surface_type> v;
    tile_type a(0, 0), b(1, 0);
    slider<surface_type> s;
    scroll_panel<surface_type> p;
    button_type tall;
    v.bounds({0, 0, 99, 79});
    s.bounds({0, 0, 99, 19});
    p.bounds({0, 20, 99, 79});
    tall.bounds({0, 0, 99, 199});
    p.controls({&tall});
    a.controls({&s, &p});
    v.tiles({&a, &b});
    r.root.controls({&v});
    r.swipe(90, 10, 20, 10);
    r.wait(1000);
    CHECK(v.current() == &a && s.value() > 0 && v.scroll_x() == 0);
    r.swipe(50, 70, 50, 30);
    r.wait(1500);
    CHECK(p.scroll_y() > 0 && v.current() == &a);
    r.swipe(90, 50, 30, 50);
    r.wait(1500);
    CHECK(v.current() == &b && r.right());
}

TEST(tabs_choose_pages) {
    page_rig r;
    tab_view<surface_type> t;
    tab_page<surface_type> one("One"), two("Two"), three("Three");
    button_type on_one, on_two;
    t.font(test_font());
    t.font_size(8);
    t.bounds({0, 0, 119, 79});
    r.root.controls({&t});
    CHECK(t.selected() == -1 && t.page_count() == 0 && r.right());
    r.at(20, 5), r.up();
    t.pages({&one, &two, &three});
    on_one.bounds({10, 10, 59, 39});
    on_two.bounds({10, 10, 59, 39});
    one.controls({&on_one});
    two.controls({&on_two});
    CHECK(t.selected() == 0 && t.page_count() == 3 && t.bar_height() == 18 && one.dimensions().height == 62 && r.right());
    r.at(60, 5);
    CHECK(r.right());
    r.up();
    CHECK(t.selected() == 1 && r.changes == 1 && r.clicks == 0);
    r.wait(1500);
    CHECK(two.visible() && !one.visible() && r.right());
    r.at(60, 5), r.up();
    CHECK_EQ(r.changes, 1);
    // swiped
    r.swipe(90, 60, 30, 60);
    CHECK(t.selected() == 2 && r.changes == 2);
    r.wait(1500);
    CHECK(r.right());
    t.selected(0, false);
    CHECK(t.selected() == 0 && r.changes == 2 && one.visible() && r.right());
    t.selected(7);
    CHECK_EQ(t.selected(), 0);
    // keys, and an encoder
    r.tap(key_code::tab);
    r.turn(0);
    CHECK(r.disp.focus(nullptr));
    r.turn(1);
    CHECK(on_one.focused());
    r.turn(1);
    r.push();
    r.turn(1);
    CHECK(t.selected() == 1 && r.changes == 3);
    r.turn(9);
    CHECK(t.selected() == 2 && r.changes == 4 && r.right());
    r.push();
    r.tap(key_code::home);
    CHECK_EQ(t.selected(), 0);
    r.wait(1500);
    CHECK(on_one.focus());
    r.tap(key_code::page_down);
    r.wait(1500);
    CHECK(t.selected() == 1 && !on_one.focused() && r.disp.focused() != nullptr);
    // at the bottom, and another size
    t.at_bottom(true);
    t.bar_height(20);
    CHECK(two.visible() && r.right());
    r.at(20, 70), r.up();
    CHECK_EQ(t.selected(), 0);
    t.bounds({0, 0, 79, 59});
    r.wait(1000);
    CHECK(one.dimensions().height == 40 && one.dimensions().width == 80 && r.right());
    t.pages({&three, &one});
    CHECK(t.selected() == 0 && t.page_count() == 2 && three.visible() && !one.visible() && two.visible() && r.right());
}
