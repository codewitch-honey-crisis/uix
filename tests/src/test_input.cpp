// Touch: who gets which events
#include <uix.hpp>

#include "test_harness.hpp"

namespace {
using namespace uix;
using display_type = display<gfx::rgb_pixel<16>>;
using surface_type = display_type::surface_type;
using panel_type = panel<surface_type>;

struct box final : public control<surface_type> {
    void on_paint(surface_type&, const paint_context&) override {}
};
struct log_entry {
    event e;
    control_base* sender;
};
struct rig {
    display_type disp{size16(100, 80)};
    uint16_t buffer[100 * 8];
    uint32_t time = 1000;
    pointer_data next = {};
    int reports = 1;  // to be read in one update
    pointer_input touch;
    log_entry log[64];
    int count = 0;
    bool handle = false;
    rig() : touch([](pointer_data& d, void* s) {
        rig& r = *(rig*)s;
        for (int i = 0; i < r.next.count; ++i) d.add(r.next.points[i].location.x, r.next.points[i].location.y, r.next.points[i].id);
        if (--r.reports > 0) d.more = true;
    }, this) {
        disp.on_flush_callback([](const flush_info&, void* s) { ((rig*)s)->disp.flush_complete(); }, this);
        disp.on_clock_callback([](void* s) { return ((rig*)s)->time; }, this);
        CHECK(disp.buffers(update_mode::partial, sizeof(buffer), buffer) == uix_result::success);
        disp.add(touch);
    }
    void listen(control_base& c) { c.on_event_callback(heard, this); }
    static bool heard(const event& e, control_base& sender, void* s) {
        rig& r = *(rig*)s;
        if (r.count < 64) r.log[r.count++] = {e, &sender};
        return r.handle;
    }
    rig& at(int x, int y, int id = -1) {
        next.add(x, y, id);
        return *this;
    }
    // reads what's touching: what at() has said since the last time
    void go(int ms = 10) {
        count = 0;
        time += uint32_t(ms);
        CHECK(disp.update() == uix_result::success);
        next.count = 0;
    }
    bool was(int i, event_type type, const control_base& sender) const { return i < count && log[i].e.type == type && log[i].sender == &sender; }
};
}  // namespace

TEST(input_click_is_a_release_inside) {
    rig r;
    panel_type root;
    box a, b;
    root.controls({&a, &b});
    a.bounds(srect16(10, 10, 39, 29));
    b.bounds(srect16(50, 10, 79, 29));
    r.disp.root(root);
    r.listen(a);
    r.listen(b);
    r.at(20, 15).go();
    CHECK(r.count == 1 && r.was(0, event_type::press, a));
    CHECK(r.log[0].e.location.x == 20 && r.log[0].e.time == 1010 && r.log[0].e.pointer == &r.touch);
    const spoint16 p = a.to_local(r.log[0].e.location);
    CHECK(p.x == 10 && p.y == 5);
    r.at(20, 15).go();
    CHECK_EQ(r.count, 0);  // it hasn't moved
    r.at(60, 15).go();     // onto the other, and it's still the first one's
    CHECK(r.count == 1 && r.was(0, event_type::move, a));
    r.at(30, 20).go();
    CHECK(r.count == 1);
    r.go();
    CHECK(r.count == 2 && r.was(0, event_type::release, a) && r.was(1, event_type::click, a));
    CHECK(r.log[0].e.location.x == 30 && r.log[0].e.location.y == 20);  // where it last was
    r.at(20, 15).go();
    r.at(60, 15).go();
    r.go();
    CHECK(r.count == 1 && r.was(0, event_type::release, a));  // outside: no click
    r.at(5, 5).go();
    r.at(20, 15).go();
    CHECK_EQ(r.count, 0);  // it came down on the panel
    r.go();
}
TEST(input_events_go_outward_until_handled) {
    rig r;
    panel_type root, inner;
    box a;
    label<surface_type> text;
    root.controls({&inner});
    inner.controls({&a, &text});
    inner.bounds(srect16(10, 10, 60, 60));
    a.bounds(srect16(0, 0, 19, 19));
    text.bounds(srect16(20, 20, 39, 39));
    r.disp.root(root);
    r.listen(a);
    r.listen(inner);
    r.listen(root);
    r.at(12, 12).go();
    CHECK(r.count == 3 && r.was(0, event_type::press, a) && r.was(1, event_type::press, inner) && r.was(2, event_type::press, root));
    CHECK(r.log[2].e.target == &a);
    r.handle = true;
    r.go();
    CHECK(r.count == 2 && r.was(0, event_type::release, a) && r.was(1, event_type::click, a));
    // a label lets touches through, so it's the panel's click even from the label to its edge
    r.at(35, 35).go();
    CHECK(r.count == 1 && r.was(0, event_type::press, inner) && r.log[0].e.target == &inner);
    r.at(55, 55).go();
    r.go();
    CHECK(r.count == 2 && r.was(1, event_type::click, inner));
    text.touchable(true);
    CHECK(r.disp.control_at(spoint16(35, 35)) == &text);
}
TEST(input_contacts_are_on_their_own) {
    rig r;
    panel_type root;
    box a, b;
    root.controls({&a, &b});
    a.bounds(srect16(0, 0, 39, 39));
    b.bounds(srect16(50, 0, 89, 39));
    r.disp.root(root);
    r.listen(a);
    r.listen(b);
    // no numbers, and reported in any order: the nearest is the same one
    r.at(10, 10).at(60, 10).go();
    CHECK(r.count == 2 && r.was(0, event_type::press, a) && r.was(1, event_type::press, b));
    r.at(62, 12).at(12, 12).go();
    CHECK(r.count == 2 && r.was(0, event_type::move, b) && r.was(1, event_type::move, a));
    r.at(62, 12).go();
    CHECK(r.count == 2 && r.was(0, event_type::release, a) && r.was(1, event_type::click, a));
    r.go();
    CHECK(r.count == 2 && r.was(1, event_type::click, b));
    // with numbers, however far they go
    r.at(10, 10, 7).at(60, 10, 3).go();
    r.at(10, 10, 3).at(60, 10, 7).go();
    CHECK(r.count == 2 && r.was(0, event_type::move, b) && r.was(1, event_type::move, a));
    r.go();
    CHECK(r.count == 2 && r.was(0, event_type::release, a) && r.was(1, event_type::release, b));
    // two on one control: one click, when the last goes
    r.at(10, 10).at(30, 30).go();
    CHECK_EQ(r.touch.count(a), size_t(2));
    r.at(30, 30).go();
    CHECK(r.count == 1 && r.was(0, event_type::release, a));
    r.go();
    CHECK(r.count == 2 && r.was(1, event_type::click, a));
    // as many as there are, and no more
    for (int i = 0; i < 40; ++i) r.at(i, i);
    r.go();
    CHECK_EQ(r.count, UIX_CONTACTS);
    r.go();
    CHECK_EQ(r.count, UIX_CONTACTS + 1);
}
TEST(input_queued_taps_and_dropouts) {
    rig r;
    panel_type root;
    r.disp.root(root);
    r.listen(root);
    // down and up again, both waiting
    r.touch.release_delay(0);
    struct tap {
        int n = 0;
        static void read(pointer_data& d, void* s) {
            tap& t = *(tap*)s;
            const int n = t.n++;
            if (n == 0 || n == 2) d.add(5, 5);
            d.more = n < 3;
        }
    } t;
    pointer_input quick(tap::read, &t);
    r.disp.add(quick);
    r.go();
    CHECK(r.count == 6 && r.was(2, event_type::click, root) && r.was(5, event_type::click, root));
    r.disp.remove(quick);
    // a finger that's lost sight of for a moment
    r.touch.release_delay(30);
    r.at(5, 5).go();
    r.go(10);
    CHECK_EQ(r.count, 0);
    r.at(6, 5).go(10);
    CHECK(r.count == 1 && r.was(0, event_type::move, root));
    r.go(20);
    CHECK_EQ(r.count, 0);
    r.go(20);
    CHECK(r.count == 2 && r.was(1, event_type::click, root));
}
TEST(input_cancels_what_cannot_finish) {
    rig r;
    panel_type root, other;
    panel_type inner;
    box a;
    root.controls({&inner});
    inner.controls({&a});
    inner.bounds(srect16(0, 0, 49, 49));
    a.bounds(srect16(0, 0, 49, 49));
    r.disp.root(root);
    r.listen(a);
    const auto cancelled = [&] {
        const bool yes = r.was(0, event_type::cancel, a) && r.count == 1;
        r.at(12, 12).go();
        CHECK_EQ(r.count, 0);  // the rest of it's nobody's
        r.go();
        CHECK_EQ(r.count, 0);
        return yes;
    };
    const auto press = [&] {
        r.at(10, 10).go();
        CHECK(r.count == 1 && r.was(0, event_type::press, a));
        r.count = 0;
    };
    press();
    inner.visible(false);
    CHECK(cancelled());
    inner.visible(true);
    press();
    a.enabled(false);
    CHECK(cancelled());
    r.at(10, 10).go();
    a.enabled(true);
    r.go();
    CHECK_EQ(r.count, 0);  // it wasn't pressed
    press();
    root.controls().remove(inner);
    CHECK(cancelled());
    root.controls().push_back(inner);
    press();
    r.disp.root(other);
    CHECK(cancelled());
    r.disp.root(root);
    press();
    r.touch.capture(0, &root);
    CHECK(r.count == 1 && r.was(0, event_type::cancel, a));
    r.listen(root);
    r.at(12, 12).go();
    CHECK(r.count == 1 && r.was(0, event_type::move, root));
    r.go();
    CHECK(r.count == 1 && r.was(0, event_type::release, root));  // no press, and so no click
    root.on_event_callback(nullptr);
    press();
    r.disp.remove(r.touch);
    CHECK(r.count == 1 && r.was(0, event_type::cancel, a));
    r.disp.add(r.touch);
    r.go();
    {
        box brief;
        inner.controls().push_back(brief);
        brief.bounds(srect16(0, 0, 49, 49));
        r.at(10, 10).go();
        CHECK(r.touch.target(0) == &brief);
    }
    CHECK(r.touch.target(0) == nullptr);
    r.go();
}
TEST(input_handlers_can_change_anything) {
    // random touches, on controls whose handlers move, hide, disable, take out and put back one another
    static constexpr int N = 8;
    struct soak {
        rig r;
        panel_type roots[2], inner[2];
        box boxes[N];
        uint32_t seed = 99;
        int held[N + 4] = {};
        int presses = 0, clicks = 0;
        int rnd(int n) {
            seed = seed * 1103515245u + 12345u;
            return int((seed >> 16) % uint32_t(n));
        }
        control_base& any(int i) { return i < N ? (control_base&)boxes[i] : i < N + 2 ? (control_base&)inner[i - N] : (control_base&)roots[i - N - 2]; }
        void change() {
            box& b = boxes[rnd(N)];
            switch (rnd(9)) {
                case 0: b.visible(!b.visible()); break;
                case 1: b.enabled(!b.enabled()); break;
                case 2: inner[rnd(2)].controls().push_back(b); break;
                case 3: roots[rnd(2)].controls().push_back(b); break;
                case 4: if (b.parent() == &inner[0]) inner[0].controls().remove(b); break;
                case 5: r.disp.root(roots[rnd(2)]); break;
                case 6: inner[rnd(2)].visible(rnd(3) != 0); break;
                case 7: roots[rnd(2)].controls().push_back(inner[rnd(2)]); break;
                default: r.touch.capture(size_t(rnd(UIX_CONTACTS)), rnd(2) ? &b : nullptr); break;
            }
        }
    } s;
    for (panel_type& p : s.roots) p.bounds(srect16(0, 0, 99, 79));
    for (int i = 0; i < 2; ++i) {
        s.inner[i].bounds(srect16(int16_t(i * 40), 5, int16_t(i * 40 + 49), 70));
        s.roots[i].controls().push_back(s.inner[i]);
    }
    for (int i = 0; i < N; ++i) {
        s.boxes[i].bounds(srect16(int16_t(i * 9), int16_t(i * 6), int16_t(i * 9 + 25), int16_t(i * 6 + 25)));
        s.inner[i & 1].controls().push_back(s.boxes[i]);
    }
    for (int i = 0; i < N + 4; ++i) {
        s.any(i).on_event_callback([](const event& e, control_base& sender, void* p) {
            soak& k = *(soak*)p;
            if (e.target != &sender) return false;
            int i = 0;
            while (&k.any(i) != &sender) ++i;
            if (e.type == event_type::press) {
                ++k.held[i], ++k.presses;
                CHECK(sender.enabled() && sender.visible());
            }
            // (what's been captured had no press)
            if (e.type == event_type::cancel || e.type == event_type::release) k.held[i] -= k.held[i] > 0;
            if (e.type == event_type::click) {
                ++k.clicks;
                CHECK_EQ(k.held[i], 0);
            }
            if (k.rnd(3) == 0) k.change();
            return k.rnd(4) == 0;
        }, &s);
    }
    s.r.disp.root(s.roots[0]);
    for (int round = 0; round < 20000; ++round) {
        const int n = s.rnd(4);
        for (int i = 0; i < n; ++i) s.r.at(s.rnd(110) - 5, s.rnd(90) - 5, s.rnd(2) ? i : -1);
        if (s.rnd(6) == 0) s.change();
        s.r.go();
        for (int i = 0; i < 2; ++i) s.r.go();
        for (int i = 0; i < N + 4; ++i) CHECK_EQ(s.held[i], 0);  // everything that was pressed was told it's over
    }
    CHECK(s.presses > 1000 && s.clicks > 100);
}
