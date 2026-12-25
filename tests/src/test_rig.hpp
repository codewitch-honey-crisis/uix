#ifndef UIX_TEST_RIG_HPP
#define UIX_TEST_RIG_HPP
// A small display with a touch panel, for testing controls on
#include <uix.hpp>

#include <stdlib.h>
#include <string.h>

#include "test_harness.hpp"
#include "../../../espmon_bench/common/monoxbold_data.hpp"

namespace test_rig {
using namespace uix;
using px = gfx::rgb_pixel<16>;
constexpr int W = 120, H = 90;
using display_type = display<px>;
using surface_type = display_type::surface_type;

struct counted final {
    int64_t now = 0;
    int count = 0;
    bool fail = false;
    gfx::allocator alloc;
    counted() : alloc() {
        alloc.allocate = [](void* s, size_t size, size_t) -> void* {
            counted& c = *(counted*)s;
            if (c.fail) return nullptr;
            c.now += int64_t(size), ++c.count;
            return malloc(size);
        };
        alloc.deallocate = [](void* s, void* p, size_t size) {
            if (p != nullptr) ((counted*)s)->now -= int64_t(size);
            free(p);
        };
        alloc.state = this;
        alloc.caps = gfx::allocator_caps::heap();
    }
};
struct rig {
    display_type disp{size16(W, H)};
    uint16_t glass[W * H];
    alignas(4) uint8_t buffer[W * 11 * 2];
    panel<surface_type> root;
    gfx::font_glyph_cache glyphs;
    pointer_data points = {};
    pointer_input touch;
    int changes = 0, clicks = 0, releases = 0, flushed = 0;
    rig() : touch([](pointer_data& d, void* s) { d = ((rig*)s)->points; }, this) {
        memset(glass, 0, sizeof(glass));
        disp.on_flush_callback([](const flush_info& i, void* s) {
            rig& r = *(rig*)s;
            for (int y = i.bounds.y1; y <= i.bounds.y2; ++y) memcpy(r.glass + y * W + i.bounds.x1, (const uint8_t*)i.data + size_t(y - i.bounds.y1) * i.bounds.width() * 2u, i.bounds.width() * 2u);
            r.flushed += int(i.bounds.width()) * i.bounds.height();
            r.disp.flush_complete();
        }, this);
        CHECK(disp.buffers(update_mode::partial, sizeof(buffer), buffer) == uix_result::success);
        disp.glyph_cache(&glyphs);
        disp.on_clock_callback([](void* s) { return ((rig*)s)->time; }, this);
        disp.add(touch);
        root.background(uix_pixel(0, 0, 0, 255));
        root.on_event_callback([](const event& e, control_base&, void* s) {
            rig& r = *(rig*)s;
            r.changes += e.type == event_type::value_changed;
            r.clicks += e.type == event_type::click;
            r.releases += e.type == event_type::release;
            return false;
        }, this);
        disp.root(root);
    }
    uint32_t time = 0;
    // some time goes by, a frame at a time
    void wait(int ms) {
        for (; ms > 0; ms -= 16) {
            time += 16;
            (void)update();
        }
    }
    int update() {
        flushed = 0;
        do (void)disp.update();
        while (disp.dirty());
        return flushed;
    }
    bool right() {
        (void)update();
        uint16_t was[W * H];  // (not static: there can be a rig on each thread)
        memcpy(was, glass, sizeof(was));
        disp.invalidate();
        (void)update();
        return memcmp(was, glass, sizeof(was)) == 0;
    }
    void at(int x, int y) {
        points.count = 0;
        points.add(x, y);
        (void)update();
    }
    void up() {
        points.count = 0;
        (void)update();
    }
    // a finger that goes from one place to another
    void drag(int x1, int y1, int x2, int y2, int steps, int ms) {
        for (int i = 0; i <= steps; ++i) {
            time += uint32_t(i != 0 ? ms : 0);
            at(x1 + (x2 - x1) * i / steps, y1 + (y2 - y1) * i / steps);
        }
    }
    int lit() const {
        int n = 0;
        for (const uint16_t p : glass) n += p != 0;
        return n;
    }
};
inline gfx::vector_font& test_font() {
    static gfx::const_buffer_stream stream(monoxbold_data, sizeof(monoxbold_data));
    static gfx::ttf_font_decoder decoder(stream);
    static const bool ready = decoder.initialize() == gfx::gfx_result::success;
    static gfx::vector_font f(decoder);
    CHECK(ready);
    return f;
}
using icon_type = gfx::static_bitmap<gfx::alpha_pixel<4>, 9, 7>;
inline const icon_type& icon() {
    static icon_type i;
    (void)i.fill(gfx::alpha_pixel<4>(15));
    return i;
}
}  // namespace test_rig
using namespace test_rig;
#endif

