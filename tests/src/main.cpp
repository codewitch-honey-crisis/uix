// uix's tests. Pass part of a test's name to run only those that have it.
#include <uix.hpp>

#include "test_harness.hpp"

TEST(core_version) {
    const gfx::gfx_version v = uix::version();
    CHECK_EQ(v.major, UIX_VERSION_MAJOR);
    CHECK_EQ(v.minor, UIX_VERSION_MINOR);
    CHECK_EQ(gfx::version().major, 3);
}

// uix's names for gfx's types are the same types, and both namespaces can be used at once
namespace both {
using namespace gfx;
using namespace uix;
static_assert(gfx::helpers::is_same_v<srect16, gfx::srect16>);
static_assert(gfx::helpers::is_same_v<uix_result, gfx_result>);
static_assert(gfx::helpers::is_same_v<text_encoder, gfx::text_encoder>);
static_assert(gfx::helpers::is_same_v<angle, gfx::angle> && gfx::helpers::is_same_v<coord, gfx::coord>);
// (a template too, and it can still work out its arguments)
inline auto across(const gradient_stop<uix_pixel> (&stops)[2]) { return linear_gradient(point16(0, 0), point16(9, 0), stops); }
}  // namespace both
TEST(core_aliases) {
    static const uix::gradient_stop<uix::uix_pixel> stops[2] = {{0, uix::color<uix::uix_pixel>::red}, {1, uix::color<uix::uix_pixel>::blue}};
    CHECK_EQ(both::across(stops).stops_count, size_t(2));
    const uix::srect16 r(uix::spoint16(-4, 2), uix::ssize16(10, 5));
    CHECK_EQ(r.x2, 5);
    static const uix::spoint16 points[] = {{0, 0}, {9, 0}, {4, 7}};
    CHECK_EQ(uix::const_spath16(points).size(), size_t(3));
#ifndef GFX_NO_FLOATING_POINT
    CHECK(uix::pointr(1.5f, 2).x == 1.5f);
#endif
    const uix::uix_result res = gfx::gfx_result::out_of_memory;
    CHECK(res != uix::uix_result::success);
}

// what a control draws on: a surface of the frame at any depth, always one type
TEST(core_nested_controls_share_a_type) {
    using frame_type = gfx::static_bitmap<gfx::rgb_pixel<16>, 40, 30>;
    using target = gfx::surface<frame_type>;
    using ink = gfx::color<gfx::rgb_pixel<16>>;
    static frame_type frame;
    const gfx::srect16 panel(5, 5, 24, 19), button(15, 12, 34, 26);  // it hangs off the panel
    target outer(frame, panel);
    target inner(frame, button, outer.target_bounds());
    CHECK(gfx::draw::filled_rectangle(inner, inner.bounds(), ink::white) == gfx::gfx_result::success);
    CHECK(frame.point(gfx::point16(24, 19)) == ink::white);
    CHECK(frame.point(gfx::point16(25, 19)) == ink::black);
    CHECK(frame.point(gfx::point16(24, 20)) == ink::black);
}

int main(int argc, char** argv) { return test::run_all(argc > 1 ? argv[1] : nullptr); }
