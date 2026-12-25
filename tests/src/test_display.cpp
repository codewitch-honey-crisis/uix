// The display's buffers and flushes, against simulated panels (sim_panel.hpp)
#include <uix.hpp>

#include "sim_panel.hpp"
#include "test_harness.hpp"

using namespace uix;

TEST(dirty_rects_never_lose_a_pixel) {
    sim::random_source rnd{3};
    int lost = 0, overfull = 0;
    for (int k = 0; k < 400; ++k) {
        dirty_rects d;
        static bool want[64][64];
        memset(want, 0, sizeof(want));
        const int n = 1 + rnd(80), most = 1 + rnd(20);
        for (int i = 0; i < n; ++i) {
            const int x = rnd(60), y = rnd(60);
            const rect16 r(uint16_t(x), uint16_t(y), uint16_t(x + rnd(most) > 63 ? 63 : x + rnd(most) % (64 - x)), uint16_t(y + rnd(most) % (64 - y)));
            const rect16 a = r.normalize();
            d.add(a);
            for (int v = a.y1; v <= a.y2; ++v)
                for (int u = a.x1; u <= a.x2; ++u) want[v][u] = true;
            if (d.size() > dirty_rects::capacity) ++overfull;
        }
        for (int v = 0; v < 64; ++v)
            for (int u = 0; u < 64; ++u) {
                bool in = false;
                for (size_t i = 0; i < d.size(); ++i) in = in || d[i].intersects(point16(uint16_t(u), uint16_t(v)));
                if (want[v][u] && !in) ++lost;
            }
        rect16 b;
        CHECK(d.bounds(&b));
    }
    CHECK_EQ(lost, 0);
    CHECK_EQ(overfull, 0);
}
TEST(dirty_rects_are_a_container) {
    dirty_rects d;
    CHECK(d.begin() == d.end());
    d.add(rect16(0, 0, 3, 3));
    d.add(rect16(100, 100, 103, 103));
    uint32_t pixels = 0;
    for (const rect16& r : d) pixels += uint32_t(r.width()) * r.height();
    CHECK_EQ(pixels, d.pixels());
    CHECK(d.data() == d.begin() && d.end() - d.begin() == 2);
    CHECK(d.front() == d[0] && d.back() == d[1]);
}
TEST(dirty_rects_join_what_is_cheaper_joined) {
    dirty_rects d;
    d.add(rect16(0, 0, 9, 9));
    d.add(rect16(2, 2, 5, 5));  // inside it
    CHECK_EQ(d.size(), size_t(1));
    d.add(rect16(10, 0, 19, 9));  // right beside it
    CHECK_EQ(d.size(), size_t(1));
    CHECK(d[0] == rect16(0, 0, 19, 9));
    d.add(rect16(40, 40, 41, 41));  // far off
    CHECK_EQ(d.size(), size_t(2));
    CHECK_EQ(d.pixels(), uint32_t(204));
}

// every mode, number of buffers, buffer size, alignment and way of finishing a transfer, with
// things changing at any time. What's on the glass has to come out right, and the panel's
// memory must never be drawn in while it's reading it
template <typename P>
static void soak(uint32_t salt, int runs) {
    using rig = sim::rig<P>;
    for (int k = 0; k < runs; ++k) {
        rig r(uint32_t(k) * 7919u + salt);
        r.how = sim::finish(r.rnd(3));
        if (r.how == sim::finish::poll) r.polled();
        const int count = 1 + r.rnd(3);
        const bool direct = r.rnd(2) != 0, full = r.rnd(2) != 0;
        const size16 aligns[] = {{1, 1}, {1, 8}, {8, 1}, {4, 2}, {16, 3}};
        const size16 a = aligns[r.rnd(5)];
        if (r.rnd(2) != 0) {
            CHECK(r.disp.alignment(a) == uix_result::success);
            r.align = a;
        }
        size_t size = rig::frame;
        // (from room for one aligned block up to a few rows, and now and then a lot)
        if (!direct) size = 34 * size_t(P::bit_depth == 1 ? 1 : P::bit_depth / 4) + size_t(r.rnd(r.rnd(4) != 0 ? 200 : int(rig::frame) - 140));
        if (size > rig::frame) size = rig::frame;
        if (direct && r.rnd(2) != 0) r.disp.slice(uint32_t(r.rnd(1000)));
        const uix_result set = r.disp.buffers(direct ? update_mode::direct : update_mode::partial, size, r.buffers[0], count > 1 ? r.buffers[1] : nullptr, count > 2 ? r.buffers[2] : nullptr);
        if (set != uix_result::success) {
            CHECK(!direct && set == uix_result::out_of_memory);
            continue;
        }
        bool ends = true;
        for (int i = 0; i < 25 && ends; ++i) {
            // some changes between updates, in the middle of frames and out of them
            for (int j = r.rnd(4); j > 0; --j) r.change();
            for (int j = r.rnd(12); j > 0; --j) {
                CHECK(r.disp.update(full) == uix_result::success);
                r.time_passes();
            }
            if (r.rnd(6) == 0) {
                ends = r.finish_all(full);
                CHECK_EQ(r.wrong(), 0);
            }
        }
        ends = ends && r.finish_all(full);
        CHECK(ends);
        CHECK_EQ(r.wrong(), 0);
        CHECK_EQ(r.faults(), 0);
        CHECK(r.disp.state() == update_state::idle);
        if (r.wrong() != 0 || r.faults() != 0 || !ends)
            printf("    run %d: %s, %d buffers of %d, align %dx%d, finish %d, full %d: wrong %d, corrupted %d, overlapping %d, misaligned %d, outside %d\n", k, direct ? "direct" : "partial", count, int(size), r.align.width,
                   r.align.height, int(r.how), full, r.wrong(), r.corrupted, r.overlapping, r.misaligned, r.outside);
    }
}
TEST(display_soak_rgb565) { soak<gfx::rgb_pixel<16>>(1, 600); }
TEST(display_soak_rgb565_be) { soak<gfx::rgb_pixel<16, gfx::endian::big>>(2, 200); }
TEST(display_soak_gray8) { soak<gfx::gsc_pixel<8>>(3, 300); }
TEST(display_soak_gray4) { soak<gfx::gsc_pixel<4>>(4, 300); }
TEST(display_soak_mono) { soak<gfx::gsc_pixel<1>>(5, 300); }

using px16 = gfx::rgb_pixel<16>;
using rig16 = sim::rig<px16>;

TEST(display_update_never_waits) {
    // a panel that never finishes: every way of calling it has to come back
    for (int count = 1; count <= 3; ++count) {
        for (int direct = 0; direct < 2; ++direct) {
            rig16 r(9);
            r.how = sim::finish::interrupt;
            CHECK(r.disp.buffers(direct ? update_mode::direct : update_mode::partial, direct ? rig16::frame : 61 * 10 * 2, r.buffers[0], count > 1 ? r.buffers[1] : nullptr, count > 2 ? r.buffers[2] : nullptr) == uix_result::success);
            r.disp.on_flush_callback([](const flush_info&, void*) {});
            for (int i = 0; i < 50; ++i) {
                r.disp.invalidate();
                CHECK(r.disp.update(true) == uix_result::success);
            }
            CHECK(r.disp.flushing());
            CHECK(r.disp.state() == update_state::waiting);
            // it drew in the buffers that it had, and no more
            CHECK_EQ(r.paints, count);
        }
    }
}
TEST(display_update_false_is_one_flush) {
    rig16 r(5);
    CHECK(r.disp.buffers(update_mode::partial, 61 * 10 * 2, r.buffers[0]) == uix_result::success);
    for (int i = 1; i <= 5; ++i) {
        CHECK(r.disp.state() == update_state::busy);
        CHECK(r.disp.update(false) == uix_result::success);
        CHECK_EQ(r.flushes, i);
        CHECK_EQ(r.paints, i);
    }
    CHECK_EQ(r.frames, 1);
    CHECK(r.disp.state() == update_state::idle);
    CHECK_EQ(r.wrong(), 0);
}
TEST(display_direct_slices) {
    // update(false) paints a little at a time, and there's one flush at the end
    rig16 r(5);
    CHECK(r.disp.buffers(update_mode::direct, rig16::frame, r.buffers[0]) == uix_result::success);
    r.disp.slice(61 * 5);
    int calls = 0;
    while (r.disp.dirty() && calls < 100) {
        r.painted = 0;
        (void)r.disp.update(false);
        CHECK(r.painted <= 61 * 5);
        ++calls;
    }
    CHECK_EQ(calls, 10);
    CHECK_EQ(r.flushes, 1);
    CHECK_EQ(r.wrong(), 0);
    // and update() does it in one
    r.disp.invalidate();
    r.paints = 0;
    (void)r.disp.update();
    CHECK_EQ(r.paints, 1);
    CHECK_EQ(r.flushes, 2);
}
TEST(display_comes_to_an_end) {
    // something that invalidates itself each time it's painted: a frame for each update()
    rig16 r(5);
    r.scene.at[0] = srect16(3, 3, 12, 12);
    CHECK(r.disp.buffers(update_mode::partial, 61 * 10 * 2, r.buffers[0]) == uix_result::success);
    r.self_dirty = true;
    for (int i = 1; i <= 10; ++i) {
        CHECK(r.disp.update(true) == uix_result::success);
        CHECK_EQ(r.frames, i);
        CHECK(r.disp.dirty());
    }
}
TEST(display_direct_draws_what_buffers_missed) {
    // 1 buffer draws what changed. 2 draw the last frame's as well, and 3 the last two frames'
    for (int count = 1; count <= 3; ++count) {
        rig16 r(5);
        CHECK(r.disp.buffers(update_mode::direct, rig16::frame, r.buffers[0], count > 1 ? r.buffers[1] : nullptr, count > 2 ? r.buffers[2] : nullptr) == uix_result::success);
        for (int i = 0; i < 4; ++i) {
            r.disp.invalidate();
            CHECK(r.finish_all(true));
        }
        for (int i = 0; i < 6; ++i) {
            r.disp.invalidate(srect16(int16_t(i * 10), 0, int16_t(i * 10 + 4), 4));
            r.painted = 0;
            (void)r.disp.update();
            if (i >= 3) CHECK_EQ(r.painted, uint32_t(25 * count));
            CHECK(r.info.bounds == rect16(uint16_t(i * 10), 0, uint16_t(i * 10 + 4), 4));
            if (i >= 3) CHECK_EQ(int(r.info.drawn.width()), 5 + 10 * (count - 1));
        }
        CHECK_EQ(r.wrong(), 0);
    }
}
TEST(display_e_paper) {
    // one flush for a frame, with what changed: the driver chooses a partial refresh or a full one
    sim::rig<gfx::gsc_pixel<1>> r(5);
    CHECK(r.disp.buffers(update_mode::direct, sizeof(r.glass), r.buffers[0]) == uix_result::success);
    CHECK(r.finish_all(true));
    CHECK_EQ(r.flushes, 1);
    CHECK(r.info.bounds == r.disp.bounds());
    r.disp.invalidate(srect16(10, 3, 12, 9));
    r.disp.invalidate(srect16(30, 20, 33, 22));
    CHECK(r.finish_all(true));
    CHECK_EQ(r.flushes, 2);
    CHECK(r.info.bounds == rect16(8, 3, 39, 22));
    CHECK(r.info.last);
    // nothing changed: nothing to refresh
    CHECK(r.finish_all(true));
    CHECK_EQ(r.flushes, 2);
}
TEST(display_setup_errors) {
    rig16 r(5);
    CHECK(r.disp.update() == uix_result::invalid_state);
    CHECK(r.disp.buffers(update_mode::direct, rig16::frame - 1, r.buffers[0]) == uix_result::out_of_memory);
    CHECK(r.disp.buffers(update_mode::partial, 100, nullptr) == uix_result::invalid_argument);
    CHECK(r.disp.buffers(update_mode::partial, 1, r.buffers[0]) == uix_result::out_of_memory);
    // nothing is changed under a panel that's reading it
    r.how = sim::finish::interrupt;
    CHECK(r.disp.buffers(update_mode::partial, 400, r.buffers[0], r.buffers[1]) == uix_result::success);
    (void)r.disp.update();
    if (r.busy) {
        CHECK(r.disp.buffers(update_mode::partial, 400, r.buffers[0]) == uix_result::invalid_state);
        CHECK(r.disp.dimensions(size16(47, 61)) == uix_result::invalid_state);
        CHECK(r.disp.alignment(size16(1, 8)) == uix_result::invalid_state);
    }
    CHECK(r.finish_all(true));
    CHECK(r.disp.buffers(update_mode::partial, 400, r.buffers[0]) == uix_result::success);
    CHECK(r.disp.dimensions(size16(47, 61)) == uix_result::success);
    CHECK(r.disp.dirty());
}

// Frame rates, against a clock: a 60 Hz panel that takes a new buffer at each vsync, and a
// picture that's always changing. Whole milliseconds, times 3 so that 60 Hz comes out even
static int frame_rate(int count, int render_ms) {
    struct model {
        int64_t now, vsync;
        bool waiting;
        int shown, cost;
        display<gfx::gsc_pixel<8>>* disp;
        void advance(int64_t t) {
            for (int64_t end = now + t; now < end;) {
                now = vsync < end ? vsync : end;
                if (now == vsync) {
                    vsync += 50;
                    if (waiting) {
                        waiting = false;
                        ++shown;
                        disp->flush_complete();
                    }
                }
            }
        }
    };
    static uint8_t mem[3][8 * 8];
    display<gfx::gsc_pixel<8>> d(size16(8, 8));
    model m = {0, 50, false, 0, render_ms * 3, &d};
    (void)d.buffers(update_mode::direct, 64, mem[0], mem[1], count > 2 ? mem[2] : nullptr);
    d.on_paint_callback([](display<gfx::gsc_pixel<8>>::surface_type&, const srect16&, void* s) { ((model*)s)->advance(((model*)s)->cost); }, &m);
    d.on_flush_callback([](const flush_info&, void* s) { ((model*)s)->waiting = true; }, &m);
    while (m.now < 3000 * 10) {
        d.invalidate();
        (void)d.update();
        if (d.state() == update_state::waiting) m.advance(1);
    }
    return (m.shown + 5) / 10;
}
TEST(display_third_buffer) {
    const int ms[] = {8, 20, 30};
    int two[3], three[3];
    for (int i = 0; i < 3; ++i) {
        two[i] = frame_rate(2, ms[i]);
        three[i] = frame_rate(3, ms[i]);
        printf("    %d ms to draw: %d fps with 2 buffers, %d with 3\n", ms[i], two[i], three[i]);
    }
    CHECK_EQ(two[0], 60);
    CHECK_EQ(three[0], 60);
    CHECK_EQ(two[1], 30);
    CHECK_EQ(three[1], 50);
    CHECK_EQ(two[2], 30);
    CHECK_EQ(three[2], 33);
}
