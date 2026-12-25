// Controls, panels and labels: what's drawn is what a whole redraw would draw, whatever changed
#include <uix.hpp>

#include <string.h>

#include "test_harness.hpp"
#include "../../../espmon_bench/common/monoxbold_data.hpp"

namespace {
using namespace uix;
using px = gfx::rgb_pixel<16>;
using display_type = display<px>;
using surface_type = display_type::surface_type;
constexpr int W = 90, H = 70;

struct counter final : public control<surface_type> {
    int paints = 0;
    bool solid = true;
    px ink = gfx::color<px>::red;
    bool opaque() const override { return solid; }
    void on_paint(surface_type& to, const paint_context& context) override {
        ++paints;
        const ssize16 d = dimensions();
        CHECK(srect16(0, 0, int16_t(d.width - 1), int16_t(d.height - 1)).contains(context.clip));
        // (over all there is, so that it's uix that keeps it inside)
        (void)gfx::draw::fast_filled_rectangle(to, srect16(-200, -200, 200, 200), ink);
    }
};
struct rig {
    display_type disp{size16(W, H)};
    uint16_t glass[W * H];
    alignas(4) uint8_t buffer[W * 7 * 2];
    int flushed = 0;
    rig() {
        memset(glass, 0, sizeof(glass));
        disp.on_flush_callback([](const flush_info& i, void* s) {
            rig& r = *(rig*)s;
            for (int y = i.bounds.y1; y <= i.bounds.y2; ++y) memcpy(r.glass + y * W + i.bounds.x1, (const uint8_t*)i.data + size_t(y - i.bounds.y1) * i.bounds.width() * 2u, i.bounds.width() * 2u);
            r.flushed += int(i.bounds.width()) * i.bounds.height();
            r.disp.flush_complete();
        }, this);
        CHECK(disp.buffers(update_mode::partial, sizeof(buffer), buffer) == uix_result::success);
    }
    int update() {
        flushed = 0;
        while (disp.dirty()) (void)disp.update();
        return flushed;
    }
    // whether what's shown is what drawing all of it again gives
    bool right() {
        (void)update();
        static uint16_t was[W * H];
        memcpy(was, glass, sizeof(was));
        disp.invalidate();
        (void)update();
        return memcmp(was, glass, sizeof(was)) == 0;
    }
    uint16_t at(int x, int y) const { return glass[y * W + x]; }
};
uint16_t raw(px p) { return uint16_t(p.value); }

gfx::vector_font& test_font() {
    static gfx::const_buffer_stream stream(monoxbold_data, sizeof(monoxbold_data));
    static gfx::ttf_font_decoder decoder(stream);
    static const bool ready = decoder.initialize() == gfx::gfx_result::success;
    static gfx::vector_font f(decoder);
    CHECK(ready);
    return f;
}
}  // namespace

TEST(controls_are_linked_in_order) {
    panel<surface_type> p, other;
    counter a, b, c;
    p.controls({&a, &b});
    CHECK(p.first() == &a && a.next() == &b && b.next() == nullptr && a.parent() == &p);
    p.controls().push_back(c);
    CHECK(b.next() == &c);
    other.controls().push_back(a);  // one place at a time
    CHECK(a.parent() == &other && p.first() == &b && a.next() == nullptr);
    {
        counter gone;
        p.controls().push_back(gone);
        CHECK(c.next() == &gone);
    }
    CHECK(c.next() == nullptr);
    p.controls().remove(b);
    CHECK(p.first() == &c && b.parent() == nullptr);
    p.controls().push_back(c);  // again: to the front
    CHECK(p.first() == &c && c.next() == nullptr);
    p.controls().push_back(other);
    other.controls().push_back(p);  // it's in there
    p.controls().push_back(p);
    CHECK(p.parent() == nullptr && other.parent() == &p);
}
TEST(controls_are_a_container) {
    using type = panel<surface_type>;
    type p, other;
    counter a, b, c, d;
    CHECK(p.controls().empty() && p.controls().size() == 0 && p.controls().begin() == p.controls().end());
    p.controls({&a, &b, &c});
    CHECK_EQ(p.controls().size(), size_t(3));
    CHECK(&p.controls().front() == &a && &p.controls().back() == &c);
    for (auto& i : p.controls()) i.visible(false);
    CHECK(!a.visible() && !b.visible() && !c.visible());
    const type& read_only = p;
    size_t seen = 0;
    for (const control_base& i : read_only.controls()) seen += !i.visible();
    CHECK_EQ(seen, size_t(3));
    // an iterator converts to a read-only one, and not back
    type::controls_type::const_iterator at = p.controls().begin();
    CHECK(at == p.controls().cbegin() && &*at == &a);
    ++at;
    CHECK(at->parent() == &p && &*at++ == &b && &*at == &c);
    CHECK((!gfx::helpers::is_same_v<decltype(*read_only.controls().begin()), decltype(*p.controls().begin())>));

    // in the middle, at the back, and past the end
    auto i = p.controls().insert(at, d);
    CHECK(&*i == &d && b.next() == &d && d.next() == &c && p.controls().size() == 4);
    p.controls().push_front(c);
    CHECK(p.first() == &c && d.next() == nullptr && p.controls().size() == 4);
    (void)p.controls().insert(p.controls().end(), c);
    CHECK(&p.controls().back() == &c && p.controls().size() == 4);
    (void)p.controls().insert(i, d);  // just behind itself: it stays
    CHECK(b.next() == &d && p.controls().size() == 4);

    // taking out some as it goes
    for (auto e = p.controls().begin(); e != p.controls().end();) {
        if (&*e == &b || &*e == &c) e = p.controls().erase(e);
        else ++e;
    }
    CHECK(p.controls().size() == 2 && p.first() == &a && a.next() == &d && d.next() == nullptr);
    CHECK(b.parent() == nullptr && c.parent() == nullptr);

    // the counts go with them from one to another, and with one that's destroyed
    other.controls().push_back(a);
    CHECK(p.controls().size() == 1 && other.controls().size() == 1);
    p.controls().remove(a);  // (it isn't in there)
    CHECK(a.parent() == &other && other.controls().size() == 1 && p.controls().size() == 1);
    {
        counter gone;
        p.controls().push_back(gone);
        CHECK_EQ(p.controls().size(), size_t(2));
    }
    CHECK_EQ(p.controls().size(), size_t(1));
    p.controls().push_back(other);
    CHECK(other.controls().insert(other.controls().begin(), p) == other.controls().end());  // it's in there
    CHECK(p.parent() == nullptr && other.controls().size() == 1);
    p.controls().clear();
    CHECK(p.controls().empty() && p.controls().size() == 0 && other.parent() == nullptr);
    other.controls({&a, &b});
    CHECK_EQ(other.controls().size(), size_t(2));
}
TEST(controls_draw_only_what_changed) {
    rig r;
    panel<surface_type> root, inner;
    counter a, b;
    root.background(uix_pixel(0, 0, 255, 255));
    root.controls({&a, &inner});
    inner.controls({&b});
    a.bounds(srect16(2, 3, 21, 12));
    inner.bounds(srect16(40, 30, 69, 49));
    b.bounds(srect16(20, 10, 60, 60));  // it hangs off the panel
    b.ink = gfx::color<px>::white;
    CHECK(r.disp.root() == nullptr);
    r.disp.root(root);
    CHECK(root.dimensions().width == W && r.update() == W * H);
    CHECK_EQ(r.at(2, 3), raw(gfx::color<px>::red));
    CHECK_EQ(r.at(1, 3), raw(gfx::color<px>::blue));
    CHECK_EQ(r.at(60, 40), raw(gfx::color<px>::white));
    CHECK_EQ(r.at(69, 49), raw(gfx::color<px>::white));
    CHECK_EQ(r.at(70, 49), raw(gfx::color<px>::blue));  // cut off
    CHECK_EQ(r.at(69, 50), raw(gfx::color<px>::blue));
    // one control's area, and nobody else's paint
    a.ink = gfx::color<px>::green;
    a.invalidate();
    b.paints = 0;
    CHECK_EQ(r.update(), 20 * 10);
    CHECK_EQ(b.paints, 0);
    b.invalidate();
    CHECK_EQ(r.update(), 10 * 10);  // only what shows of it
    a.bounds(srect16(4, 3, 23, 12));
    CHECK(r.right());
    CHECK_EQ(r.at(2, 3), raw(gfx::color<px>::blue));
    a.visible(false);
    CHECK(r.right());
    CHECK_EQ(r.at(10, 5), raw(gfx::color<px>::blue));
    a.invalidate();
    CHECK(!r.disp.dirty());
    a.visible(true);
    inner.visible(false);
    CHECK(r.right());
    b.invalidate();
    CHECK(!r.disp.dirty());
}
TEST(controls_hide_what_is_under_them) {
    rig r;
    panel<surface_type> root;
    counter under, over;
    root.controls({&under, &over});
    under.bounds(srect16(0, 0, 49, 49));
    over.bounds(srect16(10, 10, 29, 29));
    over.ink = gfx::color<px>::white;
    root.background(uix_pixel(0, 0, 0, 255));
    r.disp.root(root);
    (void)r.update();
    under.paints = 0;
    over.invalidate();
    (void)r.update();
    CHECK_EQ(under.paints, 0);
    over.solid = false;
    over.invalidate();
    (void)r.update();
    CHECK(under.paints > 0);
}
TEST(display_root_can_come_and_go) {
    rig r;
    panel<surface_type> one, two;
    one.background(uix_pixel(255, 0, 0, 255));
    two.background(uix_pixel(255, 255, 255, 255));
    r.disp.root(one);
    (void)r.disp.update(false);  // in the middle of a frame
    r.disp.root(two);
    CHECK(r.right());
    for (int i = 0; i < W * H; ++i) CHECK(r.glass[i] == raw(gfx::color<px>::white));
    one.background(uix_pixel(0, 255, 0, 255));  // it isn't shown
    CHECK(!r.disp.dirty());
    {
        panel<surface_type> brief;
        r.disp.root(brief);
        CHECK(r.disp.root() == &brief);
    }
    CHECK(r.disp.root() == nullptr);
    {
        rig other;
        other.disp.root(two);
        r.disp.root(two);  // from one display to another
        CHECK(other.disp.root() == nullptr);
    }
    CHECK(r.disp.root() == &two);
    CHECK(r.disp.dimensions(size16(60, 40)) == uix_result::success);
    CHECK(two.dimensions().width == 60 && two.dimensions().height == 40);
}
TEST(label_text_fits_any_control) {
    rig r;
    gfx::font_glyph_cache glyphs;
    panel<surface_type> root;
    label<surface_type> l;
    r.disp.glyph_cache(&glyphs);
    root.background(uix_pixel(0, 0, 0, 255));
    root.controls().push_back(l);
    r.disp.root(root);
    l.font(test_font());
    l.color(uix_pixel(255, 255, 255, 255));
    const text_orientation ways[] = {text_orientation::horizontal, text_orientation::vertical_up, text_orientation::vertical_down};
    const char* const texts[] = {"CPU", "Memory", "72.14%", "g", "\xC2\xB0""C"};
    for (const text_orientation way : ways) {
        l.text_orientation(way);
        for (const char* text : texts) {
            l.text(text);
            for (const ssize16 d : {ssize16(30, 60), ssize16(60, 30), ssize16(12, 60), ssize16(70, 12), ssize16(9, 9)}) {
                l.bounds(srect16(spoint16(10, 5), d));
                const ssize16 t = l.text_dimensions();
                CHECK(t.width > 0 && t.width <= d.width && t.height <= d.height);
                // a pixel bigger doesn't
                const gfx::fixed24_8 size = l.actual_font_size();
                l.font_size(gfx::fixed24_8(int32_t((size.raw >> 8) + 1)));
                const ssize16 u = l.text_dimensions();
                CHECK(u.width > d.width || u.height > d.height || (way == text_orientation::horizontal ? u.height : u.width) >= (way == text_orientation::horizontal ? d.height : d.width));
                l.font_size(0);
                CHECK(l.actual_font_size() == size);
                CHECK(r.right());
                // and there's something there
                int lit = 0;
                for (int i = 0; i < W * H; ++i) lit += r.glass[i] != 0;
                CHECK(lit > 0);
            }
        }
    }
    // up and down are the same, turned over
    l.bounds(srect16(0, 0, W - 1, H - 1));
    l.text("Lf");
    l.text_orientation(text_orientation::vertical_up);
    (void)r.update();
    static uint16_t up[W * H];
    memcpy(up, r.glass, sizeof(up));
    l.text_orientation(text_orientation::vertical_down);
    (void)r.update();
    int64_t a = 0, b = 0;
    for (int i = 0; i < W * H; ++i) a += up[i], b += r.glass[i];
    CHECK(a != 0 && memcmp(up, r.glass, sizeof(up)) != 0);
}
TEST(label_autosize_takes_its_texts_size) {
    rig r;
    panel<surface_type> root;
    label<surface_type> l;
    root.background(uix_pixel(0, 0, 0, 255));
    root.controls().push_back(l);
    r.disp.root(root);
    l.font(test_font());
    l.color(uix_pixel(255, 255, 255, 255));
    l.bounds(srect16(5, 6, 14, 15));
    l.text("ab");
    l.autosize(true);
    CHECK(l.dimensions().width == 10 && l.dimensions().height == 10);  // with no size, the text fits it
    l.font_size(16);
    const ssize16 small = l.dimensions();
    CHECK(l.bounds().x1 == 5 && l.bounds().y1 == 6 && small.width != 10);
    CHECK(l.text_dimensions().width == small.width && l.text_dimensions().height == small.height);
    CHECK(r.right());
    l.text("abcd");
    CHECK(l.dimensions().width == small.width * 2 && l.dimensions().height == small.height);
    CHECK(r.right());
    l.text_orientation(text_orientation::vertical_up);
    CHECK(l.dimensions().height == small.width * 2 && l.dimensions().width == small.height);
    CHECK(r.right());
    l.margins(gfx::smargins16(1, 2, 3, 4));
    CHECK(l.dimensions().height == small.width * 2 + 6 && l.dimensions().width == small.height + 4);
    l.autosize(false);
    l.text("a");
    CHECK(l.dimensions().height == small.width * 2 + 6);
    l.text(nullptr);
    l.text("");
    CHECK(r.right());
}

// What the docs say about painting a panel (section 8.5)
namespace {
struct own_panel final : public scroll_panel<surface_type> {
    int mode = 0;  // 0: neither, 1: paint_controls(), 2: that with cover(), 3: panel's
    srect16 where;
    const control_base* covered = nullptr;
    void on_paint(surface_type& to, const paint_context& context) override {
        if (first() != nullptr) where = placed(*first());
        covered = cover(context.clip);
        control_base* const from = mode == 2 ? cover(context.clip) : nullptr;
        if (mode == 3) return panel<surface_type>::on_paint(to, context);
        if (from == nullptr) (void)gfx::draw::fast_filled_rectangle(to, context.clip, color<px>::navy);
        if (mode != 0) paint_controls(to, context, from);
    }
    bool opaque() const override { return true; }
};
}  // namespace
TEST(panel_painting_is_as_the_docs_say) {
    rig r;
    own_panel p;
    counter back, front;
    back.ink = color<px>::red;
    front.ink = color<px>::lime;
    back.bounds(srect16(0, 0, W - 1, 299));
    front.bounds(srect16(0, 0, W - 1, 299));
    p.controls({&back, &front});
    r.disp.root(p);
    const uint16_t navy = raw(color<px>::navy), lime = raw(color<px>::lime);
    (void)r.update();
    CHECK(r.at(5, 5) == navy && back.paints + front.paints == 0);  // nothing calls it, so nothing's drawn
    p.mode = 1;
    r.disp.invalidate();
    (void)r.update();
    CHECK(r.at(5, 5) == lime && back.paints > 0 && front.paints > 0);
    // cover() looks the same, and paints less
    p.mode = 2;
    back.paints = front.paints = 0;
    r.disp.invalidate();
    (void)r.update();
    CHECK(r.at(5, 5) == lime && back.paints == 0 && front.paints > 0 && p.covered == &front);
    front.solid = false;
    back.paints = 0;
    r.disp.invalidate();
    (void)r.update();
    CHECK(back.paints > 0 && p.covered == &back);
    // the panel's own does all of it
    p.mode = 3;
    front.paints = 0;
    r.disp.invalidate();
    (void)r.update();
    CHECK(r.at(5, 5) == lime && front.paints > 0);
    // scrolling leaves the bounds alone, and placed() is where it's got to
    back.bounds(srect16(0, 100, W - 1, 299));
    p.scroll_to(0, 60, false);
    (void)r.update();
    CHECK(back.bounds().y1 == 100 && p.where.y1 == 40 && p.where.y2 == 239);
}
