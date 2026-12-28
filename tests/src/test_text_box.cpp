// The text box
#include "test_rig.hpp"

namespace {
using box_type = text_box<surface_type>;
struct text_rig : rig {
    key_data waiting = {};
    key_input keys;
    box_type box;
    explicit text_rig(allocator& alloc = gfx::default_allocator()) : keys([](key_data& d, void* s) { d = ((text_rig*)s)->waiting, ((text_rig*)s)->waiting = key_data{}; }, this), box(alloc) {
        disp.add(keys);
        box.font(test_font());
        box.font_size(14);
        box.bounds({5, 5, 104, 64});
        root.controls({&box});
        CHECK(box.focus());
    }
    void tap(key_code k, uint8_t modifiers = 0) {
        (void)waiting.press(k, modifiers);
        (void)waiting.release(k, 0, modifiers);
        (void)update();
    }
    void type(const char* text, uint8_t modifiers = 0) {
        for (const size_t size = strlen(text); *text != 0;) {
            int32_t c;
            text += text_encoding::utf8.next(text, size, &c);
            if (c == '\n') {
                tap(key_code::enter);
                continue;
            }
            (void)waiting.type(uint32_t(c), modifiers);
            (void)waiting.release(key_code::character, uint32_t(c));
            (void)update();
        }
    }
    bool is(const char* text) const { return strcmp(box.text(), text) == 0 && box.text_byte_count() == strlen(text); }
};
}  // namespace

TEST(text_box_types) {
    text_rig r;
    CHECK(r.is("") && r.box.caret() == 0 && r.box.line_count() == 1);
    r.type("Hello");
    CHECK(r.is("Hello") && r.box.caret() == 5 && r.changes == 5 && r.right());
    r.tap(key_code::left);
    r.tap(key_code::left);
    r.type("\xC3\xA9");  // 2 bytes
    CHECK(r.is("Hel\xC3\xA9lo") && r.box.caret() == 5);
    r.tap(key_code::left);
    CHECK(r.box.caret() == 3);
    r.tap(key_code::del);
    CHECK(r.is("Hello") && r.box.caret() == 3);
    r.tap(key_code::backspace);
    CHECK(r.is("Helo") && r.box.caret() == 2);
    r.tap(key_code::home);
    r.tap(key_code::backspace);
    CHECK(r.is("Helo") && r.box.caret() == 0);
    // enter's for the application, on one line, and so are control keys
    const int changes = r.changes;
    r.tap(key_code::enter);
    r.type("x", modifier_control);
    CHECK(r.is("Helo") && r.changes == changes);
    r.type("@", modifier_control | modifier_alt);  // AltGr
    CHECK(r.is("@Helo") && r.right());
}
TEST(text_box_where_its_kept) {
    // an array
    text_rig r;
    char small[8] = "abc";
    r.box.buffer(small);
    CHECK(r.is("abc") && r.box.caret() == 3);
    r.type("defgh");
    CHECK(r.is("abcdefg") && strcmp(small, "abcdefg") == 0 && r.changes == 4);
    CHECK(r.box.text("12345678") == uix_result::out_of_memory && r.is("abcdefg"));
    CHECK(r.box.text("\xE2\x82\xAC\xE2\x82\xAC") == uix_result::success);
    r.type("\xC3\xA9");  // there's 1 byte left
    CHECK(r.is("\xE2\x82\xAC\xE2\x82\xAC"));
    // one that's full to the end, with half of a character there
    char full[5];
    memcpy(full, "ab\xC3\xA9z", 5);
    r.box.buffer(full);
    CHECK(r.is("ab\xC3\xA9"));
    memcpy(full, "abc\xC3\xA9", 5);
    r.box.buffer(full);
    CHECK(r.is("abc"));
    // memory that grows
    counted c;
    {
        text_rig g(c.alloc);
        CHECK(c.now == 0);
        for (int i = 0; i < 30; ++i) g.type("0123456789");
        CHECK(g.box.text_byte_count() == 300 && c.now >= 301 && c.now < 500 && c.count < 12);
        c.fail = true;
        const size_t size = g.box.text_byte_count();
        while (g.changes < 2000) {
            const int was = g.changes;
            g.type("x");
            if (g.changes == was) break;
        }
        CHECK(g.box.text_byte_count() >= size && g.box.text_byte_count() < 500 && g.box.insert("more") == uix_result::out_of_memory);
        c.fail = false;
        // from one to the other
        CHECK(g.box.text("keep") == uix_result::success);
        char mine[16] = "mine";
        g.box.buffer(mine);
        CHECK(c.now == 0 && g.is("mine"));
        CHECK(g.box.buffer(c.alloc) == uix_result::success && g.is("mine"));
        g.type(" is longer than it was");
        CHECK(g.is("mine is longer than it was") && strcmp(mine, "mine") == 0);
        CHECK(g.box.text(g.box.text() + 5) == uix_result::success && g.is("is longer than it was"));  // (some of its own)
    }
    CHECK(c.now == 0);
}
TEST(text_box_lines) {
    text_rig r;
    r.box.multiline(true);
    r.type("one two three four");
    const size_t wrapped = r.box.line_count();
    CHECK(wrapped >= 2 && r.right());
    r.type("\nfive");
    CHECK(r.is("one two three four\nfive") && r.box.line_count() == wrapped + 1);
    // up and down keep to where they were across
    CHECK(r.box.text("aaaaaa\nb\ncccccc") == uix_result::success);
    r.tap(key_code::left);
    CHECK(r.box.caret() == 14);
    r.tap(key_code::up);
    CHECK(r.box.caret() == 8);
    r.tap(key_code::up);
    CHECK(r.box.caret() == 5);
    r.tap(key_code::up);  // (there's nothing else to go to, so it stays)
    CHECK(r.box.caret() == 5 && r.box.focused());
    r.tap(key_code::end);
    CHECK(r.box.caret() == 6);
    r.tap(key_code::home);
    CHECK(r.box.caret() == 0);
    r.tap(key_code::end, modifier_control);
    CHECK(r.box.caret() == 15);
    // the end of a line that's broken in a word
    r.box.text_wrap(text_wrap::character);
    CHECK(r.box.text("abcdefghijklmnopqrstuvwxyz") == uix_result::success && r.box.line_count() > 1);
    r.tap(key_code::home, modifier_control);
    r.tap(key_code::end);
    const size_t end = r.box.caret();
    CHECK(end > 3 && end < 26);
    r.type("!");
    CHECK(r.box.text()[end] == '!');
    // a newline of two characters is one
    CHECK(r.box.text("a\r\nb") == uix_result::success);
    r.box.caret(3);
    r.tap(key_code::backspace);
    CHECK(r.is("ab"));
    CHECK(r.box.text("a\r\nb") == uix_result::success);
    r.box.caret(1);
    r.tap(key_code::del);
    CHECK(r.is("ab") && r.right());
    // on one line they're left out
    r.box.multiline(false);
    CHECK(r.box.insert("1\n2") == uix_result::success && r.is("a12b"));
}
TEST(text_box_scrolls_to_the_caret) {
    text_rig r;
    r.type("a long line that doesn't fit");
    CHECK(r.box.scroll_x() > 0 && r.right());
    CHECK(r.box.scroll_dimensions().width - r.box.scroll_x() <= 1);  // (parts of a pixel)
    r.tap(key_code::home);
    CHECK(r.box.scroll_x() == 0 && r.right());
    r.tap(key_code::end);
    CHECK(r.box.scroll_x() > 0);
    CHECK(r.box.text("") == uix_result::success);
    CHECK(r.box.scroll_x() == 0);
    r.box.multiline(true);
    for (int i = 0; i < 12; ++i) r.type("line\n");
    CHECK(r.box.line_count() == 13 && r.box.scroll_x() == 0 && r.box.scroll_y() == r.box.scroll_dimensions().height && r.right());
    r.tap(key_code::home, modifier_control);
    CHECK(r.box.scroll_y() == 0 && r.right());
    r.tap(key_code::page_down);
    CHECK(r.box.caret() > 0);
    // by finger, which leaves the caret where it was
    const size_t caret = r.box.caret();
    r.drag(50, 50, 50, 15, 5, 16);
    r.up();
    r.wait(1500);
    CHECK(r.box.scroll_y() > 0 && r.box.caret() == caret && r.right());
    // it's still shown when there's less room
    r.box.caret(1000);
    r.box.bounds({5, 5, 104, 34});
    CHECK(r.box.scroll_y() == r.box.scroll_dimensions().height && r.right());
}
TEST(text_box_touch) {
    text_rig r;
    r.disp.focus(nullptr);
    r.box.multiline(true);
    CHECK(r.box.text("abcdef\nghijkl") == uix_result::success);
    const int high = r.box.line_height(), x = 5 + 8, y = 5 + 6;
    r.at(x + 1, y + high / 2);
    r.up();
    CHECK(r.box.focused() && r.box.caret() == 0);
    r.at(x + 1, y + high + high / 2);
    r.up();
    CHECK(r.box.caret() == 7);
    r.at(100, y + high + high / 2);
    r.up();
    CHECK(r.box.caret() == 13);
    r.at(100, 62);  // under it all
    r.up();
    CHECK(r.box.caret() == 13);
    r.at(100, y + 2);
    r.up();
    CHECK(r.box.caret() == 6 && r.right());
}
TEST(text_box_selects) {
    text_rig r;
    r.type("one two three");
    r.tap(key_code::left, modifier_shift | modifier_control);
    CHECK(r.box.selection_start() == 8 && r.box.selection_end() == 13 && r.right());
    r.type("3");
    CHECK(r.is("one two 3") && r.box.selection_start() == r.box.selection_end() && r.right());
    r.type("a", modifier_control);
    CHECK(r.box.selection_start() == 0 && r.box.selection_end() == 9);
    r.tap(key_code::left);  // to the start of it
    CHECK(r.box.caret() == 0 && r.box.selection_end() == 0);
    r.box.select(4, 7);
    r.tap(key_code::backspace);
    CHECK(r.is("one  3") && r.box.caret() == 4);
    r.box.multiline(true);
    CHECK(r.box.text("one\ntwo\nthree") == uix_result::success);
    r.box.select(1, 9);
    CHECK(r.right());
    r.tap(key_code::del);
    CHECK(r.is("ohree") && r.right());
}
TEST(text_box_limits) {
    text_rig r;
    r.box.accepted("0123456789.\xE2\x82\xAC");
    r.type("a1b2.\xE2\x82\xACx");
    CHECK(r.is("12.\xE2\x82\xAC") && r.changes == 4);
    r.box.accepted(nullptr);
    r.box.max_length(5);
    r.type("xyz");
    CHECK(r.is("12.\xE2\x82\xACx"));
    r.box.select(0, 2);
    CHECK(r.box.insert("abcdef") == uix_result::success && r.is("ab.\xE2\x82\xACx"));  // (there's room for the two that go)
    r.box.read_only(true);
    r.type("q");
    r.tap(key_code::backspace);
    CHECK(r.is("ab.\xE2\x82\xACx"));
    r.box.read_only(false);
    // positions in the middle of a character
    r.box.caret(4);
    CHECK(r.box.caret() == 3);
    r.box.caret(6);
    CHECK(r.box.caret() == 6);
}
TEST(text_box_hides_a_password) {
    text_rig r, plain;
    CHECK(r.box.text("s\xC3\xA9" "cret") == uix_result::success);
    r.box.password('*');
    CHECK(plain.box.text("******") == uix_result::success);
    r.disp.focus(nullptr);
    plain.disp.focus(nullptr);
    (void)r.update();
    (void)plain.update();
    CHECK(memcmp(r.glass, plain.glass, sizeof(r.glass)) == 0 && r.is("s\xC3\xA9" "cret"));
    CHECK(r.box.focus());
    r.tap(key_code::left, modifier_control);  // it doesn't say where the words are
    CHECK(r.box.caret() == 0);
}
TEST(text_box_encodings) {
    text_rig r;
    r.box.encoding(text_encoding::cp437);
    r.type("\xC3\xA9");
    CHECK(r.box.text_byte_count() == 1 && uint8_t(r.box.text()[0]) == 0x82);
    r.type("\xE2\x82\xAC");  // there isn't one
    CHECK(r.box.text_byte_count() == 1);
    text_rig w;
    w.box.encoding(text_encoding::utf16le);
    w.type("a\xF0\x9F\x98\x80z");
    CHECK(w.box.text_byte_count() == 8 && w.box.text()[8] == 0 && w.box.text()[9] == 0);
    w.tap(key_code::left);
    w.tap(key_code::left);
    CHECK(w.box.caret() == 2);
    w.tap(key_code::del);
    CHECK(w.box.text_byte_count() == 4 && w.box.text()[2] == 'z');
}
TEST(text_box_caret_blinks) {
    text_rig r;
    (void)r.update();
    uint16_t on[W * H];
    memcpy(on, r.glass, sizeof(on));
    CHECK(r.disp.state() == update_state::busy);
    r.wait(560);
    CHECK(memcmp(on, r.glass, sizeof(on)) != 0);
    CHECK(r.right());
    r.wait(530);
    CHECK(memcmp(on, r.glass, sizeof(on)) == 0);
    // it stops when there's none to see
    r.box.visible(false);
    r.wait(1200);
    CHECK(r.disp.state() == update_state::idle);
    r.box.visible(true);
    CHECK(r.box.focus());
    r.wait(100);
    CHECK(r.disp.state() == update_state::busy);
    r.disp.focus(nullptr);
    r.wait(1200);
    CHECK(r.disp.state() == update_state::idle && r.right());
}
TEST(text_box_leaves_the_focus_to_move) {
    text_rig r;
    button<surface_type> b;
    b.bounds({5, 70, 104, 88});
    r.root.controls().push_back(b);
    r.type("ab");
    r.tap(key_code::down);
    CHECK(b.focused());
    CHECK(r.box.focus());
    r.tap(key_code::tab);
    CHECK(b.focused());
}
// whatever's done to it, what's drawn is what would be if all of it was
TEST(text_box_draws_what_changed) {
    static const char* const pieces[] = {"a", "W", " ", "word ", "\n", "a-b", "\t", "long-ish ", "\xC3\xA9", "."};
    static const key_code moves[] = {key_code::left, key_code::right, key_code::up, key_code::down, key_code::home, key_code::end, key_code::backspace, key_code::backspace, key_code::del, key_code::page_up, key_code::page_down};
    static gfx::text_layout_cache measured(64);
    uint32_t seed = 7;
    const auto next = [&](uint32_t n) { return (seed = seed * 1103515245u + 12345u) / 65536u % n; };
    for (int kind = 0; kind < 12; ++kind) {
        text_rig r;
        r.box.multiline(kind % 2 != 0);
        r.box.text_wrap(text_wrap(kind / 2 % 3));
        if (kind >= 6) r.box.text_justify(kind >= 9 ? text_justify::bottom_right : text_justify::center);
        if (kind % 3 == 0) r.box.layout_cache(&measured);
        char* model = new char[4096]();
        bool ok = true;
        for (int i = 0; i < 220 && ok; ++i) {
            const uint32_t what = next(10);
            if (what < 6) {
                const char* const p = pieces[next(10)];
                if (*p == '\n' && kind % 2 == 0) continue;
                const size_t a = r.box.selection_start(), b = r.box.selection_end(), n = strlen(p), size = strlen(model);
                memmove(model + a + n, model + b, size - b + 1);
                memcpy(model + a, p, n);
                r.type(p);
                ok = r.is(model) && r.box.caret() == a + n;
            } else {
                const key_code k = moves[next(11)];
                r.tap(k, uint8_t(next(5) == 0 ? modifier_shift : 0));
                CHECK(r.box.focus());
                strcpy(model, r.box.text());
            }
            ok = ok && r.right();
        }
        CHECK(ok);
        delete[] model;
    }
}
