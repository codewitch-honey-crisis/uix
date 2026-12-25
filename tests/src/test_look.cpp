// Paints, shadows, what's behind everything, the gauge, and graphs whose lines aren't the same length
#include <thread>

#include "test_rig.hpp"

namespace {
uint16_t raw(int r, int g, int b) { return uint16_t(gfx::convert<px>(uix_pixel(uint8_t(r), uint8_t(g), uint8_t(b), 255)).value); }
int red(uint16_t p) { return p >> 11; }
int blue(uint16_t p) { return p & 31; }
}  // namespace

TEST(what_is_under_everything) {
    rig r;
    for (uint16_t& p : r.glass) p = 0x1234;
    memset(r.buffer, 0x5A, sizeof(r.buffer));
    r.root.background(uix_paint());  // nothing
    r.disp.background_color(px(31, 0, 0));
    CHECK(r.right() && r.glass[0] == 0xF800 && r.glass[W * H - 1] == 0xF800);
    // half of something is half of that, and half of what's under it
    r.root.background(uix_pixel(0, 0, 255, 128));
    (void)r.update();
    CHECK(red(r.glass[0]) > 13 && red(r.glass[0]) < 18 && blue(r.glass[0]) > 13 && blue(r.glass[0]) < 18);
    CHECK(r.right());
    r.root.background(uix_pixel(0, 0, 255, 255));
    CHECK(r.right() && r.glass[0] == 0x001F);
}

TEST(paints_in_styles) {
#ifndef UIX_NO_PAINTS
    static constexpr uix_stop stops[] = {{0, uix_pixel(255, 0, 0, 255)}, {1, uix_pixel(0, 0, 255, 255)}};
    static constexpr uix_paint down(stops), across(stops, gradient_fit::across);
    CHECK(!down.solid() && down.opaque() && !down.empty() && down != across && down == uix_paint(stops));
    CHECK(uix_paint(px(31, 0, 0)).color() == uix_pixel(255, 0, 0, 255) && uix_paint().empty());
    rig r;
    r.root.background(down);
    CHECK(r.right() && r.glass[0] == 0xF800 && r.glass[(H - 1) * W] == 0x001F && red(r.glass[H / 2 * W]) > 10 && blue(r.glass[H / 2 * W]) > 10);
    CHECK(r.root.opaque());
    r.root.background(across);
    CHECK(r.right() && r.glass[0] == 0xF800 && r.glass[W - 1] == 0x001F && r.glass[(H - 1) * W] == 0xF800);
    r.root.background({stops, gradient_fit::outward});
    CHECK(r.right() && red(r.glass[H / 2 * W + W / 2]) >= 30 && blue(r.glass[0]) >= 29);
    r.root.background({stops, gradient_fit::diagonal});
    CHECK(r.right());
    // on every control there is, whole and in parts
    r.root.background(uix_pixel(0, 0, 0, 255));
    static control_theme t = default_theme;
    static gfx::static_bitmap<px, 4, 4> tile;
    (void)tile.fill(rect16(0, 0, 3, 3), px(0, 63, 0));
    (void)tile.fill(rect16(0, 0, 1, 1), px(31, 63, 31));
    static const texture_paint tiled(tile);
    static const gfx::linear_gradient<uix_pixel> line(gfx::spoint16(0, 0), gfx::spoint16(20, 0), stops);
    for (control_style* s : {&t.normal, &t.pressed, &t.focused, &t.hovered, &t.disabled}) {
        s->background = down;
        s->border = across;
        s->foreground = across;
        s->accent = tiled;
        s->handle.background = line;
        s->handle.border = uix_pixel(255, 255, 0, 255);
        s->handle.radius = 2;
    }
    r.root.theme(&t);
    button<surface_type> b;
    label<surface_type> l;
    slider<surface_type> s;
    switch_control<surface_type> w;
    knob<surface_type> k;
    gauge<surface_type> g;
    battery<surface_type> power;
    icon_box<surface_type> i;
    list<surface_type> rows;
    static const char* const items[] = {"One", "Two", "Three"};
    b.font(test_font());
    b.text("Go");
    b.icon(icon());
    b.bounds({2, 2, 49, 25});
    l.font(test_font());
    l.text("Text");
    l.bounds({52, 2, 89, 21});
    s.value(50);
    s.bounds({2, 28, 61, 41});
    w.value(true);
    w.bounds({64, 28, 93, 41});
    k.value(40);
    k.bounds({2, 44, 31, 73});
    g.value(60);
    g.pointer(gauge_pointer::both);
    g.marks(5);
    g.bounds({34, 44, 63, 73});
    power.level(50);
    power.charging(true);
    power.bounds({2, 76, 31, 87});
    i.icon(icon());
    i.bounds({92, 2, 103, 13});
    rows.font(test_font());
    rows.font_size(8);
    rows.items(items);
    rows.selectable(true);
    rows.selected(1);
    rows.bounds({66, 44, 117, 87});
    r.root.controls({&b, &l, &s, &w, &k, &g, &power, &i, &rows});
    CHECK(r.right());
    CHECK(r.glass[34 * W + 20] == 0x07E0 || r.glass[34 * W + 20] == 0xFFFF);  // the slider's tiled
    s.value(80);
    g.value(20);
    CHECK(r.right());
    r.at(20, 10);
    CHECK(b.pressed() && r.right());
    r.up();
#endif
}

TEST(shadows_are_outside_of_controls) {
#ifndef UIX_NO_SHADOWS
    rig r;
    r.root.background(uix_pixel(255, 255, 255, 255));
    static control_theme t = light_theme;
    for (control_style* s : {&t.normal, &t.focused, &t.hovered, &t.disabled, &t.pressed}) {
        s->shadow_color = uix_pixel(0, 0, 0, 160);
        s->shadow = shadow_style({0, 3}, 6);
    }
    t.pressed.shadow = shadow_style({0, 1}, 2);
    r.root.theme(&t);
    button<surface_type> b;
    b.bounds({40, 30, 79, 49});
    r.root.controls({&b});
    CHECK(r.right());
    CHECK(r.glass[52 * W + 60] != 0xFFFF && r.glass[0] == 0xFFFF);  // just under it
    // it's drawn again with it, wherever it goes
    b.bounds({10, 10, 49, 29});
    CHECK(r.right() && r.glass[52 * W + 60] == 0xFFFF);
    r.at(20, 20);
    CHECK(b.pressed() && r.right());
    r.up();
    CHECK(r.right());
    b.visible(false);
    CHECK(r.right() && r.lit() == W * H);
    for (const uint16_t p : r.glass) CHECK_EQ(p, 0xFFFFu);
    b.visible(true);
    CHECK(r.right());
    // a card, that something's in, on a panel that scrolls
    panel<surface_type> card;
    scroll_panel<surface_type> page;
    card.framed(true);
    card.bounds({10, 20, 89, 59});
    page.bounds({0, 0, W - 1, H - 1});
    page.margin(60);
    r.root.controls({&page});
    page.controls({&card});
    b.bounds({5, 5, 34, 24});
    card.controls({&b});
    CHECK(r.right() && !card.opaque());
    CHECK(r.glass[63 * W + 50] != 0xFFFF);
    page.scroll_to(0, 12, false);
    CHECK(r.right());
    r.root.theme(nullptr);
    CHECK(r.right() && r.glass[(63 - 12) * W + 50] == 0xFFFF);
    // into it
    uint8_t radius = 0;
    t.normal.shadow = shadow_style({0, 2}, 4).as_inset();
    r.root.theme(&t);
    CHECK(r.right() && b.cast_shadow(&radius) == nullptr);
    card.controls().remove(b);
    CHECK(r.right());
#endif
}

TEST(handles_have_a_style_of_their_own) {
    rig r;
    static control_theme t = default_theme;
    slider<surface_type> s;
    s.bounds({10, 10, 109, 29});
    r.root.theme(&t);
    r.root.controls({&s});
    CHECK(r.right());
    const uint16_t round = r.glass[10 * W + 10];
    t.normal.handle.radius = 0;
    t.normal.handle.border_width = 0;
    t.normal.handle.background = uix_pixel(255, 0, 0, 255);
    s.invalidate();
    CHECK(r.right() && round == 0 && r.glass[10 * W + 10] == 0xF800);
    t.normal.handle.shadow_color = uix_pixel(255, 255, 255, 255);
    t.normal.handle.shadow = shadow_style({0, 0}, 2);
    s.invalidate();
#ifndef UIX_NO_SHADOWS
    CHECK(r.right() && r.glass[10 * W + 10] != 0xF800);
#endif
    s.value(50);
    CHECK(r.right());
}

TEST(switches_can_be_square) {
    rig r;
    static control_theme t = default_theme;
    switch_control<surface_type> s;
    s.bounds({10, 10, 49, 29});
    r.root.theme(&t);
    r.root.controls({&s});
    CHECK(r.right() && r.glass[10 * W + 10] == 0 && r.glass[29 * W + 49] == 0);  // round, to begin with
    t.normal.track_radius = t.normal.handle.radius = 0;
    s.invalidate();
    const uint16_t edge = uint16_t(gfx::convert<px>(t.normal.border.color()).value);
    CHECK(r.right() && r.glass[10 * W + 10] == edge && r.glass[29 * W + 49] == edge && r.glass[12 * W + 12] != 0);
#ifndef UIX_NO_SHADOWS
    // and its shadow with it
    r.root.background(uix_pixel(255, 255, 255, 255));
    t.normal.shadow_color = uix_pixel(0, 0, 0, 255);
    t.normal.shadow = shadow_style({0, 0}, 0, 3);
    s.invalidate();
    CHECK(r.right() && r.glass[7 * W + 7] == 0 && r.glass[6 * W + 6] == 0xFFFF);
#endif
}

TEST(icons_without_text_are_in_the_middle) {
    rig r;
    label<surface_type> l;
    l.bounds({0, 0, 40, 30});
    l.text_justify(text_justify::top_left);
    l.icon(icon());
    r.root.controls({&l});
    CHECK(r.right() && r.glass[0] == 0 && r.glass[15 * W + 20] != 0);
    const auto lit = [&](int x1, int x2) {
        int n = 0;
        for (int y = 0; y < H; ++y)
            for (int x = x1; x <= x2; ++x) n += r.glass[y * W + x] != 0;
        return n;
    };
    CHECK(lit(16, 24) == 63 && r.lit() == 63);
    l.font(test_font());
    l.font_size(8);
    l.text("Hi");
    CHECK(r.right() && lit(0, 8) == 63);  // with text, they're justified together
}

TEST(gauges_point) {
    rig r;
    gauge<surface_type> g;
    g.bounds({10, 5, 89, 84});
    r.root.controls({&g});
    CHECK(!g.touchable() && !g.focusable() && g.pointer() == gauge_pointer::arc);
    const auto count = [&](uix_pixel c) {
        int n = 0;
        for (const uint16_t p : r.glass) n += p == uint16_t(gfx::convert<px>(c).value);
        return n;
    };
    const uix_pixel accent = default_theme.normal.accent.color(), ink = default_theme.normal.foreground.color();
    CHECK(r.right() && count(accent) == 0);
    g.value(50);
    CHECK(r.right());
    const int half = count(accent);
    g.value(100);
    CHECK(r.right());
    const int all = count(accent);
    CHECK(half > 100 && all > half * 19 / 10 && all < half * 21 / 10 && count(ink) == 0);
    g.pointer(gauge_pointer::needle);
    CHECK(r.right() && count(accent) < 30 && count(ink) > 30);
    // straight up, half way
    g.value(50);
    CHECK(r.right());
    const uint16_t white = uint16_t(gfx::convert<px>(ink).value);
    CHECK(r.glass[25 * W + 49] == white || r.glass[25 * W + 50] == white);
    g.marks(11);
    g.pointer(gauge_pointer::both);
    CHECK(r.right());
    for (int v = 0; v <= 100; v += 7) {
        g.value(v);
        g.angles(int16_t(v * 5 - 200), int16_t(1 + v * 4));
        CHECK(r.right());
    }
    // any kind of number, and floats if gfx has them
    g.angles(gfx::fixed16_16::from_raw(180 * 65536 + 32768), 90);
    CHECK(g.start_angle().raw == 180 * 65536 + 32768 && g.sweep().raw == 90 * 65536);
    g.line_width(gfx::fixed24_8::from_raw(640));
    CHECK(r.right() && g.line_width().raw == 640);
#ifndef GFX_NO_FLOATING_POINT
    g.angles(180.5f, 90.25);
    g.line_width(2.5f);
    CHECK(r.right() && g.start_angle().raw == 180 * 65536 + 32768 && g.sweep().raw == 90 * 65536 + 16384 && g.line_width().raw == 640);
#endif
    g.angles(-90, 1000);
    CHECK(r.right() && g.sweep().raw == 360 * 65536);
    g.angles(0, -5);
    CHECK(r.right() && g.sweep().raw == 65536);
    g.bounds({0, 0, 3, 3});
    CHECK(r.right());
}

TEST(graph_lines_of_different_lengths) {
    counted c;
    for (int pass = 0; pass < 3; ++pass) {
        rig r;
        graph_line longest(41, uix_pixel(0, 255, 0, 255)), shorter(21, uix_pixel(255, 0, 0, 255)), shortest(6, uix_pixel(0, 0, 255, 255));
        graph<surface_type> g;
        g.lines({&longest, &shorter, &shortest});
        g.grid(0, 0);
        g.line_width(pass == 0 ? gfx::fixed24_8::from_raw(384) : gfx::fixed24_8::from_raw(256));
        g.background_color(uix_pixel(0, 0, 0, 255));
        // samples 2 pixels apart, or not a whole number
        g.bounds(srect16(5, 5, int16_t(5 + (pass == 2 ? 90 : 83) - 1), 64));
        if (pass != 0) g.cache_allocator(&c.alloc);
        r.root.controls({&g});
        for (int i = 0; i < 100; ++i) {
            g.add({int16_t(20 + i % 7), int16_t(50 + i % 5), int16_t(80 + i % 3)});
            if (i % 3 != 0) CHECK(r.right());
            // all of it drawn from nothing looks like what was kept
            if (pass == 1 && i > 45 && i % 9 == 0) {
                static uint16_t kept[W * H];
                (void)r.update();
                memcpy(kept, r.glass, sizeof(kept));
                g.cache_allocator(nullptr);
                (void)r.update();
                int off = 0;
                for (int y = 0; y < H; ++y)
                    for (int x = 9; x < W; ++x) off += kept[y * W + x] != r.glass[y * W + x];  // (but for where the longest one begins)
                CHECK_EQ(off, 0);
                g.cache_allocator(&c.alloc);
            }
        }
        if (pass != 1) continue;
        // where each begins: 20 samples back from the end, and 5
        const auto first = [&](uint16_t mask) {
            for (int x = 0; x < W; ++x)
                for (int y = 0; y < H; ++y)
                    if ((r.glass[y * W + x] & mask) != 0 && (r.glass[y * W + x] & ~mask) == 0) return x;
            return -1;
        };
        const int end = 5 + 81;
        CHECK(first(raw(0, 255, 0)) <= 8);
        CHECK(first(raw(255, 0, 0)) >= end - 42 && first(raw(255, 0, 0)) <= end - 38);
        CHECK(first(raw(0, 0, 255)) >= end - 12 && first(raw(0, 0, 255)) <= end - 8);
    }
    CHECK_EQ(c.now, 0);
}

TEST(a_display_for_each_thread) {
    const auto run = [](int* out_bad) {
        rig r;
        button<surface_type> b;
        slider<surface_type> s;
        label<surface_type> l;
        // (a font reads its stream as it's drawn, so each has its own)
        gfx::const_buffer_stream stream(monoxbold_data, sizeof(monoxbold_data));
        gfx::ttf_font_decoder decoder(stream);
        *out_bad += decoder.initialize() != gfx::gfx_result::success;
        gfx::vector_font face(decoder);
        b.font(face);
        b.text("Go");
        b.bounds({2, 2, 49, 25});
        s.bounds({2, 30, 100, 45});
        l.font(face);
        l.text("Text");
        l.bounds({52, 2, 100, 25});
        r.root.controls({&b, &s, &l});
        for (int i = 0; i < 40; ++i) {
            s.value(i * 2);
            l.color(uix_pixel(uint8_t(i * 6), 200, 90, 255));
            r.at(i, 10);
            r.up();
            *out_bad += !r.right();
        }
    };
    int bad[2] = {};
    std::thread one(run, &bad[0]), two(run, &bad[1]);
    one.join();
    two.join();
    CHECK(bad[0] == 0 && bad[1] == 0);
}

TEST(the_clock_goes) {
    const uint32_t from = milliseconds();
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    const uint32_t gone = milliseconds() - from;
    CHECK(gone >= 25 && gone < 5000);
}
