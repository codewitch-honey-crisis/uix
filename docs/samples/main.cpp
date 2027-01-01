// Draws the pictures in docs/images. Each function here is one picture, named as its file is. What's on the
// displays in them is drawn by uix, and gfx adds the notes around them.
//
//   uix_doc_samples [name]      all of them, or just one
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <gfx.hpp>
#include <uix.hpp>

#include "../../tests/data/monoxbold_data.hpp"
#include "png_out.hpp"

using pixel_t = gfx::rgb_pixel<24>;
using display_type = uix::display<pixel_t>;
using surface_type = display_type::surface_type;

#include "examples.hpp"

using namespace uix;
namespace draw = gfx::draw;
using canvas_t = gfx::bitmap<pixel_t>;

#define FONT_FILE(name) UIX_DOC_ASSETS "/test_fonts/" name
#define IMAGE_FILE(name) UIX_DOC_ASSETS "/test_images/" name

static const pixel_t paper(250, 250, 252), ink(38, 44, 58), faint(110, 118, 134), mark(214, 66, 72);
static const uix_pixel night(16, 18, 22, 255), day(250, 251, 253, 255), quiet(160, 170, 184, 255), white(255, 255, 255, 255);
static const uix_pixel teal(38, 198, 218, 255), orange(255, 167, 38, 255), pink(255, 64, 129, 255), green(0, 200, 83, 255);

static int failures = 0;
static void check(uix_result r, const char* what) {
    if (r != uix_result::success) {
        printf("  %s: failed (%d)\n", what, int(r));
        ++failures;
    }
}
#define DRAW(...) check(__VA_ARGS__, #__VA_ARGS__)

struct face final {
    gfx::file_stream file;
    gfx::ttf_font_decoder decoder;
    gfx::vector_font font;
    explicit face(const char* path, size_t index = 0) : file(path), decoder(file, index), font(decoder) { DRAW(decoder.initialize()); }
};
static const gfx::vector_font& regular() {
    static face f(FONT_FILE("Poppins.ttc"), 0);
    return f.font;
}
static const gfx::vector_font& bold() {
    static face f(FONT_FILE("Poppins.ttc"), 1);
    return f.font;
}
// (the tests' font)
static const gfx::vector_font& mono() {
    static gfx::const_buffer_stream file(monoxbold_data, sizeof(monoxbold_data));
    static gfx::ttf_font_decoder decoder(file);
    static gfx::vector_font f(decoder);
    static const bool ready = decoder.initialize() == uix_result::success;
    check(ready ? uix_result::success : uix_result::invalid_format, "mono");
    return f;
}
static gfx::font_glyph_cache glyphs;
static gfx::draw_cache cache(gfx::default_allocator());

static srect16 box(int x, int y, int width, int height) { return srect16(int16_t(x), int16_t(y), int16_t(x + width - 1), int16_t(y + height - 1)); }

// a note, on the picture itself
static void note(canvas_t& dst, const char* text, const srect16& r, text_justify justify = text_justify::center, coord size = 15, pixel_t color = ink) {
    DRAW(draw::fast_text(dst, r, gfx::text_info(text, regular(), size), gfx::default_text_layout(justify), color, glyphs));
}

// A display that's somewhere on the picture, with a finger, a mouse and a keyboard
class screen final {
    canvas_t& m_dst;
    spoint16 m_at;
    std::vector<uint8_t> m_buffer;
    pointer_input m_pointer;
    key_input m_keys;
    std::vector<key_code> m_presses;
    uint32_t m_time;

   public:
    display_type disp;
    panel<surface_type> root;
    pointer_data points;
    std::vector<rect16> flushes;  // what's been sent, since it was last cleared
    // strips: how many it's drawn in, or 0 for all at once
    screen(canvas_t& dst, const srect16& at, int strips = 0)
        : m_dst(dst), m_at(at.x1, at.y1), m_buffer(size_t(at.width()) * size_t(at.height()) * 3 / size_t(strips ? strips : 1)),
          m_pointer([](pointer_data& data, void* s) { data = ((screen*)s)->points; }, this),
          m_keys([](key_data& data, void* s) {
              for (const key_code k : ((screen*)s)->m_presses) {
                  data.press(k);
                  data.release(k);
              }
              ((screen*)s)->m_presses.clear();
          }, this),
          m_time(0), disp(size16(uint16_t(at.width()), uint16_t(at.height()))), points() {
        DRAW(disp.buffers(update_mode::partial, m_buffer.size(), m_buffer.data()));
        disp.on_flush_callback([](const flush_info& info, void* s) {
            screen& me = *(screen*)s;
            const gfx::const_bitmap<pixel_t> from(info.bounds.dimensions(), info.data);
            DRAW(draw::copy(me.m_dst, spoint16(int16_t(me.m_at.x + info.bounds.x1), int16_t(me.m_at.y + info.bounds.y1)), from));
            me.flushes.push_back(info.bounds);
            me.disp.flush_complete();
        }, this);
        disp.on_clock_callback([](void* s) { return ((screen*)s)->m_time; }, this);
        disp.glyph_cache(&glyphs);
        disp.draw_cache(&cache);
        disp.add(m_pointer);
        disp.add(m_keys);
        root.background(night);
        disp.root(root);
    }
    srect16 on_picture(const rect16& r) const { return srect16(r).offset(m_at.x, m_at.y); }
    // draws whatever has to be, and lets some time go by
    void run(int milliseconds = 0) {
        int n = 0;
        do DRAW(disp.update());
        while (disp.dirty() && ++n < 1000);
        for (; milliseconds > 0; milliseconds -= 16) {
            m_time += 16;
            DRAW(disp.update());
        }
        while (disp.dirty() && ++n < 2000) DRAW(disp.update());
    }
    void finger(int x, int y) {
        points = pointer_data();
        points.add(x, y);
        m_time += 16;
        run();
    }
    void lift() {
        points = pointer_data();
        run();
    }
    void key(key_code k) {
        m_presses.push_back(k);
        run();
    }
};

// text on a display, for what a control there is
struct caption final : label<surface_type> {
    caption(const char* value, const srect16& at, uix::text_justify justify = uix::text_justify::center, coord size = 14, uix_pixel ink = quiet) {
        font(regular());
        font_size(size);
        text(value);
        color(ink);
        text_justify(justify);
        bounds(at);
    }
};
// makes controls, puts them on something and keeps them
class kept final {
    std::vector<std::shared_ptr<control_base>> m_all;

   public:
    template <typename Control, typename... Args>
    Control& add(panel<surface_type>& to, const srect16& at, Args&&... args) {
        const std::shared_ptr<Control> c = std::make_shared<Control>(std::forward<Args>(args)...);
        m_all.push_back(c);
        c->bounds(at);
        to.controls().push_back(*c);
        return *c;
    }
    void caption(panel<surface_type>& to, const char* text, const srect16& at, text_justify justify = text_justify::center, coord size = 14, uix_pixel color = quiet) {
        m_all.push_back(std::make_shared<::caption>(text, at, justify, size, color));
        to.controls().push_back(static_cast<::caption&>(*m_all.back()));
    }
    button<surface_type>& press(panel<surface_type>& to, const srect16& at, const char* text, coord size = 18) {
        button<surface_type>& b = add<button<surface_type>>(to, at);
        b.font(regular());
        b.font_size(size);
        b.text(text);
        return b;
    }
    label<surface_type>& text(panel<surface_type>& to, const srect16& at, const char* text, coord size = 18) {
        label<surface_type>& l = add<label<surface_type>>(to, at);
        l.font(regular());
        l.font_size(size);
        l.text(text);
        return l;
    }
};

// ---- icons, drawn here rather than loaded ----
template <int Size>
using icon_type = gfx::static_bitmap<gfx::alpha_pixel<8>, Size, Size>;
static const icon_type<24>& star() {
    static icon_type<24> i;
    static const bool made = [] {
        spoint16 p[10];
        for (int k = 0; k < 10; ++k) {
            const double a = k * 0.6283185 - 1.5707963, r = k % 2 ? 4.8 : 11.5;
            p[k] = spoint16(int16_t(lround(11.5 + cos(a) * r)), int16_t(lround(12.5 + sin(a) * r)));
        }
        DRAW(draw::filled_polygon(i, gfx::const_spath16(p), gfx::alpha_pixel<8>(255)));
        return true;
    }();
    (void)made;
    return i;
}
template <int Size>
static const icon_type<Size>& bell() {
    static icon_type<Size> i;
    static const bool made = [] {
        // (it's 72 pixels in gfx's own samples)
        const auto at = [](int v) { return float(v) * Size / 72; };
        gfx::geometry g(gfx::default_allocator());
        DRAW(g.move_to(at(12), at(54)));
        DRAW(g.cubic_to(at(20), at(46), at(16), at(14), at(36), at(12)));
        DRAW(g.cubic_to(at(56), at(14), at(52), at(46), at(60), at(54)));
        DRAW(g.close());
        DRAW(g.circle(at(36), at(10), at(5)));
        DRAW(g.rectangle(at(28), at(58), at(16), at(8), at(6), at(6)));
        DRAW(draw::filled_path(i, g, gfx::alpha_pixel<8>(255)));
        return true;
    }();
    (void)made;
    return i;
}

// something for a display to show, wherever a picture needs one: 300 by 180
struct sampler final {
    kept all;
    char number[8];
    explicit sampler(panel<surface_type>& to) : number() {
        label<surface_type>& t = all.text(to, box(14, 8, 180, 32), "Kitchen", 22);
        t.text_justify(text_justify::center_left);
        t.icon(bell<24>(), icon_side::left, 6);
        all.add<switch_control<surface_type>>(to, box(236, 12, 50, 26)).value(true);
        all.add<slider<surface_type>>(to, box(14, 52, 180, 28)).value(62);
        all.add<progress_bar<surface_type>>(to, box(14, 92, 180, 16)).value(40);
        gauge<surface_type>& g = all.add<gauge<surface_type>>(to, box(210, 48, 78, 78));
        g.value(62);
        all.text(to, box(224, 68, 50, 38), "62", 24);
        all.press(to, box(14, 126, 88, 38), "Cancel");
        all.press(to, box(112, 126, 82, 38), "OK");
        battery<surface_type>& b = all.add<battery<surface_type>>(to, box(226, 136, 48, 22));
        b.level(80);
    }
};

// ---- index.md ----

static void hello(canvas_t& dst) {
    // (the example that the docs begin with)
    screen s(dst, srect16(dst.bounds()));
    label<surface_type> title;
    button<surface_type> ok;
    title.font(regular());
    title.text("Hello from uix");
    title.bounds({20, 40, 299, 99});
    ok.font(regular());
    ok.font_size(20);
    ok.text("OK");
    ok.bounds({110, 150, 209, 199});
    s.root.background(uix_pixel(16, 18, 22, 255));
    s.root.controls({&title, &ok});
    s.run();
}

static void gallery_on(screen& s, kept& k, bool light) {
    panel<surface_type>& p = s.root;
    if (light) p.background(day), p.theme(&light_theme);
    k.press(p, box(14, 14, 90, 40), "Button");
    button<surface_type>& b = k.press(p, box(114, 14, 90, 40), "Star");
    b.icon(star());
    k.add<switch_control<surface_type>>(p, box(222, 20, 54, 28)).value(true);
    k.add<slider<surface_type>>(p, box(14, 66, 190, 28)).value(64);
    k.add<progress_bar<surface_type>>(p, box(14, 106, 190, 14)).value(64);
    k.add<battery<surface_type>>(p, box(224, 66, 50, 24)).level(76);
    knob<surface_type>& n = k.add<knob<surface_type>>(p, box(14, 134, 88, 88));
    n.value(64);
    gauge<surface_type>& g = k.add<gauge<surface_type>>(p, box(114, 134, 90, 90));
    g.pointer(gauge_pointer::both);
    g.marks(6);
    g.value(64);
    static const char* const rows[] = {"Espresso", "Flat white", "Mocha", "Tea"};
    list<surface_type>& l = k.add<list<surface_type>>(p, box(14, 240, 190, 116));
    l.font(regular());
    l.items(rows);
    l.row_height(29);
    l.selectable(true);
    l.selected(1);
    slider<surface_type>& v = k.add<slider<surface_type>>(p, box(222, 106, 26, 118));
    v.orientation(uix_orientation::vertical);
    v.value(40);
    label<surface_type>& up = k.text(p, box(252, 106, 26, 118), "Volume", 16);
    up.text_orientation(text_orientation::vertical_up);
    qr_code<surface_type>& q = k.add<qr_code<surface_type>>(p, box(214, 288, 74, 68));
    (void)q.text("uix");
    drop_down<surface_type>& d = k.add<drop_down<surface_type>>(p, box(214, 240, 74, 36));
    d.items().font(regular());
    d.items().items(rows);
    d.selected(3);
}
static void gallery(canvas_t& dst) {
    screen dark(dst, box(12, 12, 302, 372)), light(dst, box(326, 12, 302, 372));
    kept k;
    gallery_on(dark, k, false);
    gallery_on(light, k, true);
    dark.run();
    light.run();
    DRAW(draw::fast_rectangle(dst, box(326, 12, 302, 372), pixel_t(205, 211, 222)));
}

// ---- architecture.md ----

static void parts(canvas_t& dst) {
    // the display, and then what's in it, pulled apart
    const auto outline = [&](const srect16& r, pixel_t c) { DRAW(draw::rounded_rectangle(dst, r, c, 8, 2, cache)); };
    screen s(dst, box(16, 36, 180, 140));
    kept k;
    panel<surface_type>& card = k.add<panel<surface_type>>(s.root, box(14, 58, 152, 68));
    card.framed(true);
    label<surface_type>& t = k.text(s.root, box(14, 14, 152, 32), "Volume", 22);
    k.add<slider<surface_type>>(card, box(10, 8, 132, 22)).value(60);
    k.press(card, box(76, 36, 66, 26), "Mute", 14);
    (void)t;
    s.run();
    note(dst, "what's on the display", box(16, 8, 180, 22));

    const pixel_t c_display(38, 44, 58), c_panel(48, 104, 216), c_control(40, 150, 110);
    struct node {
        const char* text;
        int x, y, w;
        pixel_t color;
        int up;
    };
    const node nodes[] = {{"display", 283, 12, 120, c_display, -1}, {"panel (the root)", 268, 64, 150, c_panel, 0}, {"label", 268, 128, 90, c_control, 1}, {"panel (framed)", 440, 128, 140, c_panel, 1}, {"slider", 424, 186, 80, c_control, 3}, {"button", 524, 186, 80, c_control, 3}};
    for (const node& n : nodes) {
        if (n.up >= 0) {
            const node& u = nodes[n.up];
            const int from = u.x + u.w / 2, to = n.x + n.w / 2, y1 = u.y + 30, y2 = n.y, half = (y1 + y2) / 2;
            const spoint16 way[] = {{int16_t(from), int16_t(y1)}, {int16_t(from), int16_t(half)}, {int16_t(to), int16_t(half)}, {int16_t(to), int16_t(y2)}};
            DRAW(draw::polyline(dst, gfx::const_spath16(way), faint, 2, line_cap::butt, line_join::miter, 4, cache));
        }
    }
    for (const node& n : nodes) {
        const srect16 r = box(n.x, n.y, n.w, 30);
        DRAW(draw::filled_rounded_rectangle(dst, r, paper, 8, cache));
        outline(r, n.color);
        note(dst, n.text, r, text_justify::center, 15, n.color);
    }
}

static void backgrounds(canvas_t& dst) {
    static const char* const names[] = {"solid red", "50% red, on black", "50% red, on white", "a gradient, over white"};
    static constexpr uix_stop fade[] = {{0, uix_pixel(255, 0, 0, 255)}, {1, uix_pixel(0, 80, 255, 0)}};
    for (int i = 0; i < 4; ++i) {
        screen s(dst, box(16 + i * 154, 12, 142, 92));
        kept k;
        if (i == 0) s.root.background(uix_pixel(255, 0, 0, 255));
        else if (i < 3) s.root.background(uix_pixel(255, 0, 0, 128));
        else s.root.background({fade, gradient_fit::across});
        if (i >= 2) s.disp.background_color(gfx::color<pixel_t>::white);
        k.press(s.root, box(31, 26, 80, 40), "OK");
        s.run();
        DRAW(draw::fast_rectangle(dst, box(16 + i * 154, 12, 142, 92), pixel_t(205, 211, 222)));
        note(dst, names[i], box(8 + i * 154, 108, 158, 22), text_justify::center, 13);
    }
}

// ---- display.md ----

static void strips(canvas_t& dst) {
    // partial mode: what's flushed for a whole frame, and then for what a slider changes
    static const pixel_t shades[] = {pixel_t(255, 167, 38), pixel_t(38, 198, 218)};
    for (int i = 0; i < 2; ++i) {
        screen s(dst, box(14 + i * 312, 12, 300, 180), 10);
        sampler content(s.root);
        s.run();
        if (i == 1) {
            s.flushes.clear();
            s.finger(150, 66);
        }
        const std::vector<rect16> sent_by = s.flushes;  // (the finger's only lifted for the look of it)
        s.lift();
        s.flushes = sent_by;
        int n = 0;
        for (const rect16& f : s.flushes) DRAW(draw::fast_rectangle(dst, s.on_picture(f), shades[n++ % 2]));
        char text[64];
        size_t sent = 0;
        for (const rect16& f : s.flushes) sent += size_t(f.width()) * f.height();
        if (i == 0) snprintf(text, sizeof(text), "the first frame: %d flushes", int(s.flushes.size()));
        else snprintf(text, sizeof(text), "the slider's moved: %d%% of the pixels are sent", int((sent * 100 + 27000) / 54000));
        note(dst, text, box(14 + i * 312, 196, 300, 24), text_justify::center, 14);
    }
}

static void screens(canvas_t& dst) {
    screen a(dst, box(16, 12, 270, 170)), b(dst, box(354, 12, 270, 170));
    kept k;
    label<surface_type>& t = k.text(a.root, box(20, 26, 230, 46), "Good morning", 30);
    t.icon(bell<24>());
    k.press(a.root, box(80, 104, 110, 42), "Settings");
    k.text(b.root, box(16, 14, 100, 28), "Volume", 18).text_justify(text_justify::center_left);
    k.add<slider<surface_type>>(b.root, box(116, 14, 138, 28)).value(55);
    k.text(b.root, box(16, 58, 100, 28), "Wi-Fi", 18).text_justify(text_justify::center_left);
    k.add<switch_control<surface_type>>(b.root, box(200, 58, 54, 28)).value(true);
    k.press(b.root, box(80, 112, 110, 42), "Back");
    a.run();
    b.run();
    const auto arrow = [&](int x1, int x2, int y) {
        const int d = x2 > x1 ? 1 : -1;
        const spoint16 head[] = {{int16_t(x2 - d * 10), int16_t(y - 7)}, {int16_t(x2), int16_t(y)}, {int16_t(x2 - d * 10), int16_t(y + 7)}};
        DRAW(draw::line(dst, srect16(int16_t(x1), int16_t(y), int16_t(x2), int16_t(y)), mark, 3, line_cap::round, cache));
        DRAW(draw::polyline(dst, gfx::const_spath16(head), mark, 3, line_cap::round, line_join::round, 4, cache));
    };
    arrow(298, 342, 70);
    arrow(342, 298, 124);
    note(dst, "main_panel", box(16, 186, 270, 24));
    note(dst, "settings_panel", box(354, 186, 270, 24));
}

// ---- controls.md ----

static void bounds(canvas_t& dst) {
    screen s(dst, box(150, 30, 340, 190));
    kept k;
    panel<surface_type>& p = k.add<panel<surface_type>>(s.root, box(60, 50, 240, 110));
    p.background(uix_pixel(40, 52, 78, 255));
    k.press(p, box(40, 30, 120, 50), "ok");
    // one that goes past the panel's edge, and is cut off there
    k.press(p, box(190, 70, 90, 60), "");
    s.run();
    const auto dot = [&](int x, int y) { DRAW(draw::filled_ellipse(dst, box(x - 4, y - 4, 9, 9), mark, cache)); };
    const auto lead = [&](int x1, int y1, int x2, int y2) { DRAW(draw::line(dst, srect16(int16_t(x1), int16_t(y1), int16_t(x2), int16_t(y2)), mark, 1.5f, line_cap::butt, cache)); };
    lead(146, 100, 210, 80);
    dot(210, 80);
    note(dst, "the panel's", box(6, 82, 134, 20), text_justify::center_right, 14);
    note(dst, "(60, 50) in the root", box(0, 100, 140, 20), text_justify::center_right, 13, faint);
    lead(146, 160, 250, 110);
    dot(250, 110);
    note(dst, "the button's", box(6, 144, 134, 20), text_justify::center_right, 14);
    note(dst, "(40, 30) in the panel", box(0, 162, 140, 20), text_justify::center_right, 13, faint);
    lead(494, 160, 448, 176);
    dot(448, 176);
    note(dst, "cut off at its", box(500, 144, 136, 20), text_justify::center_left, 14);
    note(dst, "panel's edges", box(500, 162, 136, 20), text_justify::center_left, 14);
    note(dst, "the root: the size of the display", box(150, 6, 340, 20), text_justify::center, 14);
}

// a theme that looks as another does in one of its states, so that they can all be shown at once
static control_theme only(const control_theme& from, int state) {
    const control_style* const all[] = {&from.normal, &from.hovered, &from.focused, &from.pressed, &from.disabled};
    control_theme t;
    t.normal = t.hovered = t.focused = t.pressed = t.disabled = *all[state];
    return t;
}
static void states(canvas_t& dst) {
    static const char* const names[] = {"normal", "hovered", "focused", "pressed", "disabled"};
    static const char* const rows[] = {"Row", "Selected"};
    static control_theme themes[2][5];
    for (int t = 0; t < 2; ++t) {
        screen s(dst, box(0, t * 196, 640, t ? 176 : 196));
        kept k;
        s.root.background(t ? day : night);
        const int top = t ? 8 : 30;
        for (int i = 0; i < 5; ++i) {
            themes[t][i] = only(t ? light_theme : default_theme, i);
            panel<surface_type>& p = k.add<panel<surface_type>>(s.root, box(12 + i * 126, top, 112, 160));
            p.theme(&themes[t][i]);
            k.press(p, box(4, 4, 104, 36), "Button", 16);
            k.add<slider<surface_type>>(p, box(4, 50, 104, 24)).value(55);
            k.add<switch_control<surface_type>>(p, box(4, 86, 46, 24)).value(true);
            k.add<switch_control<surface_type>>(p, box(60, 86, 46, 24));
            list<surface_type>& l = k.add<list<surface_type>>(p, box(4, 120, 104, 40));
            l.font(regular());
            l.font_size(13);
            l.row_height(20);
            l.items(rows);
            l.selectable(true);
            l.selected(1);
            if (t == 0) k.caption(s.root, names[i], box(12 + i * 126, 4, 112, 24), text_justify::center, 15, white);
        }
        s.run();
    }
}

static void frames(canvas_t& dst) {
    static const char* const names[] = {"background()", "framed(true)", "framed, with a theme"};
    static control_theme card = light_theme;
    card.normal.background = white;
    card.normal.border_width = 0;
    card.normal.radius = 14;
    card.normal.shadow_color = uix_pixel(20, 40, 80, 80);
    card.normal.shadow = shadow_style({0, 4}, 10);
    screen s(dst, box(0, 0, 640, 156));
    s.root.background(uix_pixel(236, 240, 246, 255));
    s.root.theme(&light_theme);
    kept k;
    for (int i = 0; i < 3; ++i) {
        panel<surface_type>& p = k.add<panel<surface_type>>(s.root, box(24 + i * 206, 18, 180, 96));
        if (i == 0) p.background(uix_pixel(207, 218, 234, 255));
        else p.framed(true);
        if (i == 2) p.theme(&card);
        k.text(p, box(14, 10, 152, 32), "Front door", 20);
        k.text(p, box(14, 46, 152, 32), "Locked", 16).color(uix_pixel(86, 96, 114, 255));
        k.caption(s.root, names[i], box(24 + i * 206, 126, 180, 22), text_justify::center, 14, uix_pixel(38, 44, 58, 255));
    }
    s.run();
}

// ---- control_reference.md ----

static void labels(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    const uix_pixel back(36, 42, 54, 255);
    const auto one = [&](const srect16& at, const char* text, coord size) -> label<surface_type>& {
        label<surface_type>& l = k.text(s.root, at, text, size);
        l.background(back);
        return l;
    };
    one(box(14, 12, 140, 56), "fits", 0);
    k.caption(s.root, "font_size(0)", box(14, 70, 140, 20), text_justify::center, 13);
    one(box(168, 12, 140, 56), "24 pixels", 24);
    k.caption(s.root, "font_size(24)", box(168, 70, 140, 20), text_justify::center, 13);
    label<surface_type>& a = one(box(322, 12, 1, 1), "24 pixels", 24);
    a.autosize(true);
    k.caption(s.root, "autosize(true)", box(322, 70, 124, 20), text_justify::center_left, 13);
    label<surface_type>& w = one(box(14, 102, 140, 86), "A long line that's broken to fit", 17);
    w.text_wrap(text_wrap::word);
    w.text_justify(text_justify::top_left);
    w.margins(smargins16(8, 6, 8, 6));
    k.caption(s.root, "text_wrap, margins", box(14, 190, 140, 20), text_justify::center, 13);
    static const icon_side sides[] = {icon_side::left, icon_side::right, icon_side::top, icon_side::bottom};
    static const char* const names[] = {"left", "right", "top", "bottom"};
    for (int i = 0; i < 4; ++i) {
        label<surface_type>& l = one(box(168 + i % 2 * 73, 102 + i / 2 * 44, 67, 42), names[i], 13);
        l.icon(star(), sides[i], i < 2 ? 3 : -2);
        l.color(orange);
    }
    k.caption(s.root, "icon()", box(168, 190, 140, 20), text_justify::center, 13);
    static constexpr uix_stop glow[] = {{0, uix_pixel(38, 198, 218, 255)}, {1, uix_pixel(255, 64, 129, 255)}};
    label<surface_type>& g = one(box(322, 102, 124, 86), "color", 40);
    g.font(bold());
    g.color({glow, gradient_fit::across});
    k.caption(s.root, "color(), a gradient", box(322, 190, 124, 20), text_justify::center, 13);
    static const text_orientation ways[] = {text_orientation::horizontal, text_orientation::vertical_up, text_orientation::vertical_down};
    one(box(462, 12, 164, 40), "horizontal", 20).text_orientation(ways[0]);
    one(box(478, 60, 44, 128), "vertical_up", 20).text_orientation(ways[1]);
    one(box(566, 60, 44, 128), "vertical_down", 17).text_orientation(ways[2]);
    k.caption(s.root, "text_orientation()", box(462, 190, 164, 20), text_justify::center, 13);
    s.run();
}

static void buttons(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static control_theme round = default_theme;
    for (control_style* c : {&round.normal, &round.pressed}) c->radius = 255;
    round.normal.background = uix_pixel(33, 150, 243, 255);
    round.normal.border_width = 0;
    k.press(s.root, box(16, 16, 104, 44), "Save");
    k.press(s.root, box(136, 16, 104, 44), "Alarm").icon(bell<24>());
    button<surface_type>& top = k.press(s.root, box(256, 16, 72, 76), "Star", 15);
    top.icon(star(), icon_side::top, 2);
    button<surface_type>& bare = k.press(s.root, box(344, 16, 48, 48), "");
    bare.icon(bell<32>());
    bare.theme(&round);
    button<surface_type>& up = k.press(s.root, box(408, 16, 40, 76), "Open", 18);
    up.text_orientation(text_orientation::vertical_up);
    k.press(s.root, box(16, 72, 104, 40), "Pressed").theme(nullptr);
    k.press(s.root, box(136, 72, 104, 40), "Disabled").enabled(false);
    // one with controls in it
    button<surface_type>& big = k.press(s.root, box(464, 16, 160, 96), "");
    label<surface_type>& l1 = k.text(big, box(12, 8, 136, 30), "Lamp", 20);
    l1.text_justify(text_justify::center_left);
    l1.icon(star(), icon_side::left, 8);
    label<surface_type>& l2 = k.text(big, box(12, 36, 136, 24), "On, at 70%", 14);
    l2.text_justify(text_justify::center_left);
    l2.color(quiet);
    progress_bar<surface_type>& bar = k.add<progress_bar<surface_type>>(big, box(12, 68, 136, 12));
    bar.value(70);
    s.run();
    s.finger(60, 90);
}

static void sliders(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    k.add<slider<surface_type>>(s.root, box(16, 16, 250, 32)).value(60);
    k.caption(s.root, "slider", box(280, 16, 200, 32), text_justify::center_left, 15);
    slider<surface_type>& stepped = k.add<slider<surface_type>>(s.root, box(16, 60, 250, 24));
    stepped.range(0, 11);
    stepped.value(5);
    k.caption(s.root, "a thinner one, 5 of 11", box(280, 56, 200, 32), text_justify::center_left, 15);
    k.add<progress_bar<surface_type>>(s.root, box(16, 98, 250, 18)).value(35);
    k.caption(s.root, "progress_bar", box(280, 91, 200, 32), text_justify::center_left, 15);
    static control_theme warm = default_theme;
    static constexpr uix_stop heat[] = {{0, uix_pixel(66, 165, 245, 255)}, {1, uix_pixel(255, 64, 129, 255)}};
    warm.normal.accent = {heat, gradient_fit::across};
    warm.normal.radius = 255;
    progress_bar<surface_type>& p = k.add<progress_bar<surface_type>>(s.root, box(16, 130, 250, 18));
    p.value(80);
    p.theme(&warm);
    k.caption(s.root, "with a theme", box(280, 123, 200, 32), text_justify::center_left, 15);
    for (int i = 0; i < 2; ++i) {
        slider<surface_type>& v = k.add<slider<surface_type>>(s.root, box(492 + i * 36, 16, 28, 112));
        v.orientation(uix_orientation::vertical);
        v.value(i ? 40 : 75);
    }
    progress_bar<surface_type>& v = k.add<progress_bar<surface_type>>(s.root, box(572, 16, 18, 112));
    v.orientation(uix_orientation::vertical);
    v.value(55);
    k.caption(s.root, "upright", box(480, 132, 122, 24), text_justify::center, 15);
    s.run();
}

static void dials(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static const char* const names[] = {"knob", "arc", "needle", "both", "angles(180, 180)"};
    k.add<knob<surface_type>>(s.root, box(14, 14, 112, 112)).value(65);
    static const gauge_pointer pointers[] = {gauge_pointer::arc, gauge_pointer::needle, gauge_pointer::both, gauge_pointer::both};
    for (int i = 0; i < 4; ++i) {
        gauge<surface_type>& g = k.add<gauge<surface_type>>(s.root, i < 3 ? box(138 + i * 124, 14, 112, 112) : box(506, 26, 122, 122));
        g.pointer(pointers[i]);
        g.value(65);
        if (i > 0) g.marks(i == 3 ? 7 : 12);
        if (i == 1) g.line_width(6);
        if (i == 3) g.angles(180, 180);
    }
    k.text(s.root, box(168, 46, 52, 44), "65", 30);
    for (int i = 0; i < 5; ++i) k.caption(s.root, names[i], box(i < 4 ? 14 + i * 124 : 500, 132, i < 4 ? 112 : 134, 22), text_justify::center, 14);
    s.run();
}

static void switches(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static control_theme square = default_theme;
    square.normal.track_radius = 5;
    square.normal.handle.radius = 3;
    square.normal.accent = green;
    for (int i = 0; i < 2; ++i) {
        k.add<switch_control<surface_type>>(s.root, box(16 + i * 76, 20, 64, 34)).value(i != 0);
        switch_control<surface_type>& v = k.add<switch_control<surface_type>>(s.root, box(188 + i * 40, 12, 28, 56));
        v.orientation(uix_orientation::vertical);
        v.value(i != 0);
        switch_control<surface_type>& q = k.add<switch_control<surface_type>>(s.root, box(288 + i * 76, 20, 64, 34));
        q.theme(&square);
        q.value(i != 0);
        battery<surface_type>& b = k.add<battery<surface_type>>(s.root, box(458 + i * 60, 24, 50, 26));
        b.level(i ? 12 : 70);
    }
    battery<surface_type>& c = k.add<battery<surface_type>>(s.root, box(588, 12, 28, 54));
    c.orientation(uix_orientation::vertical);
    c.level(55);
    c.charging(true);
    k.caption(s.root, "off, on", box(16, 74, 140, 20));
    k.caption(s.root, "upright", box(176, 74, 92, 20));
    k.caption(s.root, "with a theme", box(288, 74, 140, 20));
    k.caption(s.root, "battery: 70%, low, charging", box(440, 74, 196, 20), text_justify::center, 13);
    s.run();
}

static void pictures_and_icons(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    gfx::file_stream harbor(IMAGE_FILE("photo.jpg")), logo(UIX_DOC_LOGO);
    gfx::jpg_image_decoder photo_decoder(harbor);
    gfx::svg_image_decoder logo_decoder(logo);
    logo_decoder.skip_unreadable(false);  // (the logo's kept to what gfx reads)
    DRAW(photo_decoder.initialize());
    DRAW(logo_decoder.initialize());
    const gfx::raster_image photo(photo_decoder);
    const gfx::vector_image drawn(logo_decoder);
    static const image_fit fits[] = {image_fit::contain, image_fit::cover, image_fit::none};
    static const char* const names[] = {"contain", "cover", "none"};
    for (int i = 0; i < 3; ++i) {
        image_box<surface_type>& b = k.add<image_box<surface_type>>(s.root, box(14 + i * 110, 14, 98, 128));
        b.background_color(uix_pixel(44, 50, 60, 255));
        b.fit(fits[i]);
        b.image(&photo);
        k.caption(s.root, names[i], box(14 + i * 110, 146, 98, 22));
    }
    image_box<surface_type>& l = k.add<image_box<surface_type>>(s.root, box(352, 14, 150, 128));
    l.image(&drawn);
    k.caption(s.root, "an SVG", box(352, 146, 150, 22));
    static constexpr uix_stop glow[] = {{0, uix_pixel(255, 213, 79, 255)}, {1, uix_pixel(255, 64, 129, 255)}};
    for (int i = 0; i < 2; ++i) {
        icon_box<surface_type>& c = k.add<icon_box<surface_type>>(s.root, box(524 + i * 52, 14, 48, 60));
        c.icon(bell<48>());
        if (i) c.color(uix_pixel(38, 198, 218, 255));
        icon_box<surface_type>& d = k.add<icon_box<surface_type>>(s.root, box(524 + i * 52, 80, 48, 60));
        d.icon(bell<48>());
        if (i) d.color({glow, gradient_fit::down});
        else d.rotation(rotation::rotate90);
    }
    k.caption(s.root, "icon_box", box(518, 146, 110, 22));
    s.run();
}

static void graphs(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static graph_line a(61, green), b(61, orange), minute(61, teal), last(21, pink);
    graph<surface_type>& g = k.add<graph<surface_type>>(s.root, box(16, 14, 303, 150));
    g.lines({&a, &b});
    graph<surface_type>& h = k.add<graph<surface_type>>(s.root, box(334, 14, 290, 150));
    h.lines({&minute, &last});
    h.grid(6, 5);
    h.line_width(3);
    for (int i = 0; i < 61; ++i) {
        const double t = i * 0.16;
        g.add({int16_t(55 + 28 * sin(t) + 8 * sin(t * 5.1)), int16_t(38 + 18 * cos(t * 0.7) + 6 * sin(t * 7))});
        h.add({int16_t(50 + 30 * sin(t * 1.3 + 1)), int16_t(40 + 26 * cos(t * 2.1))});
    }
    k.caption(s.root, "two lines, 61 samples each", box(16, 168, 303, 22));
    k.caption(s.root, "61 samples and 21, with grid(6, 5) and line_width(3)", box(326, 168, 306, 22), text_justify::center, 12);
    s.run();
}

static void codes(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    qr_code<surface_type>& q = k.add<qr_code<surface_type>>(s.root, box(14, 14, 148, 148));
    DRAW(q.text("https://github.com/codewitch-honey-crisis/uix"));
    qr_code<surface_type>& l = k.add<qr_code<surface_type>>(s.root, box(176, 14, 148, 148));
    DRAW(l.text("https://github.com/codewitch-honey-crisis/uix", qr_correction::high));
    panel<surface_type>& back = k.add<panel<surface_type>>(s.root, box(233, 71, 34, 34));
    back.background(white);
    icon_box<surface_type>& i = k.add<icon_box<surface_type>>(back, box(0, 0, 34, 34));
    i.icon(bell<32>());
    i.color(uix_pixel(230, 60, 20, 255));
    barcode<surface_type>& c = k.add<barcode<surface_type>>(s.root, box(340, 14, 236, 66));
    DRAW(c.text("UIX 2"));
    barcode<surface_type>& e = k.add<barcode<surface_type>>(s.root, box(340, 110, 236, 52));
    DRAW(e.text("400638133393", barcode_type::ean13));
    barcode<surface_type>& v = k.add<barcode<surface_type>>(s.root, box(588, 10, 38, 156));
    v.orientation(uix_orientation::vertical);
    DRAW(v.text("UI"));
    k.caption(s.root, "qr_code", box(14, 166, 148, 22));
    k.caption(s.root, "high, with a logo", box(176, 166, 148, 22));
    k.caption(s.root, "code128", box(340, 84, 236, 22));
    k.caption(s.root, "ean13", box(340, 166, 236, 22));
    k.caption(s.root, "upright", box(576, 168, 62, 20));
    s.run();
}

static void lists(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static const char* const drinks[] = {"Espresso", "Macchiato", "Cortado", "Flat white", "Cappuccino", "Latte", "Mocha", "Tea"};
    list<surface_type>& l = k.add<list<surface_type>>(s.root, box(16, 14, 190, 184));
    l.font(regular());
    l.items(drinks);
    l.selectable(true);
    l.selected(2);
    drop_down<surface_type>& shut = k.add<drop_down<surface_type>>(s.root, box(224, 14, 190, 36));
    shut.items().font(regular());
    shut.items().items(drinks);
    shut.hint("Choose one");
    drop_down<surface_type>& chosen = k.add<drop_down<surface_type>>(s.root, box(224, 64, 190, 36));
    chosen.items().font(regular());
    chosen.items().items(drinks);
    chosen.selected(3);
    drop_down<surface_type>& open = k.add<drop_down<surface_type>>(s.root, box(432, 14, 192, 36));
    open.items().font(regular());
    open.items().items(drinks);
    open.selected(1);
    open.rows(4);
    k.caption(s.root, "list", box(16, 202, 190, 22));
    k.caption(s.root, "drop_down, with its hint()", box(224, 104, 190, 22), text_justify::center, 13);
    k.caption(s.root, "and one that's chosen", box(224, 122, 190, 22), text_justify::center, 13);
    k.caption(s.root, "open", box(432, 202, 192, 22));
    s.run();
    s.finger(520, 30);
    s.lift();
    // (its scroll bar shows for a moment)
    s.finger(100, 150);
    s.lift();
    open.open();
    s.run();
}

static void text_boxes(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    const auto add = [&](const srect16& at) -> text_box<surface_type>& {
        text_box<surface_type>& t = k.add<text_box<surface_type>>(s.root, at);
        t.font(regular());
        return t;
    };
    add(box(16, 14, 190, 34)).hint("Your name");
    DRAW(add(box(16, 60, 190, 34)).text("Ada Lovelace"));
    text_box<surface_type>& secret = add(box(16, 106, 190, 34));
    DRAW(secret.text("correct horse"));
    secret.password('*');
    text_box<surface_type>& notes = add(box(224, 14, 190, 126));
    notes.multiline(true);
    DRAW(notes.text("Milk, eggs, and something for the weekend.\nCall the dentist"));
    text_box<surface_type>& chosen = add(box(432, 14, 192, 126));
    chosen.multiline(true);
    DRAW(chosen.text("Some of this is selected, and it goes from one line to another"));
    chosen.select(13, 45);
    k.caption(s.root, "a hint(), some text, and a password()", box(6, 146, 210, 22), text_justify::center, 11);
    k.caption(s.root, "multiline()", box(224, 146, 190, 22), text_justify::center, 13);
    k.caption(s.root, "a selection", box(432, 146, 192, 22), text_justify::center, 13);
    (void)notes.focus();
    s.run();
}

static void keyboards(canvas_t& dst) {
    static const control_theme* const all[] = {&default_theme, &light_theme};
    static const char* const texts[] = {"What it types goes h", "or to whatever has the focus"};
    for (int i = 0; i < 2; ++i) {
        screen s(dst, box(i * 324, 0, 316, 228));
        s.root.theme(all[i]);
        s.root.background(i == 0 ? night : day);
        kept k;
        text_box<surface_type>& t = k.add<text_box<surface_type>>(s.root, box(8, 8, 300, 34));
        t.font(regular());
        DRAW(t.text(texts[i]));
        keyboard<surface_type>& keys = k.add<keyboard<surface_type>>(s.root, box(4, 48, 308, 176));
        keys.font(regular());
        keys.state(i == 0 ? keyboard_state{0, keyboard_shift::off, 0} : keyboard_state{1, keyboard_shift::off, 0});
        (void)t.focus();
        s.run();
        // (on its way to an e)
        if (i == 0) s.finger(4 + 78, 48 + 24);
    }
}

static void consoles(canvas_t& dst) {
    {
        screen s(dst, box(0, 0, 316, 220));
        console<surface_type> c;
        c.font(mono());
        c.font_size(14);
        c.bounds(box(0, 0, 316, 220));
        s.root.controls({&c});
        c.on_input_callback([](const uint8_t*, size_t, void*) {});
        DRAW(c.write("\x1b[1;32mhoney@esp32\x1b[0m:\x1b[1;34m~\x1b[0m$ sensors\r\n"
                     "\x1b[36m\u2554\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2564\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2557\r\n"
                     "\u2551\x1b[97m CPU    \x1b[36m\u2502\x1b[32m \u2588\u2588\u2588\u2588\u2588\u258C     \x1b[36m\u2551\r\n"
                     "\u2551\x1b[97m Heap   \x1b[36m\u2502\x1b[33m \u2588\u2588\u2588\u2588\u2588\u2588\u2588\u2588\u258E  \x1b[36m\u2551\r\n"
                     "\u2551\x1b[97m PSRAM  \x1b[36m\u2502\x1b[31m \u2588\u2588\u258A        \x1b[36m\u2551\r\n"
                     "\u255A\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2567\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u2550\u255D\x1b[0m\r\n"
                     "\x1b[1mbold\x1b[0m \x1b[4munder\x1b[0m \x1b[7mswapped\x1b[0m \x1b[9mstruck\x1b[0m\r\n"));
        char text[64];
        for (int kind = 0; kind < 2; ++kind) {
            for (int i = 0; i < 38; ++i) {
                const int a = i * 6, r = a < 114 ? 255 - a * 2 : 0, g = a < 114 ? a * 2 : 255 - (a - 114) * 2, b = a < 114 ? 60 : a;
                // all of the colors, and then the 256 that there are
                if (kind == 0) snprintf(text, sizeof(text), "\x1b[48;2;%d;%d;%dm ", r, g < 0 ? 0 : g, b);
                else snprintf(text, sizeof(text), "\x1b[48;5;%dm ", 16 + i * 5);
                DRAW(c.write(text));
            }
            DRAW(c.write("\x1b[0m\r\n"));
        }
        DRAW(c.write("\x1b[1;32mhoney@esp32\x1b[0m:\x1b[1;34m~\x1b[0m$ "));
        (void)c.focus();
        s.run();
    }
    {
        // ANSI art, in DOS's characters, in the largest size that 40 columns fit at
        screen s(dst, box(324, 0, 316, 220));
        console<surface_type, 4> c;
        c.font(mono());
        c.font_size(0);
        c.grid(40, 16);
        c.bounds(box(0, 0, 316, 220));
        c.encoding(text_encoding::cp437);
        c.dialect(console_dialect::ansi_sys);
        c.cursor_visible(false);
        s.root.controls({&c});
        // a sun going down over water
        static const char shades[] = "\xb0\xb1\xb2\xdb";
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 40; ++x) {
                const double dx = (x - 19.5) / 2, dy = y - 7.5, d = sqrt(dx * dx + dy * dy);
                char text[32];
                if (y >= 10) {
                    const double glint = fabs(dx + sin(y * 2.1) * 1.2) - (y - 9) * 0.55;
                    if (glint < 0) snprintf(text, sizeof(text), "\x1b[0;1;33;44m%c", y % 2 ? '\xdf' : '\xdc');
                    else snprintf(text, sizeof(text), "\x1b[0;%s;44m%c", (x + y * 3) % 7 < 2 ? "1;34" : "36", (x * 3 + y * 5) % 11 < 3 ? '\xf7' : ' ');
                } else if (d < 4.6) {
                    snprintf(text, sizeof(text), "\x1b[0;1;%s;43m%c", y < 6 ? "33" : "31", d < 3.4 ? shades[y < 6 ? 3 : 9 - y > 0 ? 9 - y : 0] : shades[1]);
                } else {
                    const int k = (y * 4 + (x * 7 + y * 3) % 4) / 10;
                    snprintf(text, sizeof(text), "\x1b[0;%s%c", y < 3 ? "35;40m" : y < 7 ? "31;45m" : "33;41m", y < 3 ? shades[k % 3] : shades[(y + 1) % 4 == 3 ? 1 : (y + 1) % 4 % 3]);
                }
                DRAW(c.write(text));
            }
        DRAW(c.write("\x1b[2;3H\x1b[0;1;37;40m\xda\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xbf\x1b[3;3H\xb3  sunset  \xb3\x1b[4;3H\xc0\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xc4\xd9"));
        s.run();
    }
}

static void choices(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static const char* const extras[] = {"Oat milk", "Extra shot", "To go"};
    static const char* const sizes[] = {"Small", "Medium", "Large"};
    static const char* const drinks[] = {"Espresso", "Macchiato", "Cortado", "Flat white", "Cappuccino", "Latte", "Mocha", "Tea"};
    static radio_group group;
    group.clear();
    for (int i = 0; i < 3; ++i) {
        check_box<surface_type>& c = k.add<check_box<surface_type>>(s.root, box(20, 14 + i * 40, 130, 32));
        c.font(regular());
        c.font_size(18);
        c.text(extras[i]);
        c.value(i != 1);
        radio_button<surface_type>& b = k.add<radio_button<surface_type>>(s.root, box(170, 14 + i * 40, 120, 32));
        b.font(regular());
        b.font_size(18);
        b.text(sizes[i]);
        group.add(b);
    }
    group.selected(1);
    spin_box<surface_type>& number = k.add<spin_box<surface_type>>(s.root, box(310, 14, 150, 40));
    number.font(regular());
    number.value(42);
    spin_box<surface_type>& digits = k.add<spin_box<surface_type>>(s.root, box(310, 74, 150, 40));
    digits.font(regular());
    digits.range(0, 3000);
    digits.decimals(1);
    digits.value(215);
    roller<surface_type>& wheel = k.add<roller<surface_type>>(s.root, box(486, 14, 134, 146));
    wheel.font(regular());
    wheel.items(drinks);
    wheel.selected(3);
    k.caption(s.root, "check_box", box(16, 166, 130, 22));
    k.caption(s.root, "radio_button", box(166, 166, 120, 22));
    k.caption(s.root, "with 1 of decimals(),", box(300, 120, 170, 20), text_justify::center, 13);
    k.caption(s.root, "while a digit's chosen", box(300, 138, 170, 20), text_justify::center, 13);
    k.caption(s.root, "spin_box", box(310, 166, 150, 22));
    k.caption(s.root, "roller", box(486, 166, 134, 22));
    s.run();
    (void)digits.editing(true);
    s.key(key_code::left);
    s.run();
}

static void message_boxes(canvas_t& dst) {
    static const char* const answers[] = {"Cancel", "Delete"};
    for (int i = 0; i < 2; ++i) {
        screen s(dst, box(10 + i * 315, 10, 305, 190));
        kept k;
        if (i == 1) s.root.background(day), s.root.theme(&light_theme);
        sampler under(s.root);
        message_box<surface_type> m;
        m.font(regular());
        m.title_font(bold());
        m.font_size(16);
        if (i == 0) {
            m.title("Delete this recipe?");
            m.text("There's no getting it back.");
            m.buttons(answers);
        } else {
            m.text("The filter's due for a change. It can be had from wherever you bought the machine.");
            m.buttons({"OK"});
        }
        s.run();
        (void)m.open(s.disp);
        s.run();
        m.close();
    }
}

static void pages(canvas_t& dst) {
    static const char* const names[] = {"tab_view", "halfway through a swipe", "tile_view, the same way"};
    for (int i = 0; i < 3; ++i) {
        screen s(dst, box(10 + i * 210, 10, 200, 150));
        kept k;
        tab_view<surface_type> tabs;
        tab_page<surface_type> lights("Lights"), heat("Heat"), more("More");
        tile_view<surface_type> tiles;
        tile<surface_type> left(0, 0), right(1, 0);
        panel<surface_type>& one = i < 2 ? static_cast<panel<surface_type>&>(lights) : left;
        panel<surface_type>& two = i < 2 ? static_cast<panel<surface_type>&>(heat) : right;
        k.text(one, box(12, 12, 110, 28), "Ceiling", 18).text_justify(text_justify::center_left);
        k.add<switch_control<surface_type>>(one, box(140, 12, 48, 26)).value(true);
        k.add<slider<surface_type>>(one, box(12, 56, 176, 28)).value(70);
        gauge<surface_type>& g = k.add<gauge<surface_type>>(two, box(54, 8, 92, 92));
        g.value(40);
        k.text(two, box(74, 32, 52, 40), "21\xC2\xB0", 26);
        two.background(uix_pixel(26, 32, 44, 255));
        tabs.font(regular());
        if (i < 2) {
            tabs.bounds(box(0, 0, 200, 150));
            tabs.pages({&lights, &heat, &more});
            s.root.controls().push_back(tabs);
        } else {
            tiles.bounds(box(0, 0, 200, 150));
            tiles.tiles({&left, &right});
            s.root.controls().push_back(tiles);
        }
        s.run();
        if (i > 0)
            for (int x = 190; x >= 80; x -= 10) s.finger(x, 140);
        note(dst, names[i], box(5 + i * 210, 166, 210, 22), text_justify::center, 14);
    }
}

static void painters(canvas_t& dst) {
    // the painter in the reference, and what gfx can do in one
    screen s(dst, srect16(dst.bounds()));
    kept k;
    painter<surface_type>& dot = k.add<painter<surface_type>>(s.root, box(20, 14, 100, 100));
    dot.on_paint_callback([](surface_type& destination, const paint_context& context, void*) {
        gfx::draw::filled_ellipse(destination, srect16(0, 0, 99, 99), uix_pixel(0, 200, 83, 255), context.scratch(), context.clip);
    });
    painter<surface_type>& wave = k.add<painter<surface_type>>(s.root, box(144, 14, 180, 100));
    wave.on_paint_callback([](surface_type& destination, const paint_context& context, void*) {
        for (int x = 2; x < 176; x += 8) {
            const int high = 8 + int(40 * fabs(sin(x * 0.045) * cos(x * 0.21)));
            gfx::draw::filled_rounded_rectangle(destination, srect16(int16_t(x), int16_t(50 - high), int16_t(x + 4), int16_t(50 + high)), uix_pixel(38, 198, 218, 255), 2, context.scratch(), context.clip);
        }
    });
    s.run();
}

// ---- themes.md ----

static void themes(canvas_t& dst) {
    static const control_theme* const all[] = {&default_theme, &light_theme};
    static const char* const names[] = {"default_theme", "light_theme"};
    for (int i = 0; i < 2; ++i) {
        const srect16 at = box(14 + i * 312, 12, 300, 180);
        screen s(dst, at);
        s.root.theme(all[i]);
        s.root.background(i ? day : night);
        sampler content(s.root);
        s.run();
        if (i) DRAW(draw::fast_rectangle(dst, at, pixel_t(205, 211, 222)));
        note(dst, names[i], box(14 + i * 312, 196, 300, 24));
    }
}

static void own_themes(canvas_t& dst) {
    // three that are made from the ones there are
    static constexpr uix_stop face[] = {{0, uix_pixel(255, 255, 255, 255)}, {1, uix_pixel(206, 216, 230, 255)}};
    static constexpr uix_stop bright[] = {{0, uix_pixel(255, 145, 0, 255)}, {1, uix_pixel(245, 0, 87, 255)}};
    static control_theme square = default_theme, glossy = light_theme, soft = light_theme;
    for (control_style* s : {&square.normal, &square.pressed, &square.disabled, &square.focused, &square.hovered}) s->radius = 0;
    square.normal.accent = uix_pixel(255, 128, 0, 255);
    square.normal.handle.radius = 0;
    square.normal.handle.border = square.normal.accent;
    square.normal.track_radius = 0;
    glossy.normal.background = face;
    glossy.normal.accent = {bright, gradient_fit::across};
    glossy.normal.handle.background = {bright, gradient_fit::diagonal};
    glossy.normal.handle.border = white;
    glossy.normal.shadow_color = uix_pixel(20, 40, 80, 90);
    glossy.normal.shadow = shadow_style({0, 2}, 4);
    soft.normal.radius = 255;
    soft.normal.border_width = 0;
    soft.normal.background = uix_pixel(248, 218, 230, 255);
    soft.normal.accent = uix_pixel(216, 67, 130, 255);
    soft.normal.foreground = uix_pixel(96, 24, 56, 255);
    soft.normal.handle.border = soft.normal.accent;
    static const control_theme* const all[] = {&square, &glossy, &soft};
    static const uix_pixel backs[] = {night, uix_pixel(240, 243, 248, 255), uix_pixel(255, 244, 248, 255)};
    static const char* const names[] = {"square, and orange", "gradients and shadows", "round, with no outlines"};
    for (int i = 0; i < 3; ++i) {
        screen s(dst, box(12 + i * 209, 12, 198, 160));
        s.root.theme(all[i]);
        s.root.background(backs[i]);
        kept k;
        k.press(s.root, box(14, 14, 80, 38), "Save");
        k.add<switch_control<surface_type>>(s.root, box(124, 20, 54, 28)).value(true);
        k.add<slider<surface_type>>(s.root, box(14, 66, 168, 28)).value(58);
        k.add<progress_bar<surface_type>>(s.root, box(14, 110, 90, 18)).value(70);
        gauge<surface_type>& g = k.add<gauge<surface_type>>(s.root, box(122, 98, 60, 60));
        g.value(58);
        s.run();
        note(dst, names[i], box(12 + i * 209, 176, 198, 22), text_justify::center, 14);
    }
}

static void paints(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static constexpr uix_stop sky[] = {{0, uix_pixel(10, 40, 90, 255)}, {1, uix_pixel(90, 200, 230, 255)}};
    static gfx::static_bitmap<pixel_t, 16, 16> weave;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            const bool over = ((x / 8) ^ (y / 8)) != 0;
            const int d = over ? abs(x % 8 * 2 - 7) : abs(y % 8 * 2 - 7);
            DRAW(weave.point(point16(uint16_t(x), uint16_t(y)), pixel_t(uint8_t(172 - d * 8), uint8_t(120 - d * 7), uint8_t(72 - d * 5))));
        }
    static texture_paint woven(weave);
    static const char* const names[] = {"a color", "down", "across", "diagonal", "outward", "a texture"};
    for (int i = 0; i < 6; ++i) {
        panel<surface_type>& p = k.add<panel<surface_type>>(s.root, box(14 + i * 104, 14, 92, 72));
        if (i == 0) p.background(uix_pixel(90, 160, 230, 255));
        else if (i < 5) p.background({sky, gradient_fit(i == 1 ? int(gradient_fit::down) : i == 2 ? int(gradient_fit::across) : i == 3 ? int(gradient_fit::diagonal) : int(gradient_fit::outward))});
        else p.background(woven);
        k.caption(s.root, names[i], box(14 + i * 104, 90, 92, 20));
    }
    s.run();
}

static void shadows(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static control_theme all[5] = {light_theme, light_theme, light_theme, light_theme, light_theme};
    for (control_theme& t : all) {
        t.normal.background = white;
        t.normal.border_width = 0;
        t.normal.radius = 10;
        t.normal.shadow_color = uix_pixel(0, 0, 0, 90);
    }
    all[0].normal.shadow = shadow_style({0, 3}, 6);
    all[1].normal.shadow = shadow_style({0, 8}, 16);
    all[2].normal.shadow = shadow_style({0, 0}, 10);
    all[2].normal.shadow_color = uix_pixel(33, 150, 243, 200);
    all[3].normal.shadow = shadow_style({5, 5}, 0);
    all[4].normal.shadow = shadow_style({0, 2}, 6).as_inset();
    static const char* const names[] = {"{0, 3}, 6", "{0, 8}, 16", "{0, 0}, 10, in blue", "{5, 5}, 0", "as_inset()"};
    s.root.background(uix_pixel(236, 240, 246, 255));
    for (int i = 0; i < 5; ++i) {
        k.press(s.root, box(24 + i * 124, 24, 96, 48), "Button", 17).theme(&all[i]);
        k.caption(s.root, names[i], box(10 + i * 124, 94, 124, 22), text_justify::center, 13, uix_pixel(38, 44, 58, 255));
    }
    s.run();
}

static void handles(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    static control_theme all[4] = {default_theme, default_theme, default_theme, default_theme};
    // (the one in the docs)
    all[1].normal.handle.radius = 3;
    all[1].normal.handle.background = uix_pixel(255, 193, 7, 255);
    all[1].normal.handle.border = white;
    all[1].normal.handle.border_width = 1;
    all[1].normal.track_radius = 4;
    static constexpr uix_stop metal[] = {{0, uix_pixel(255, 255, 255, 255)}, {1, uix_pixel(150, 160, 176, 255)}};
    all[2].normal.handle.background = metal;
    all[2].normal.handle.border_width = 0;
    all[2].normal.handle.shadow_color = uix_pixel(0, 0, 0, 200);
    all[2].normal.handle.shadow = shadow_style({0, 2}, 3);
    all[3].normal.accent = uix_pixel(136, 14, 79, 255);
    all[3].normal.handle.background = pink;
    all[3].normal.handle.border_width = 0;
    static const char* const names[] = {"as it comes", "square, in the docs", "metal, with a shadow", "in one hue"};
    for (int i = 0; i < 4; ++i) {
        panel<surface_type>& p = k.add<panel<surface_type>>(s.root, box(10 + i * 157, 10, 150, 90));
        p.theme(&all[i]);
        k.add<slider<surface_type>>(p, box(8, 6, 134, 32)).value(60);
        switch_control<surface_type>& w = k.add<switch_control<surface_type>>(p, box(43, 50, 64, 34));
        w.value(true);
        k.caption(s.root, names[i], box(10 + i * 157, 102, 150, 22), text_justify::center, 13);
    }
    s.run();
}

// ---- input.md ----

static void focus(canvas_t& dst) {
    static const char* const names[] = {"a finger: nothing's marked", "tab", "right, and then down"};
    for (int i = 0; i < 3; ++i) {
        screen s(dst, box(12 + i * 209, 12, 198, 130));
        kept k;
        k.press(s.root, box(12, 12, 80, 38), "One");
        k.press(s.root, box(106, 12, 80, 38), "Two");
        k.press(s.root, box(12, 62, 80, 38), "Three");
        k.add<switch_control<surface_type>>(s.root, box(118, 66, 56, 30));
        s.run();
        if (i == 0) {
            s.finger(40, 30);
            s.lift();
        } else {
            s.key(key_code::tab);
        }
        if (i == 2) {
            s.key(key_code::right);
            s.key(key_code::down);
        }
        s.run();
        note(dst, names[i], box(8 + i * 209, 146, 206, 22), text_justify::center, 14);
    }
}

static void encoders(canvas_t& dst) {
    static const char* const names[] = {"turned: it has the focus", "pressed: it's being edited", "turned: its value changes"};
    for (int i = 0; i < 3; ++i) {
        screen s(dst, box(12 + i * 209, 12, 198, 130));
        encoder_data given = {};
        encoder_input wheel([](encoder_data& d, void* state) {
            d = *(encoder_data*)state;
            ((encoder_data*)state)->turned = 0;
        }, &given);
        s.disp.add(wheel);
        kept k;
        slider<surface_type>& level = k.add<slider<surface_type>>(s.root, box(12, 14, 174, 32));
        level.value(30);
        level.step(5);
        k.press(s.root, box(12, 74, 80, 38), "Cancel");
        k.press(s.root, box(106, 74, 80, 38), "OK");
        given.turned = 1;
        s.run();
        if (i > 0) {
            given.pressed = true;
            s.run(48);
            given.pressed = false;
            s.run(48);
        }
        if (i > 1) given.turned = 8;
        s.run();
        note(dst, names[i], box(8 + i * 209, 146, 206, 22), text_justify::center, 14);
    }
}

// ---- scrolling.md ----

static void scrolling(canvas_t& dst) {
    static const char* const names[] = {"as it begins", "scroll_to(0, 130)", "pulled past the end"};
    static const char* const cards[] = {"One", "Two", "Three", "Four", "Five", "Six"};
    for (int i = 0; i < 3; ++i) {
        screen s(dst, box(40 + i * 200, 12, 160, 200));
        kept k;
        scroll_panel<surface_type>& p = k.add<scroll_panel<surface_type>>(s.root, box(0, 0, 160, 200));
        p.margin(8);
        for (int c = 0; c < 6; ++c) k.press(p, box(10, 8 + c * 60, 136, 52), cards[c]);
        s.run(16);
        if (i == 1) p.scroll_to(0, 130, true), s.run(260), p.scroll_to(0, 130, false);
        if (i == 2) {
            p.scroll_to(0, 1000, false);
            s.run();
            for (int y = 190; y >= 90; y -= 10) s.finger(80, y);
        }
        s.run();
        note(dst, names[i], box(30 + i * 200, 216, 180, 22), text_justify::center, 14);
    }
}

// ---- custom_controls.md: the controls that are there, as they are there ----

template <typename SurfaceType>
class led : public uix::control<SurfaceType> {
    bool m_on;

   protected:
    void on_paint(SurfaceType& destination, const uix::paint_context& context) override {
        const uix::control_style& s = this->style();
        const uix::srect16 all(uix::spoint16(0, 0), this->dimensions());
        const uix::uix_paint& paint = m_on ? s.accent : s.background;
        gfx::draw::filled_ellipse(destination, all, paint.in(all), context.scratch(), context.clip);
    }

   public:
    led() : m_on(false) {}
    void on(bool value) {
        if (value == m_on) return;
        m_on = value;
        this->invalidate();
    }
};
class framed_panel : public uix::panel<surface_type> {
   protected:
    void on_paint(surface_type& destination, const uix::paint_context& context) override {
        uix::panel<surface_type>::on_paint(destination, context);
        gfx::draw::fast_rectangle(destination, uix::srect16(uix::spoint16(0, 0), dimensions()), gfx::color<surface_type::pixel_type>::white);
    }
};
class sky_panel : public uix::panel<surface_type> {
   protected:
    void on_paint(surface_type& destination, const uix::paint_context& context) override {
        uix::control_base* const from = cover(context.clip);
        if (from == nullptr) {
            const uix::gradient_stop<uix::uix_pixel> stops[] = {{0, uix::uix_pixel(10, 20, 60, 255)}, {1, uix::uix_pixel(80, 120, 200, 255)}};
            gfx::draw::filled_rectangle(destination, context.clip, uix::linear_gradient(uix::rect16(uix::point16(0, 0), uix::point16(0, uint16_t(dimensions().height))), stops));
        }
        paint_controls(destination, context, from);
    }

   public:
    bool opaque() const override { return true; }
};
class spinner : public uix::control<surface_type> {
    int m_angle;

   protected:
    void on_paint(surface_type& destination, const uix::paint_context& context) override {
        const uix::srect16 all(uix::spoint16(0, 0), dimensions());
        gfx::draw::arc(destination, all.inflate(-3, -3), style().accent.in(all), m_angle, m_angle + 270, 4, uix::line_cap::round, context.scratch(), context.clip);
    }

   public:
    explicit spinner(int angle) : m_angle(angle) {}
};
static void custom(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    kept k;
    for (int i = 0; i < 2; ++i) k.add<led<surface_type>>(s.root, box(20 + i * 52, 34, 40, 40)).on(i != 0);
    k.caption(s.root, "led", box(14, 104, 104, 22));
    framed_panel& f = k.add<framed_panel>(s.root, box(138, 14, 120, 80));
    k.press(f, box(20, 20, 80, 40), "OK");
    k.caption(s.root, "framed_panel", box(138, 104, 120, 22));
    sky_panel& p = k.add<sky_panel>(s.root, box(278, 14, 120, 80));
    k.press(p, box(20, 20, 80, 40), "OK");
    k.caption(s.root, "sky_panel", box(278, 104, 120, 22));
    for (int i = 0; i < 4; ++i) k.add<spinner>(s.root, box(420 + i * 52, 34, 40, 40), i * 60);
    k.caption(s.root, "spinner, a sixth of a turn apart", box(410, 104, 220, 22));
    s.run();
}

// ---- 8.5: what cover() saves ----
static void covering(canvas_t& dst) {
    const srect16 at[] = {box(64, 64, 170, 100), box(94, 48, 170, 100), box(124, 32, 170, 100)};
    static const pixel_t colors[] = {pixel_t(66, 165, 245), pixel_t(255, 167, 38), pixel_t(102, 187, 106)};
    static const char* const names[] = {"A", "B", "C (opaque)"};
    const srect16 clips[] = {box(150, 70, 120, 40), box(70, 120, 120, 40)};
    static const char* const said[] = {"cover() gives C, so C's all that's painted", "cover() gives null, so everything is"};
    for (int i = 0; i < 2; ++i) {
        const int dx = i * 316;
        DRAW(draw::filled_rectangle(dst, box(20 + dx, 14, 290, 164), pixel_t(222, 227, 236)));
        note(dst, "background", box(26 + dx, 16, 100, 20), text_justify::center_left, 13, faint);
        for (int c = 0; c < 3; ++c) {
            const srect16 r = at[c].offset(int16_t(dx), 0);
            DRAW(draw::filled_rectangle(dst, r, colors[c]));
            note(dst, names[c], srect16(int16_t(r.x1 + 6), int16_t(r.y1 + 2), r.x2, int16_t(r.y1 + 20)), text_justify::top_left, 13, ink);
        }
        const srect16 clip = clips[i].offset(int16_t(dx), 0);
        DRAW(draw::filled_rectangle(dst, clip, uix_pixel(255, 255, 255, 110)));
        DRAW(draw::rectangle(dst, clip, mark, 3));
        note(dst, "clip", clip, text_justify::center, 15, mark);
        note(dst, said[i], box(10 + dx, 182, 310, 22), text_justify::center, 13);
    }
}

// ---- examples.md ----

static void example_thermostat(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    thermostat all(s.disp, regular());
    s.run();
}
static void example_monitor(canvas_t& dst) {
    screen s(dst, srect16(dst.bounds()));
    monitor all(s.disp, regular(), gfx::default_allocator());
    for (int i = 0; i < 61; ++i) {
        const double t = i * 0.17;
        all.add(int(46 + 24 * sin(t) + 9 * sin(t * 4.3)), int(61 + 8 * sin(t * 0.6)));
        s.run(16);
    }
}
static void example_settings(canvas_t& dst) {
    for (int i = 0; i < 2; ++i) {
        const srect16 at = box(60 + i * 280, 10, 240, 320);
        screen s(dst, at);
        settings all(s.disp, regular());
        s.run();
        if (i) all.page().scroll_to(0, 1000, false);
        s.run();
        DRAW(draw::fast_rectangle(dst, at.inflate(1, 1), pixel_t(205, 211, 222)));
    }
}

struct picture final {
    const char* name;
    uint16_t width, height;
    void (*draw)(canvas_t&);
};
static const picture pictures[] = {{"hello", 320, 240, hello},
                                   {"gallery", 640, 396, gallery},
                                   {"parts", 640, 228, parts},
                                   {"backgrounds", 640, 136, backgrounds},
                                   {"strips", 640, 226, strips},
                                   {"screens", 640, 216, screens},
                                   {"bounds", 640, 232, bounds},
                                   {"states", 640, 372, states},
                                   {"frames", 640, 156, frames},
                                   {"labels", 640, 218, labels},
                                   {"buttons", 640, 128, buttons},
                                   {"sliders", 640, 164, sliders},
                                   {"dials", 640, 162, dials},
                                   {"switches", 640, 102, switches},
                                   {"pictures_and_icons", 640, 176, pictures_and_icons},
                                   {"graphs", 640, 196, graphs},
                                   {"codes", 640, 194, codes},
                                   {"lists", 640, 230, lists},
                                   {"text_boxes", 640, 174, text_boxes},
                                   {"keyboards", 640, 228, keyboards},
                                   {"consoles", 640, 220, consoles},
                                   {"choices", 640, 196, choices},
                                   {"message_boxes", 640, 210, message_boxes},
                                   {"pages", 640, 196, pages},
                                   {"painters", 344, 128, painters},
                                   {"themes", 640, 226, themes},
                                   {"own_themes", 640, 204, own_themes},
                                   {"paints", 640, 118, paints},
                                   {"shadows", 640, 124, shadows},
                                   {"handles", 640, 132, handles},
                                   {"focus", 640, 174, focus},
                                   {"encoders", 640, 174, encoders},
                                   {"scrolling", 640, 244, scrolling},
                                   {"custom", 640, 134, custom},
                                   {"covering", 640, 210, covering},
                                   {"example_thermostat", 320, 240, example_thermostat},
                                   {"example_monitor", 480, 272, example_monitor},
                                   {"example_settings", 640, 340, example_settings}};

int main(int argc, char** argv) {
    for (const picture& p : pictures) {
        if (argc > 1 && strcmp(argv[1], p.name) != 0) continue;
        canvas_t dst = gfx::create_bitmap<pixel_t>(size16(p.width, p.height));
        if (!dst.initialized()) return 1;
        dst.fill(paper);
        p.draw(dst);
        char path[1024];
        snprintf(path, sizeof(path), "%s/%s.png", UIX_DOC_IMAGES, p.name);
        const bool ok = docs::png_writer::write(path, p.width, p.height, [&](int x, int y) {
            const pixel_t px = dst.point(point16(uint16_t(x), uint16_t(y)));
            return uint32_t(px.logical_value());
        });
        printf("%s: %s\n", p.name, ok ? "ok" : "couldn't write it");
        if (!ok) ++failures;
        gfx::free_bitmap(dst);
    }
    return failures ? 1 : 0;
}
