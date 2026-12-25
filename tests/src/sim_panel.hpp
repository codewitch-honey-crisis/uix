// Panels to test the display against, that catch what a real one would only show as a
// flicker. Each has "glass": what somebody looking at it would see.
#ifndef UIX_SIM_PANEL_HPP
#define UIX_SIM_PANEL_HPP
#include <string.h>

#include <uix.hpp>

namespace sim {
using namespace uix;

struct random_source {
    uint32_t seed;
    // 0 up to, not into, n
    int operator()(int n) {
        seed = seed * 1103515245u + 12345u;
        return int((seed >> 16) % uint32_t(n));
    }
};
// what's on the display: some boxes, over one another
constexpr int k_boxes = 6;
struct picture {
    srect16 at[k_boxes];
    uint8_t color[k_boxes];
    uint8_t back;
    uint8_t pixel(int x, int y) const {
        uint8_t c = back;
        for (int i = 0; i < k_boxes; ++i)
            if (at[i].intersects(spoint16(int16_t(x), int16_t(y)))) c = color[i];
        return c;
    }
};
template <typename P>
P shade(uint8_t v) {
    return gfx::convert<P>(gfx::gsc_pixel<8>(v));
}
enum struct finish {
    at_once,    // in the flush callback
    interrupt,  // some time later, at any point, painting included
    poll        // some time later, when it's asked
};

// A display, a panel of one kind or the other, and what it ought to show
template <typename P>
class rig final {
   public:
    static constexpr int W = 61, H = 47;  // (odd, so that nothing's a multiple of anything)
    static constexpr size_t frame = size_t(gfx::bitmap<P>::sizeof_buffer(size16(W, H)));
    using display_type = display<P>;

    display_type disp;
    picture scene;
    random_source rnd;
    finish how;
    size16 align;
    uint8_t glass[frame], held[frame];
    alignas(4) uint8_t buffers[3][frame + 8];
    // what's wrong
    int corrupted, overlapping, misaligned, outside, short_paints;
    // what happened
    int flushes, frames, paints;
    uint32_t painted, most_painted;
    bool busy;
    int left;
    flush_info info;
    int shown, coming;  // direct mode with buffers that the panel shows
    bool self_dirty;    // a control that invalidates itself whenever it's painted

    rig(uint32_t seed) : disp(size16(W, H)), scene(), rnd{seed}, how(finish::at_once), align(1, 1), corrupted(0), overlapping(0), misaligned(0), outside(0), short_paints(0), flushes(0), frames(0), paints(0), painted(0), most_painted(0), busy(false), left(0), info(), shown(-1), coming(-1), self_dirty(false) {
        memset(glass, 0, sizeof(glass));
        memset(held, 0, sizeof(held));
        memset(buffers, 0x5A, sizeof(buffers));
        // (bits past the last pixel are nobody's, but they're compared)
        for (uint8_t* b : {buffers[0], buffers[1], buffers[2]}) b[frame - 1] = 0;
        scene.back = 40;
        for (int i = 0; i < k_boxes; ++i) {
            scene.color[i] = uint8_t(rnd(256));
            scene.at[i] = place();
        }
        disp.on_paint_callback([](typename display_type::surface_type& to, const srect16& clip, void* s) { ((rig*)s)->paint(to, clip); }, this);
        disp.on_flush_callback([](const flush_info& i, void* s) { ((rig*)s)->flush(i); }, this);
    }
    srect16 place() {
        const int x = rnd(W + 10) - 10, y = rnd(H + 10) - 10;
        return srect16(int16_t(x), int16_t(y), int16_t(x + rnd(30)), int16_t(y + rnd(20)));
    }
    void polled() {
        disp.on_flush_poll_callback([](void* s) {
            rig& r = *(rig*)s;
            r.tick(false);
            return !r.busy;
        }, this);
    }
    // changes something, and invalidates it
    void change() {
        const int i = rnd(k_boxes);
        disp.invalidate(scene.at[i]);
        if (rnd(3) == 0) scene.color[i] = uint8_t(rnd(256));
        else scene.at[i] = place();
        disp.invalidate(scene.at[i]);
    }
    bool direct() const { return disp.mode() == update_mode::direct; }
    bool scans() const { return direct() && disp.buffer_count() > 1; }

    // ---- the panel ----
    void copy(const uint8_t* from, const rect16& r, bool whole) {
        gfx::bitmap<P> to(size16(W, H), glass);
        const gfx::const_bitmap<P> src(whole ? size16(W, H) : r.dimensions(), from);
        for (int y = r.y1; y <= r.y2; ++y)
            for (int x = r.x1; x <= r.x2; ++x) {
                P px;
                (void)src.point(whole ? point16(uint16_t(x), uint16_t(y)) : point16(uint16_t(x - r.x1), uint16_t(y - r.y1)), &px);
                (void)to.point(point16(uint16_t(x), uint16_t(y)), px);
            }
    }
    size_t held_bytes() const { return direct() ? frame : size_t(gfx::bitmap<P>::sizeof_buffer(info.bounds.dimensions())); }
    void done() {
        // it's been reading that memory all along
        if (memcmp(held, info.data, held_bytes()) != 0) ++corrupted;
        copy((const uint8_t*)info.data, scans() ? disp.bounds() : info.bounds, direct());
        if (scans()) shown = info.buffer;
        coming = -1;
        busy = false;
    }
    // some time goes by. interrupt: whether it's one that can say so
    void tick(bool interrupt) {
        // (a panel that shows its buffers is always reading one)
        if (scans() && shown >= 0 && memcmp(glass, buffers[shown], frame) != 0) ++corrupted;
        if (!busy || --left > 0) return;
        done();
        if (interrupt) disp.flush_complete();
    }
    void flush(const flush_info& i) {
        if (busy) ++overlapping;
        ++flushes;
        if (i.last) ++frames;
        info = i;
        const rect16& r = i.bounds;
        if (r.x1 > r.x2 || r.y1 > r.y2 || r.x2 >= W || r.y2 >= H || !i.drawn.contains(r)) ++outside;
        if (r.x1 % align.width != 0 || r.y1 % align.height != 0 || (r.x2 != W - 1 && (r.x2 + 1) % align.width != 0) || (r.y2 != H - 1 && (r.y2 + 1) % align.height != 0)) ++misaligned;
        if (!direct() && held_bytes() > disp.buffer_size()) ++outside;
        memcpy(held, i.data, held_bytes());
        busy = true;
        coming = i.buffer;
        left = 1 + rnd(5);
        if (how == finish::at_once) {
            done();
            disp.flush_complete();
        }
    }
    void time_passes() {
        if (how == finish::interrupt && rnd(2) != 0) tick(true);
    }

    // ---- what draws it ----
    void paint(typename display_type::surface_type& to, const srect16& clip) {
        ++paints;
        painted += uint32_t(clip.width()) * uint32_t(clip.height());
        if (painted > most_painted) most_painted = painted;
        if (to.dimensions() != size16(W, H)) ++short_paints;
        time_passes();
        // (not kept to the clip: the surface sees to that)
        (void)gfx::draw::filled_rectangle(to, to.bounds(), shade<P>(scene.back));
        for (int i = 0; i < k_boxes; ++i) {
            (void)gfx::draw::filled_rectangle(to, scene.at[i], shade<P>(scene.color[i]));
            time_passes();
        }
        if (self_dirty) disp.invalidate(scene.at[0]);
    }
    int wrong() const {
        const gfx::const_bitmap<P> g(size16(W, H), glass);
        int n = 0;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                P px;
                (void)g.point(point16(uint16_t(x), uint16_t(y)), &px);
                if (!(px == shade<P>(scene.pixel(x, y)))) ++n;
            }
        return n;
    }
    // updates until there's nothing left to do. False if that never comes
    bool finish_all(bool full) {
        for (int i = 0; i < 20000; ++i) {
            painted = 0;
            if (disp.update(full) != uix_result::success) return false;
            time_passes();
            if (!disp.dirty() && !disp.flushing()) return true;
        }
        return false;
    }
    int faults() const { return corrupted + overlapping + misaligned + outside + short_paints; }
};
}  // namespace sim
#endif
