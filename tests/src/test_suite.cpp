// The controls that come with uix: what they do with touches and values, and that drawing only
// what changed is the same as drawing it all
#include "test_rig.hpp"

TEST(button_shows_what_letting_go_would_do) {
    rig r;
    button<surface_type> b;
    label<surface_type> on;
    b.bounds(srect16(10, 10, 69, 39));
    b.font(test_font());
    b.text("OK");
    b.controls({&on});
    on.bounds(srect16(0, 0, 9, 9));
    r.root.controls({&b});
    CHECK(r.right());
    const uint16_t face = r.glass[25 * W + 13];
    r.at(12, 12);  // on the label that's on it
    CHECK(b.pressed() && r.glass[25 * W + 13] != face);
    CHECK(r.right());
    r.at(80, 12);
    CHECK(!b.pressed() && r.glass[25 * W + 13] == face);
    r.at(60, 35);
    CHECK(b.pressed());
    r.up();
    CHECK(!b.pressed() && r.clicks == 1);
    b.enabled(false);
    CHECK(r.right() && r.glass[25 * W + 13] != face);
    r.at(20, 20);
    CHECK(!b.pressed());
    r.up();
    CHECK_EQ(r.clicks, 1);
    // a theme, from what it's in
    b.enabled(true);
    r.root.theme(&light_theme);
    CHECK(&b.theme() == &light_theme && r.right());
    CHECK_EQ(r.glass[25 * W + 13], uint16_t(gfx::convert<px>(light_theme.normal.background.color()).value));
}
TEST(slider_goes_where_it_is_touched) {
    for (int way = 0; way < 2; ++way) {
        rig r;
        slider<surface_type> s;
        s.orientation(way ? uix_orientation::vertical : uix_orientation::horizontal);
        s.bounds(way ? srect16(10, 5, 25, 84) : srect16(10, 10, 109, 25));
        s.range(-50, 50);
        s.step(5);
        r.root.controls({&s});
        CHECK_EQ(s.value(), 0);
        r.at(way ? 15 : 109, way ? 5 : 15);
        CHECK_EQ(s.value(), 50);
        CHECK(s.pressed() && r.changes == 1 && r.right());
        for (int i = 0; i < 100; ++i) {
            r.at(way ? 15 : i, way ? i - 5 : 60);  // (it needn't stay on it)
            CHECK(s.value() % 5 == 0 && s.value() >= -50 && s.value() <= 50);
            CHECK(r.right());
        }
        r.at(way ? 15 : 0, way ? 89 : 15);
        CHECK_EQ(s.value(), -50);
        const int changes = r.changes;
        r.up();
        CHECK(!s.pressed() && r.changes == changes && r.releases == 1 && r.clicks == 0);
        s.value(1000);
        CHECK(s.value() == 50 && r.changes == changes);
        CHECK(r.right());
        s.value(45);
        CHECK(r.update() < 16 * 30);  // not all of it
        s.range(0, 10);
        CHECK(s.value() == 10 && r.right());
        s.range(3, 3);
        CHECK(s.value() == 3 && r.right());
        s.range(INT32_MIN, INT32_MAX);
        s.value(INT32_MAX);
        CHECK(r.right());
        r.at(way ? 15 : 10, way ? 84 : 15);
        CHECK_EQ(s.value(), INT32_MIN);
        r.up();
    }
}
TEST(progress_bar_draws_the_difference) {
    for (int way = 0; way < 2; ++way) {
        rig r;
        progress_bar<surface_type> p;
        p.orientation(way ? uix_orientation::vertical : uix_orientation::horizontal);
        p.bounds(way ? srect16(10, 5, 25, 84) : srect16(10, 10, 109, 25));
        r.root.controls({&p});
        for (int v = 0; v <= 100; v += 7) {
            p.value(v);
            CHECK(r.right());
        }
        p.value(50);
        (void)r.update();
        p.value(51);
        CHECK(r.update() <= 16 * 2);
        CHECK(r.disp.control_at(spoint16(15, 15)) == &r.root);
    }
}
TEST(knob_turns_with_the_finger) {
    rig r;
    knob<surface_type> k;
    k.bounds(srect16(10, 5, 89, 84));
    r.root.controls({&k});
    k.value(50);
    CHECK(r.right());
    r.at(50, 10);  // the top. It doesn't jump
    CHECK(k.value() == 50 && k.pressed());
    r.at(85, 45);  // a quarter turn, which is a third of it
    CHECK(k.value() >= 82 && k.value() <= 85);
    r.at(50, 80);
    CHECK_EQ(k.value(), 100);  // that's as far as it goes
    CHECK(r.right());
    r.at(85, 45);
    r.at(50, 10);
    CHECK(k.value() >= 32 && k.value() <= 35);
    const int v = k.value();
    r.at(49, 44);  // there's no telling, in the middle
    CHECK_EQ(k.value(), v);
    r.up();
    CHECK(!k.pressed() && r.changes > 2 && r.right());
}
TEST(switch_changes_with_a_tap) {
    rig r;
    switch_control<surface_type> s;
    s.bounds(srect16(10, 10, 49, 29));
    r.root.controls({&s});
    const auto tap = [&] {
        r.at(20, 20);
        CHECK(r.right());
        r.up();
        CHECK(r.right());
    };
    tap();
    CHECK(s.value() && r.changes == 1 && r.clicks == 0);
    tap();
    CHECK(!s.value() && r.changes == 2);
    s.value(true);
    CHECK_EQ(r.changes, 2);
    s.orientation(uix_orientation::vertical);
    CHECK(r.right());
    r.at(20, 20);
    r.at(80, 80);
    r.up();
    CHECK(s.value());  // it was let go of somewhere else
}
TEST(label_and_button_icons_go_beside_text) {
    rig r;
    label<surface_type> l;
    r.root.controls({&l});
    l.font(test_font());
    l.color(uix_pixel(255, 255, 255, 255));
    const auto box_of = [&](uint16_t color) {
        srect16 b(W, H, -1, -1);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                if ((r.glass[y * W + x] != 0) != (color != 0)) continue;
                b.x1 = int16_t(x < b.x1 ? x : b.x1), b.y1 = int16_t(y < b.y1 ? y : b.y1), b.x2 = int16_t(x > b.x2 ? x : b.x2), b.y2 = int16_t(y > b.y2 ? y : b.y2);
            }
        return b;
    };
    for (const text_orientation way : {text_orientation::horizontal, text_orientation::vertical_up, text_orientation::vertical_down})
        for (const icon_side side : {icon_side::left, icon_side::right, icon_side::top, icon_side::bottom})
            for (int j = 0; j < 9; ++j) {
                l.text_orientation(way);
                l.text_justify(gfx::text_justify(j));
                l.icon(icon(), side, 3);
                l.autosize(false);
                l.font_size(0);
                l.text("Ab");
                l.bounds(srect16(20, 20, 89, 69));
                CHECK(r.right());
                const srect16 all = box_of(1);
                CHECK(l.bounds().contains(all) && l.actual_font_size().raw >= 256 * 8);
                const bool side_by_side = side == icon_side::left || side == icon_side::right;
                CHECK(side_by_side ? all.width() > 9 + 3 : all.height() > 7 + 3);
                // the icon's a solid block, on its side of everything
                const int x = side == icon_side::left ? all.x1 : side == icon_side::right ? all.x2 - 8 : -1, y = side == icon_side::top ? all.y1 : side == icon_side::bottom ? all.y2 - 6 : -1;
                int solid = 0;
                for (int a = 0; a < (x >= 0 ? H - 7 : W - 9) && !solid; ++a) {
                    int n = 0;
                    for (int v = 0; v < 7; ++v)
                        for (int u = 0; u < 9; ++u) n += r.glass[(x >= 0 ? a + v : y + v) * W + (x >= 0 ? x + u : a + u)] == 0xFFFF;
                    solid = n == 63;
                }
                CHECK(solid == 1);
                // and as big as the two of them
                l.font_size(14);
                l.autosize(true);
                const ssize16 with = l.dimensions();
                CHECK(r.right());
                l.clear_icon();
                const ssize16 without = l.dimensions();
                CHECK(side_by_side ? with.width == without.width + 12 : with.height == without.height + 10);
                l.icon(icon(), side, 3);
                l.text("");
                CHECK(l.dimensions().width == 9 && l.dimensions().height == 7 && r.right());
            }
    // no room for the text
    l.autosize(false);
    l.font_size(0);
    l.text("Ab");
    l.icon(icon(), icon_side::left, 3);
    l.bounds(srect16(20, 20, 28, 26));
    CHECK(r.right() && l.text_dimensions().width == 0);
}
TEST(graph_scrolls_as_a_whole_redraw_would) {
    for (int cached = 0; cached < 3; ++cached) {
        rig r;
        counted heap;
        {
            graph<surface_type> g;
            // (more samples than are worked out at a time, as well)
            const uint16_t samples = cached == 2 ? 300 : 29;
            graph_line a(samples, uix_pixel(255, 0, 0, 255), heap.alloc), b(samples, uix_pixel(0, 255, 0, 160), heap.alloc);
            const int64_t lines = heap.now;
            CHECK_EQ(lines, int64_t(samples) * 4);
            const int w = graph<surface_type>::best_width(100, 29);
            CHECK_EQ(w, 87);
            g.bounds(srect16(10, 10, int16_t(10 + w - 1), 69));
            g.lines({&a, &b});
            if (cached) g.cache_allocator(&heap.alloc);
            r.root.controls({&g});
            uint32_t seed = 1;
            for (int i = 0; i < (cached == 2 ? 330 : 100); ++i) {
                const int n = 1 + int(seed >> 20) % 3;
                for (int k = 0; k < n; ++k) {
                    seed = seed * 1103515245u + 12345u;
                    g.add({int16_t((seed >> 16) % 120 - 10), int16_t((seed >> 24) % 100)});
                }
                (void)r.update();
                // what it's kept is what it would draw from nothing
                static uint16_t was[W * H];
                memcpy(was, r.glass, sizeof(was));
                g.range(0, 100);
                (void)r.update();
                // (but for its left edge: there, what's kept has the lines going on out of it)
                int off = 0;
                for (int q = 0; q < W * H; ++q) off += was[q] != r.glass[q] && (cached != 1 || q % W > 12);
                CHECK_EQ(off, 0);
            }
            CHECK(a.full() && a.size() == samples);
            CHECK_EQ(g.cache_size(), size_t(cached ? w * 60 * 2 : 0));
            CHECK_EQ(heap.now, lines + int64_t(g.cache_size()));
            g.background_color(uix_pixel(255, 255, 255, 255));
            CHECK(r.right());
            g.line_color(a, uix_pixel(0, 0, 255, 255));
            CHECK(r.right());
            g.clear_data();
            CHECK(r.right() && a.size() == 0);
            g.bounds(srect16(0, 0, 1, 1));
            CHECK(r.right());
            g.cache_allocator(nullptr);
            CHECK_EQ(heap.now, lines);
            // no memory: it's drawn straight
            heap.fail = true;
            g.cache_allocator(&heap.alloc);
            g.bounds(srect16(10, 10, 90, 60));
            g.add({1, 2});
            CHECK(r.right() && g.cache_size() == 0 && r.lit() > 100);
            graph_line none(10, uix_pixel(0, 0, 0, 255), heap.alloc);
            none.push_back(1);
            CHECK(none.capacity() == 0 && none.size() == 0);
        }
        CHECK_EQ(heap.now, 0);
    }
}
TEST(image_box_draws_the_same_from_its_cache) {
    static const char file[] = "<svg width='40' height='20' xmlns='http://www.w3.org/2000/svg'><rect width='40' height='20' rx='6' fill='red'/><circle cx='10' cy='10' r='6' fill='white'/></svg>";
    gfx::const_buffer_stream stream((const uint8_t*)file, sizeof(file) - 1);
    gfx::svg_image_decoder decoder(stream);
    CHECK(decoder.initialize() == gfx::gfx_result::success);
    const gfx::vector_image picture(decoder);
    rig r;
    counted heap;
    {
        image_box<surface_type> i;
        i.bounds(srect16(10, 10, 89, 69));
        i.background_color(uix_pixel(0, 0, 64, 255));
        i.image(&picture);
        r.root.controls({&i});
        for (const image_fit fit : {image_fit::contain, image_fit::cover, image_fit::none})
            for (const gfx::rotation turned : {gfx::rotation::none, gfx::rotation::rotate90}) {
                i.fit(fit);
                i.rotation(turned);
                i.cache_allocator(nullptr);
                CHECK(r.right() && !i.cached());
                static uint16_t was[W * H];
                memcpy(was, r.glass, sizeof(was));
                i.cache_allocator(&heap.alloc);
                (void)r.update();
                CHECK(i.cached() && heap.now == 80 * 60 * 2);
                int off = 0;
                for (int k = 0; k < W * H; ++k) off += was[k] != r.glass[k];
                CHECK_EQ(off, 0);
                const int count = heap.count;
                CHECK(r.right() && heap.count == count);
            }
        // it can't be seen through, and there's nothing to put behind it
        i.background_color(uix_pixel(0, 0, 0, 0));
        CHECK(r.right() && !i.cached() && heap.now == 0);
        image_box<surface_type, gfx::rgba_pixel<32>> clear;
        clear.bounds(i.bounds());
        clear.image(&picture);
        clear.cache_allocator(&heap.alloc);
        r.root.controls({&clear});
        CHECK(r.right() && clear.cached());
        CHECK_EQ(r.glass[11 * W + 11], uint16_t(0));
        CHECK(r.glass[40 * W + 80] != 0);
        heap.fail = true;
        clear.image(&picture);
        CHECK(r.right() && !clear.cached() && r.lit() > 100);
    }
    CHECK_EQ(heap.now, 0);
}
TEST(codes_take_what_they_can) {
    counted heap;
    {
        rig r;
        qr_code<surface_type> q(heap.alloc);
        r.root.controls({&q});
        q.bounds(srect16(0, 0, 89, 89));
        CHECK(r.right() && q.modules() == 0);
        CHECK(q.text("HELLO WORLD", qr_correction::quartile) == uix_result::success);
        CHECK(q.modules() == 21 && r.right() && heap.now == 56);
        CHECK_EQ(heap.count, 1);  // the working memory was on the stack
        static char big[2955];
        memset(big, 'a', sizeof(big) - 1);
        CHECK(q.text(big, qr_correction::low) == uix_result::out_of_memory && q.modules() == 0);
        big[2953] = 0;
        CHECK(q.text(big, qr_correction::low) == uix_result::success && q.modules() == 177);
        heap.fail = true;
        CHECK(q.text(big, qr_correction::low) == uix_result::out_of_memory && q.modules() == 0);
        CHECK(q.text("ok") == uix_result::success);  // it fits in what there is
        CHECK(q.text(nullptr) == uix_result::success && q.modules() == 0 && r.right());
        barcode<surface_type> b;
        r.root.controls({&b});
        b.bounds(srect16(0, 0, 119, 39));
        CHECK(b.text("400638133393", barcode_type::ean13) == uix_result::success && b.modules() == 95);
        CHECK(b.text("4006381333931", barcode_type::ean13) == uix_result::success);
        CHECK(b.text("4006381333932", barcode_type::ean13) == uix_result::invalid_argument && b.modules() == 0);
        CHECK(b.text("40063813339x", barcode_type::ean13) == uix_result::invalid_argument);
        CHECK(b.text("Ab1") == uix_result::success && b.modules() == 11 * 5 + 13 && r.right() && r.lit() > 0);
        b.orientation(uix_orientation::vertical);
        CHECK(r.right());
        CHECK(b.text("\xC3\xA9") == uix_result::invalid_argument);
        CHECK(b.text("1234567890123456789012345678901234567890123456789") == uix_result::out_of_memory);
    }
    CHECK_EQ(heap.now, 0);
}
TEST(battery_and_painter) {
    rig r;
    battery<surface_type> b;
    painter<surface_type> p;
    r.root.controls({&b, &p});
    b.bounds(srect16(5, 5, 64, 34));
    p.bounds(srect16(70, 5, 89, 24));
    p.on_paint_callback([](surface_type& to, const paint_context& context, void*) { (void)gfx::draw::fast_filled_rectangle(to, context.clip, gfx::color<px>::red); });
    for (int way = 0; way < 2; ++way) {
        for (int v = 0; v <= 100; v += 5) {
            b.level(uint8_t(v));
            b.charging(v % 2 != 0);
            CHECK(r.right());
        }
        b.orientation(uix_orientation::vertical);
    }
    b.level(255);
    CHECK_EQ(int(b.level()), 100);
    CHECK_EQ(r.glass[10 * W + 75], uint16_t(gfx::convert<px>(gfx::color<gfx::rgb_pixel<24>>::red).value));
}

TEST(scroll_panel_follows_goes_on_and_springs_back) {
    rig r;
    scroll_panel<surface_type> p;
    button<surface_type> b[6];
    r.root.controls({&p});
    p.bounds(srect16(10, 10, 109, 79));
    for (int i = 0; i < 6; ++i) {
        b[i].bounds(srect16(0, int16_t(i * 40), 99, int16_t(i * 40 + 36)));
        b[i].font(test_font());
        b[i].text("x");
        p.controls().push_back(b[i]);
    }
    p.margin(3);
    CHECK_EQ(p.scroll_dimensions().height, 170);
    CHECK_EQ(p.scroll_dimensions().width, 3);
    p.scroll_ways(false, true);
    CHECK(p.scroll_dimensions().width == 0 && r.right());
    // a tap's still a tap, even if it wobbles
    r.drag(50, 20, 54, 24, 3, 16);
    CHECK(b[0].pressed());
    r.up();
    CHECK(r.clicks == 1 && !p.scrolling() && p.scroll_y() == 0);
    // then it takes the finger, from where it is by then
    r.drag(50, 70, 50, 40, 6, 16);
    CHECK(!b[1].pressed() && p.scrolling());
    CHECK(p.scroll_y() >= 15 && p.scroll_y() <= 30);
    CHECK(r.right());
    const int at = p.scroll_y();
    // stopped, and let go of: it stays
    r.wait(200);
    r.up();
    r.wait(800);
    CHECK(p.scroll_y() == at && !p.scrolling() && r.clicks == 1 && r.right());
    // what's in it is where it's drawn
    CHECK(r.disp.control_at(spoint16(50, int16_t(10 + 40 * 2 + 5 - at))) == &b[2]);
    const spoint16 zero = b[2].to_local(spoint16(10, 10));
    CHECK(zero.x == 0 && zero.y == at - 80);
    b[2].invalidate();
    CHECK(r.update() > 0 && r.right());
    // a flick goes on, and slows down
    r.drag(50, 70, 50, 40, 3, 16);
    const int let_go = p.scroll_y();
    r.up();
    CHECK(p.scrolling());
    r.wait(100);
    const int soon = p.scroll_y();
    CHECK(soon > let_go + 20);
    r.wait(3000);
    CHECK(p.scroll_y() >= soon && !p.scrolling() && !r.disp.dirty());
    CHECK(r.disp.state() == update_state::idle && r.right());
    // past the end it's a third as far, and it comes back
    p.scroll_to(0, 9999, false);
    CHECK_EQ(p.scroll_y(), 170);
    r.drag(50, 70, 50, 10, 10, 16);
    CHECK(p.scroll_y() > 175 && p.scroll_y() < 195 && r.right());
    r.wait(200);
    r.up();
    r.wait(1500);
    CHECK_EQ(p.scroll_y(), 170);
    r.drag(50, 15, 50, 75, 2, 16);
    r.up();
    r.wait(3000);
    r.drag(50, 15, 50, 75, 2, 16);
    r.up();
    for (int i = 0; i < 40; ++i) {
        r.wait(16);
        CHECK(p.scroll_y() > -70);
    }
    r.wait(3000);
    CHECK_EQ(p.scroll_y(), 0);
    // touching it while it goes stops it, and presses nothing
    r.drag(50, 70, 50, 20, 2, 16);
    r.up();
    r.wait(32);
    const int clicks = r.clicks;
    r.at(50, 40);
    const int stopped = p.scroll_y();
    r.wait(100);
    r.up();
    r.wait(1000);
    CHECK(p.scroll_y() == stopped && r.clicks == clicks);
    // gradually, and however slow the display is
    p.scroll_to(0, 0, false);
    p.scroll_to(0, 100);
    r.wait(48);
    CHECK(p.scroll_y() > 10 && p.scroll_y() < 90);
    r.wait(1000);
    CHECK_EQ(p.scroll_y(), 100);
    // less in it
    p.controls().remove(b[5]);
    p.controls().remove(b[4]);
    p.bounds(srect16(10, 10, 109, 78));
    r.wait(1000);
    CHECK_EQ(p.scroll_y(), 160 - 69);
    CHECK(r.right());
}
TEST(scrolling_goes_as_far_whatever_the_frame_rate) {
    int ends[2];
    for (int slow = 0; slow < 2; ++slow) {
        rig r;
        scroll_panel<surface_type> p;
        panel<surface_type> tall;
        r.root.controls({&p});
        p.controls({&tall});
        p.bounds(srect16(0, 0, 99, 79));
        tall.bounds(srect16(0, 0, 99, 9999));
        r.drag(50, 75, 50, 15, 6, 16);
        r.points.count = 0;
        for (int t = 0; t < 4000; t += slow ? 100 : 5) {
            r.time += slow ? 100 : 5;
            (void)r.update();
        }
        ends[slow] = p.scroll_y();
        CHECK(!p.scrolling());
    }
    CHECK(ends[0] > 200 && abs(ends[0] - ends[1]) * 10 < ends[0]);
}
TEST(scrolling_inside_of_scrolling) {
    rig r;
    scroll_panel<surface_type> outer, inner, strip;
    panel<surface_type> tall, taller, wide;
    slider<surface_type> level, upright;
    r.root.controls({&outer});
    outer.bounds(srect16(0, 0, 119, 89));
    outer.controls({&inner, &strip, &level, &upright, &tall});
    tall.touchable(false);
    tall.bounds(srect16(0, 0, 9, 299));
    inner.bounds(srect16(0, 0, 59, 49));
    inner.controls({&taller});
    taller.bounds(srect16(0, 0, 59, 79));
    strip.bounds(srect16(60, 0, 119, 29));
    strip.controls({&wide});
    wide.bounds(srect16(0, 0, 199, 29));
    level.bounds(srect16(60, 30, 119, 45));
    upright.orientation(uix_orientation::vertical);
    upright.bounds(srect16(100, 50, 115, 89));
    const auto reset = [&] {
        r.up();
        r.wait(2000);
        outer.scroll_to(0, 0, false);
        inner.scroll_to(0, 0, false);
        strip.scroll_to(0, 0, false);
    };
    // the inner one, while it can
    r.drag(30, 45, 30, 15, 6, 16);
    CHECK(inner.scroll_y() > 0 && outer.scroll_y() == 0);
    reset();
    inner.scroll_to(0, 999, false);
    r.drag(30, 45, 30, 15, 6, 16);
    CHECK(inner.scroll_y() == 30 && outer.scroll_y() > 0);
    reset();
    // each its own way
    r.drag(100, 15, 65, 17, 6, 16);
    CHECK(strip.scroll_x() > 0 && outer.scroll_y() == 0);
    reset();
    r.drag(90, 28, 88, 2, 6, 16);
    CHECK(strip.scroll_x() == 0 && outer.scroll_y() > 0);
    reset();
    // a slider keeps its own way, even when it wanders
    r.drag(70, 38, 110, 38, 6, 16);
    r.drag(110, 38, 80, 80, 6, 16);
    CHECK(level.pressed() && level.value() > 0 && outer.scroll_y() == 0);
    reset();
    r.drag(70, 40, 70, 5, 6, 16);
    CHECK(!level.pressed() && outer.scroll_y() > 0);
    reset();
    r.drag(108, 85, 108, 55, 6, 16);
    CHECK(upright.pressed() && upright.value() > 50 && outer.scroll_y() == 0);
    reset();
    // taken away in the middle of it
    r.drag(30, 45, 30, 15, 6, 16);
    outer.controls().remove(inner);
    r.at(30, 10);
    r.up();
    r.wait(1000);
    outer.controls().push_back(inner);
    CHECK(!inner.scrolling() && r.right());
    {
        scroll_panel<surface_type> brief;
        panel<surface_type> t;
        r.root.controls().push_back(brief);
        brief.bounds(srect16(0, 0, 119, 89));
        brief.controls().push_back(t);
        t.bounds(srect16(0, 0, 9, 999));
        r.drag(30, 45, 30, 15, 6, 16);
        CHECK(brief.scrolling());
    }
    r.at(30, 5);
    r.up();
    CHECK(r.right());
}
TEST(list_only_draws_what_shows) {
    rig r;
    list<surface_type> l;
    struct asked {
        size_t low = 99999, high = 0;
    } a;
    r.root.controls({&l});
    l.bounds(srect16(10, 10, 109, 69));
    l.font(test_font());
    l.font_size(10);
    CHECK_EQ(l.row_height(), 20);
    l.items([](size_t i, void* s) -> const char* {
        asked& a = *(asked*)s;
        a.low = i < a.low ? i : a.low, a.high = i > a.high ? i : a.high;
        static char text[16];
        snprintf(text, sizeof(text), "%d", int(i));
        return text;
    }, 50000, &a);
    CHECK(r.right() && a.low == 0 && a.high <= 3);
    // it isn't selectable, but it says what was tapped
    r.at(50, 45);
    CHECK(r.right());
    r.up();
    CHECK(l.selected() == 1 && r.clicks == 1 && r.changes == 0);
    l.selectable(true);
    CHECK(r.right());
    r.at(50, 65);
    r.up();
    CHECK(l.selected() == 2 && r.changes == 1 && r.clicks == 2);
    r.at(50, 65);
    r.up();
    CHECK_EQ(r.changes, 1);
    // scrolled by touch, which isn't a tap
    r.drag(50, 60, 50, 20, 6, 16);
    CHECK(l.scroll_y() > 0 && r.right());
    r.up();
    r.wait(3000);
    CHECK(l.selected() == 2 && r.clicks == 3);
    a = asked();
    l.show(40000, false);
    CHECK(r.right() && l.scroll_y() == 40001 * 20 - 60 && a.low >= 39997 && a.high <= 40001);
    r.at(50, 25);
    r.up();
    CHECK_EQ(l.selected(), 39998);
    l.show(39999, false);
    CHECK_EQ(l.scroll_y(), 40001 * 20 - 60);  // it was showing
    static const char* const few[] = {"one", "two"};
    l.items(few);
    CHECK(l.selected() == -1 && l.scroll_y() == 0 && r.right() && !strcmp(l.item(1), "two") && l.item(2) == nullptr);
    r.at(50, 60);  // past the last
    r.up();
    CHECK_EQ(l.selected(), -1);
    l.items(few, 0);
    CHECK(r.right());
}
TEST(drop_down_opens_over_everything) {
    rig r;
    panel<surface_type> in;
    button<surface_type> under;
    static const char* const items[] = {"red", "green", "blue", "white", "black", "gray", "pink", "teal"};
    {
        drop_down<surface_type> d;
        r.root.controls({&in, &under});
        in.bounds(srect16(20, 5, 99, 30));
        in.controls({&d});
        d.bounds(srect16(5, 2, 69, 21));
        under.bounds(srect16(0, 40, 119, 89));
        d.items().font(test_font());
        d.items().font_size(8);
        d.items().items(items);
        d.hint("pick");
        d.rows(3);
        const auto tap = [&](int x, int y) {
            r.at(x, y);
            CHECK(r.right());
            r.up();
            CHECK(r.right());
        };
        CHECK(!d.is_open() && d.selected() == -1);
        tap(40, 15);
        CHECK(d.is_open() && r.clicks == 0);
        CHECK(d.items().bounds().x1 == 25 && d.items().bounds().y1 == 27 && d.items().bounds().height() == 3 * 16);
        // the list, and not what's under it
        tap(40, 50);
        CHECK(!d.is_open() && d.selected() == 1 && r.changes == 1 && r.clicks == 0);
        tap(40, 15);
        tap(40, 50);  // the same one again
        CHECK(!d.is_open() && r.changes == 1);
        // outside of it
        tap(40, 15);
        tap(3, 80);
        CHECK(!d.is_open() && r.clicks == 0 && d.selected() == 1);
        tap(40, 15);
        r.drag(40, 65, 40, 35, 5, 16);
        CHECK(d.is_open() && d.items().scroll_y() > 0);
        r.up();
        r.wait(3000);
        CHECK(d.is_open() && d.selected() == 1);
        d.close();
        CHECK(!d.is_open() && r.right());
        // from the bottom, it goes up, and the choice shows
        in.bounds(srect16(20, 60, 99, 85));
        d.selected(7);
        d.open();
        CHECK(r.right() && d.items().bounds().y2 == 61 && d.items().scroll_y() == 5 * 16);
        CHECK(r.changes == 1);
        // where what it's in has been scrolled to
        d.close();
        scroll_panel<surface_type> s;
        s.bounds(srect16(0, 0, 119, 89));
        r.root.controls({&s});
        s.controls({&in});
        in.bounds(srect16(20, 200, 99, 225));
        s.scroll_to(0, 999, false);
        d.open();
        CHECK_EQ(d.items().bounds().y2, 200 + 2 - s.scroll_y() - 1);
        CHECK(r.right());
        r.root.controls().clear();
    }
    CHECK(r.right());
    // one that goes away while it's open
    {
        drop_down<surface_type> d;
        r.root.controls({&d});
        d.bounds(srect16(0, 0, 60, 20));
        d.items().items(items);
        d.open();
        CHECK(d.is_open());
    }
    CHECK(r.root.first() == nullptr && r.right());
}
TEST(graph_and_list_are_containers) {
    int16_t memory[4], memory2[4];
    graph_line a(memory, 4, uix_pixel(255, 0, 0, 255)), b(memory2, 4, uix_pixel(0, 255, 0, 255));
    CHECK(a.empty() && a.begin() == a.end());
    for (int16_t i = 1; i <= 6; ++i) a.push_back(i);  // (the first two are lost)
    int sum = 0, last = 2;
    bool rising = true;
    for (int16_t s : a) {
        rising = rising && s == ++last;
        sum += s;
    }
    CHECK(rising && sum == 3 + 4 + 5 + 6);
    CHECK(a.full() && a.front() == 3 && a.back() == 6 && a.end() - a.begin() == 4);
    graph<surface_type> g;
    CHECK(g.lines().empty() && g.lines().size() == 0);
    g.lines({&a, &b});
    CHECK(g.lines().size() == 2 && &g.lines().front() == &a);
    g.add({7, 70});
    int newest = 0;
    for (graph_line& l : g.lines()) newest += l.back();
    CHECK_EQ(newest, 77);

    list<surface_type> l;
    CHECK(l.items().empty());
    static const char* const numbers[] = {"one", "two", "three"};
    l.items(numbers);
    size_t letters = 0;
    for (const char* t : l.items()) letters += strlen(t);
    CHECK_EQ(letters, size_t(11));
    CHECK(l.items().size() == 3 && strcmp(l.items()[1], "two") == 0 && strcmp(l.items().back(), "three") == 0);
    l.items([](size_t i, void*) { return i % 2 != 0 ? "odd" : "even"; }, 5);
    int odd = 0;
    for (const char* t : l.items()) odd += strcmp(t, "odd") == 0;
    CHECK_EQ(odd, 2);
}
