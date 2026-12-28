// The onscreen keyboard
#include "test_rig.hpp"

namespace {
using keyboard_type = keyboard<surface_type>;
struct keys_rig : rig {
    keyboard_type keys;
    text_box<surface_type> box;
    key_data waiting = {};
    key_input real;
    keys_rig() : real([](key_data& d, void* s) { d = ((keys_rig*)s)->waiting, ((keys_rig*)s)->waiting = key_data{}; }, this) {
        disp.add(real);
        keys.font(test_font());
        keys.bounds({0, 26, 119, 89});
        box.font(test_font());
        box.font_size(12);
        box.margins({3, 3, 3, 3});
        box.bounds({0, 0, 119, 24});
        root.controls({&box, &keys});
        CHECK(box.focus());
    }
    // the key that does something, on the page that's showing
    template <typename Match>
    bool find(const Match& match, keyboard_key* out_key) const {
        struct pass final {
            const Match& match;
            keyboard_key* out;
            bool found;
        } p{match, out_key, false};
        (void)keys.layout().layout(keys.state(), srect16(spoint16(0, 0), keys.dimensions()), [](const keyboard_key& k, void* s) {
            pass& q = *(pass*)s;
            if (!q.found && q.match(k)) *q.out = k, q.found = true;
            return uix_result::success;
        }, &p);
        return p.found;
    }
    spoint16 middle(const keyboard_key& k) const { return spoint16(int16_t(keys.bounds().x1 + (k.bounds.x1 + k.bounds.x2) / 2), int16_t(keys.bounds().y1 + (k.bounds.y1 + k.bounds.y2) / 2)); }
    template <typename Match>
    bool tap(const Match& match) {
        keyboard_key k;
        if (!find(match, &k)) return false;
        const spoint16 p = middle(k);
        time += 100;
        at(p.x, p.y);
        time += 50;
        up();
        return true;
    }
    bool type(uint32_t c) { return tap([c](const keyboard_key& k) { return k.character == c; }); }
    bool press(key_code c) { return tap([c](const keyboard_key& k) { return k.key == c; }); }
    bool act(keyboard_action a, int value = -1) { return tap([a, value](const keyboard_key& k) { return k.action == a && (value < 0 || k.value == value); }); }
};
}  // namespace

TEST(keyboard_types_into_what_has_the_focus) {
    keys_rig r;
    CHECK(r.type('h') && r.type('i') && strcmp(r.box.text(), "hi") == 0 && r.changes == 2);
    CHECK(r.box.focused() && !r.keys.focused() && r.right());
    CHECK(r.type(' ') && r.press(key_code::backspace) && r.press(key_code::backspace) && strcmp(r.box.text(), "h") == 0);
    // shift's for one, and twice is for all
    CHECK(r.act(keyboard_action::shift) && r.keys.state().shift == keyboard_shift::once && r.type('A') && r.type('b') && strcmp(r.box.text(), "hAb") == 0 && r.right());
    CHECK(r.act(keyboard_action::shift) && r.act(keyboard_action::shift) && r.keys.state().shift == keyboard_shift::locked && r.right());
    CHECK(r.type('C') && r.type('D') && r.act(keyboard_action::shift) && r.type('e') && strcmp(r.box.text(), "hAbCDe") == 0);
    // twice, but slowly, is off again
    CHECK(r.act(keyboard_action::shift));
    r.time += 1000;
    CHECK(r.act(keyboard_action::shift) && r.keys.state().shift == keyboard_shift::off);
    // to something else, whatever has the focus
    text_box<surface_type> other;
    r.keys.target(&other);
    CHECK(r.type('z') && strcmp(other.text(), "z") == 0 && strcmp(r.box.text(), "hAbCDe") == 0);
    r.keys.target(nullptr);
    r.disp.focus(nullptr);
    CHECK(r.type('z') && r.right());  // to nothing
}
TEST(keyboard_has_all_of_ascii) {
    keys_rig r;
    for (uint32_t c = ' '; c < 127; ++c) {
        bool found = false;
        for (uint8_t page = 0; page < 3 && !found; ++page)
            for (int shift = 0; shift < 2 && !found; ++shift) {
                r.keys.state(keyboard_state{page, shift ? keyboard_shift::once : keyboard_shift::off, 0});
                CHECK(r.box.text("") == uix_result::success);
                found = r.type(c) && r.box.text_byte_count() == 1 && uint32_t(uint8_t(r.box.text()[0])) == c;
            }
        CHECK(found);
    }
    // each page has a way to the others
    r.keys.state(keyboard_state{0, keyboard_shift::off, 0});
    CHECK(r.act(keyboard_action::page, 1) && r.keys.state().page == 1 && r.right());
    CHECK(r.act(keyboard_action::page, 2) && r.keys.state().page == 2 && r.right());
    CHECK(r.act(keyboard_action::page, 1) && r.act(keyboard_action::page, 0) && r.keys.state().page == 0 && r.right());
}
TEST(keyboard_layout_fills_it) {
    const qwerty_layout layout;
    for (int w = 100; w < 500; w += 37) {
        struct pass final {
            srect16 all;
            srect16 keys[64];
            int count;
        } p{srect16(0, 0, int16_t(w - 1), 119), {}, 0};
        for (uint8_t page = 0; page < 3; ++page) {
            p.count = 0;
            CHECK(layout.layout(keyboard_state{page, keyboard_shift::off, 0}, p.all, [](const keyboard_key& k, void* s) {
                pass& q = *(pass*)s;
                CHECK(q.all.contains(k.bounds) && k.bounds.x2 > k.bounds.x1 && k.bounds.y2 > k.bounds.y1);
                for (int i = 0; i < q.count; ++i) CHECK(!q.keys[i].intersects(k.bounds));
                q.keys[q.count++] = k.bounds;
                return uix_result::success;
            }, &p) == uix_result::success);
            CHECK(p.keys[0].x1 == 4 && p.keys[0].y1 == 4 && p.keys[9].x2 == w - 5 && p.keys[p.count - 1].x2 == w - 5 && p.keys[p.count - 1].y2 == 115);
        }
    }
}
TEST(keyboard_two_thumbs) {
    keys_rig r;
    keyboard_key a, l;
    CHECK(r.find([](const keyboard_key& k) { return k.character == 'a'; }, &a) && r.find([](const keyboard_key& k) { return k.character == 'l'; }, &l));
    const spoint16 pa = r.middle(a), pl = r.middle(l);
    // the second goes down before the first is up, and the first is typed first
    r.points.count = 0;
    r.points.add(pa.x, pa.y, 1);
    (void)r.update();
    r.points.add(pl.x, pl.y, 2);
    (void)r.update();
    CHECK(strcmp(r.box.text(), "a") == 0 && r.right());
    r.points.count = 0;
    r.points.add(pa.x, pa.y, 1);
    (void)r.update();
    CHECK(strcmp(r.box.text(), "al") == 0);
    r.up();
    CHECK(strcmp(r.box.text(), "al") == 0);
    // one that slides types where it's let go of, and nothing if that's off the keyboard
    r.drag(pa.x, pa.y, pl.x, pl.y, 6, 16);
    r.up();
    CHECK(strcmp(r.box.text(), "all") == 0);
    r.drag(pa.x, pa.y, pa.x, 2, 6, 16);
    r.up();
    CHECK(strcmp(r.box.text(), "all") == 0 && r.right());
}
TEST(keyboard_backspace_repeats) {
    keys_rig r;
    CHECK(r.box.text("0123456789") == uix_result::success);
    keyboard_key k;
    CHECK(r.find([](const keyboard_key& i) { return i.key == key_code::backspace; }, &k));
    const spoint16 p = r.middle(k);
    r.at(p.x, p.y);
    CHECK(r.box.text_byte_count() == 9);
    r.wait(450);
    CHECK(r.box.text_byte_count() == 9);
    r.wait(400);
    const size_t left = r.box.text_byte_count();
    CHECK(left >= 3 && left <= 5);
    r.up();
    r.wait(500);
    CHECK(r.box.text_byte_count() == left && r.right());
}
TEST(keyboard_goes_away_while_its_touched) {
    // a handler that hides it, as one for enter would
    keys_rig r;
    r.box.on_event_callback([](const event& e, control_base&, void* s) {
        if (e.type != event_type::key_press || e.key != key_code::enter) return false;
        ((keys_rig*)s)->keys.visible(false);
        return true;
    }, &r);
    CHECK(r.press(key_code::enter) && !r.keys.visible() && r.right());
    r.keys.visible(true);
    CHECK(r.type('a') && strcmp(r.box.text(), "a") == 0 && r.right());
}
TEST(keyboard_by_keys) {
    keys_rig r;
    r.keys.focusable(true);
    r.keys.target(&r.box);
    CHECK(r.keys.focus());
    const auto key = [&](key_code k) {
        (void)r.waiting.press(k);
        (void)r.waiting.release(k);
        (void)r.update();
    };
    key(key_code::enter);
    key(key_code::right);
    key(key_code::enter);
    key(key_code::down);
    key(key_code::enter);
    CHECK(strcmp(r.box.text(), "qws") == 0 || strcmp(r.box.text(), "qwa") == 0);
    CHECK(r.keys.focused() && r.right());
    key(key_code::up);
    key(key_code::up);  // and off the top of it
    CHECK(r.box.focused() && r.right());
}
namespace {
// a layout of an application's own
struct pad_layout final : keyboard_layout {
    uix_result layout(const keyboard_state&, const srect16& b, keyboard_key_callback callback, void* state) const override {
        for (int i = 0; i < 12; ++i) {
            const int w = b.width() / 3, h = b.height() / 4;
            const srect16 at(spoint16(int16_t(b.x1 + i % 3 * w), int16_t(b.y1 + i / 3 * h)), ssize16(int16_t(w - 2), int16_t(h - 2)));
            const uix_result r = callback(i == 9 ? keyboard_key(at, keyboard_action::modifier, modifier_control, "Ctrl") : i == 11 ? keyboard_key(at, key_code::left, keyboard_icon::left, true) : keyboard_key(at, uint32_t(i == 10 ? '0' : '1' + i)), state);
            if (r != uix_result::success) return r;
        }
        return uix_result::success;
    }
};
}  // namespace
TEST(keyboard_other_layouts) {
    keys_rig r;
    static const pad_layout pad;
    r.keys.layout(pad);
    CHECK(r.type('1') && r.type('2') && r.press(key_code::left) && r.type('0') && strcmp(r.box.text(), "102") == 0 && r.right());
    // control's held for the next key
    CHECK(r.act(keyboard_action::modifier) && r.keys.state().modifiers == modifier_control && r.right());
    CHECK(r.type('5') && r.keys.state().modifiers == 0 && strcmp(r.box.text(), "102") == 0);
    CHECK(r.keys.actual_font_size().raw > 0);
}
