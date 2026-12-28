// The console
#include "test_rig.hpp"

namespace {
template <size_t Depth = 24>
struct term_rig : rig {
    using console_type = console<surface_type, Depth>;
    key_data waiting = {};
    key_input keys;
    console_type term;
    char sent[256] = {};
    size_t sent_size = 0;
    explicit term_rig(uint16_t columns = 10, uint16_t rows = 5, allocator& alloc = gfx::default_allocator())
        : keys([](key_data& d, void* s) { d = ((term_rig*)s)->waiting, ((term_rig*)s)->waiting = key_data{}; }, this), term(alloc) {
        disp.add(keys);
        term.font(test_font());
        term.font_size(0);
        term.grid(columns, rows);
        term.bounds({0, 0, W - 1, H - 1});
        root.controls({&term});
    }
    void listen() {
        term.on_input_callback([](const uint8_t* data, size_t size, void* s) {
            term_rig& r = *(term_rig*)s;
            for (size_t i = 0; i < size && r.sent_size < 255; ++i) r.sent[r.sent_size++] = char(data[i]);
            r.sent[r.sent_size] = 0;
        }, this);
    }
    bool sends(const char* text) {
        const bool ok = sent_size == strlen(text) && memcmp(sent, text, sent_size) == 0;
        sent_size = 0;
        sent[0] = 0;
        return ok;
    }
    void write(const char* text) { CHECK(term.write(text) == uix_result::success); }
    // a row's text, without the spaces after it. What isn't ASCII is a ?
    bool row(int y, const char* text) const {
        char all[256];
        int n = 0, end = 0;
        for (int x = 0; x < int(term.grid().width); ++x) {
            const uint32_t c = term.cell(x, y).character;
            all[n++] = c < 128 ? char(c) : '?';
            if (c != ' ') end = n;
        }
        all[end] = 0;
        if (strcmp(all, text) != 0) printf("    row %d is \"%s\" and not \"%s\"\n", y, all, text);
        return strcmp(all, text) == 0;
    }
    bool at(int x, int y) const { return term.cursor() == point16(uint16_t(x), uint16_t(y)); }
    void tap(key_code k, uint8_t modifiers = 0) {
        (void)waiting.press(k, modifiers);
        (void)waiting.release(k, 0, modifiers);
        (void)update();
    }
    void type(uint32_t c, uint8_t modifiers = 0) {
        (void)waiting.type(c, modifiers);
        (void)waiting.release(key_code::character, c, modifiers);
        (void)update();
    }
};
uix_pixel rgb(uint32_t v) { return uix_pixel(uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v), 255); }
}  // namespace

TEST(console_size) {
    // as many as fit
    rig r;
    console<surface_type> c;
    CHECK(c.write("x") == uix_result::invalid_state && c.grid() == size16(0, 0));
    c.font(test_font());
    c.font_size(15);
    c.bounds({0, 0, W - 1, H - 1});
    const size16 cell = c.cell_dimensions(), grid = c.grid();
    CHECK(grid.width == W / cell.width && grid.height == H / cell.height && grid.width > 5);
    c.bounds({5, 5, W + 4, H + 4});
    CHECK(c.grid() == grid);
    // the same number whatever the size, in the biggest font that they fit in
    c.font_size(0);
    for (int w = 40; w < 400; w += 33)
        for (int h = 30; h < 300; h += 41) {
            c.grid(20, 6);
            c.bounds({0, 0, int16_t(w - 1), int16_t(h - 1)});
            const size16 d = c.cell_dimensions();
            CHECK(c.grid() == size16(20, 6));
            const bool smallest = c.actual_font_size() == gfx::fixed24_8(1);
            CHECK(smallest || (d.width * 20 <= w && d.height * 6 <= h));
            const gfx::fixed24_8 size = c.actual_font_size();
            c.font_size(size + gfx::fixed24_8(1));
            const size16 more = c.cell_dimensions();
            CHECK(more.width * 20 > w || more.height * 6 > h);
            c.font_size(0);
        }
    // more than fit scrolls
    c.bounds({0, 0, W - 1, H - 1});
    c.font_size(15);
    c.grid(132, 50);
    CHECK(c.grid() == size16(132, 50) && c.scroll_dimensions().width == 132 * cell.width - W && c.scroll_dimensions().height == 50 * cell.height - H);
}
TEST(console_wraps) {
    term_rig<> r;
    r.write("0123456789");
    CHECK(r.at(9, 0) && r.row(0, "0123456789") && r.row(1, ""));
    r.write("a");  // (only once there's more)
    CHECK(r.at(1, 1) && r.row(1, "a") && r.right());
    r.write("\r\n\x1b[?7l0123456789ab");
    CHECK(r.row(2, "012345678b") && r.row(3, "") && r.at(9, 2));
    // at any number of columns
    for (uint16_t columns = 1; columns < 40; columns += 7) {
        r.term.reset();
        r.term.grid(columns, 5);
        r.write("abcdefghijklmnopqrstuvwxyz0123456789");
        CHECK(r.term.cell(0, 4).character != 0 && r.term.grid().width == columns);
        if (columns == 15) CHECK(r.row(0, "abcdefghijklmno") && r.row(1, "pqrstuvwxyz0123") && r.row(2, "456789"));
    }
    // ANSI.SYS goes on at once
    term_rig<> dos;
    dos.term.dialect(console_dialect::ansi_sys);
    dos.write("0123456789");
    CHECK(dos.at(0, 1));
    dos.write("\x1b[3Cx");
    CHECK(dos.row(1, "   x"));
    dos.write("\x1b[2J");
    CHECK(dos.at(0, 0) && dos.row(0, ""));
    dos.write("art\x1aSAUCE00");
    CHECK(dos.row(0, "art"));
    dos.write("more");
    CHECK(dos.row(0, "art"));
    dos.term.reset();
    dos.write("more");
    CHECK(dos.row(0, "more"));
}
TEST(console_moves_and_erases) {
    term_rig<> r;
    r.write("aaaaaaaaaa\r\nbbbbbbbbbb\r\ncccccccccc\r\ndddddddddd\r\neeeeeeeeee");
    r.write("\x1b[2;3H*\x1b[A^\x1b[2B\x1b[4D<\x1b[C>");
    CHECK(r.row(1, "bb*bbbbbbb") && r.row(0, "aaa^aaaaaa") && r.row(2, "<c>ccccccc"));
    r.write("\x1b[4;5H\x1b[K\x1b[3;5H\x1b[1K");
    CHECK(r.row(3, "dddd") && r.row(2, "     ccccc") && r.right());
    r.write("\x1b[2;5H\x1b[2P\x1b[4;1H\x1b[2@");
    CHECK(r.row(1, "bb*bbbbb") && r.row(3, "  dddd"));
    r.write("\x1b[1;2H\x1b[3X");
    CHECK(r.row(0, "a   aaaaaa") && r.at(1, 0));
    r.write("\x1b[2;1H\x1b[L");
    CHECK(r.row(1, "") && r.row(2, "bb*bbbbb") && r.row(4, "  dddd") && r.right());
    r.write("\x1b[2M");
    CHECK(r.row(1, "     ccccc") && r.row(2, "  dddd") && r.row(3, "") && r.right());
    r.write("\x1b[2;8H\x1b[J");
    CHECK(r.row(0, "a   aaaaaa") && r.row(1, "     cc") && r.row(2, ""));
    r.write("\x1b[H\x1b[2J");
    CHECK(r.row(0, "") && r.right());
    // tabs, going back, and doing it again
    r.write("a\tb\rc\x1b[4bd\be");
    CHECK(r.row(0, "ccccce  b"));
    r.write("\x1b[3g\r\x1b[4C\x1bH\r\t|");
    CHECK(r.row(0, "cccc|e  b"));
    r.write("\x1b[2;4H\x1b" "7\x1b[5;1Hz\x1b" "8y\x1b[3;1H\x1b[4hab\x1b[4l");
    CHECK(r.row(1, "   y") && r.row(4, "z") && r.row(2, "ab"));
    r.write("\x1b#8");
    CHECK(r.row(4, "EEEEEEEEEE") && r.at(0, 0) && r.right());
}
TEST(console_scroll_regions) {
    term_rig<> r;
    r.write("1\r\n2\r\n3\r\n4\r\n5");
    r.write("\x1b[2;4r");
    CHECK(r.at(0, 0));
    r.write("\x1b[4;1H\n");
    CHECK(r.row(0, "1") && r.row(1, "3") && r.row(2, "4") && r.row(3, "") && r.row(4, "5") && r.term.history_size() == 0 && r.right());
    r.write("\x1b[2;1H\x1bM");
    CHECK(r.row(1, "") && r.row(2, "3") && r.row(3, "4") && r.row(4, "5"));
    r.write("\x1b[?6h\x1b[1;1Ho\x1b[9;1H9");
    CHECK(r.row(1, "o") && r.row(3, "9"));
    r.write("\x1b[?6l\x1b[r\x1b[S");
    CHECK(r.row(0, "o") && r.row(3, "5") && r.row(4, "") && r.right());
    r.write("\x1b[2T");
    CHECK(r.row(0, "") && r.row(2, "o") && r.right());
}
TEST(console_codes_can_be_cut_anywhere) {
    static const char text[] = "\x1b[1;31mr\x1b[0m\xE2\x94\x80\xF0\x9F\xAC\x80 \x1b]4;1;rgb:12/34/56\x1b\\\x1b[38;2;1;2;3mz\x1b]0;title\x07\x1bPjunk\x1b\\q\xC3(";
    term_rig<> whole;
    whole.write(text);
    CHECK(whole.term.cell(1, 0).character == 0x2500 && whole.term.cell(2, 0).character == 0x1FB00 && whole.term.cell(4, 0).character == 'z' && whole.term.cell(5, 0).character == 'q');
    CHECK(whole.term.cell(6, 0).character == 0xFFFD && whole.term.cell(7, 0).character == '(');  // (it wasn't all of a character)
    CHECK(whole.term.cell(4, 0).foreground == rgb(0x010203) && whole.term.color(1) == gfx::rgb_pixel<24>(0x12, 0x34, 0x56));
    for (size_t cut = 1; cut < sizeof(text) - 1; ++cut) {
        term_rig<> r;
        CHECK(r.term.write(text, cut) == uix_result::success && r.term.write(text + cut, sizeof(text) - 1 - cut) == uix_result::success);
        bool same = r.term.cursor() == whole.term.cursor();
        for (int x = 0; x < 10; ++x) same = same && r.term.cell(x, 0).character == whole.term.cell(x, 0).character && r.term.cell(x, 0).foreground == whole.term.cell(x, 0).foreground;
        CHECK(same);
    }
}
TEST(console_colors) {
    term_rig<> r;
    CHECK(r.term.cell(0, 0).background == rgb(0) && r.term.cell(0, 0).foreground == rgb(0xAAAAAA));
    r.write("\x1b[31ma\x1b[1mb\x1b[0;33;44mc\x1b[7md\x1b[27;95;106me\x1b[39;49mf\x1b[2mg");
    const auto fore = [&](int x) { return r.term.cell(x, 0).foreground; };
    const auto back = [&](int x) { return r.term.cell(x, 0).background; };
    CHECK(fore(0) == rgb(0xAA0000) && fore(1) == rgb(0xFF5555) && fore(2) == rgb(0xAA5500) && back(2) == rgb(0x0000AA));
    CHECK(fore(3) == rgb(0x0000AA) && back(3) == rgb(0xAA5500) && fore(4) == rgb(0xFF55FF) && back(4) == rgb(0x55FFFF));
    CHECK(fore(5) == rgb(0xAAAAAA) && back(5) == rgb(0) && fore(6) == rgb(0x555555));
    // 256 of them, and all of them, three ways
    r.write("\x1b[2J\x1b[H\x1b[0;38;5;196ma\x1b[48;5;244mb\x1b[38;2;10;200;33mc\x1b[38:2::9:8:7md\x1b[38:2:6:5:4me\x1b[1;1;2;3tf\x1b[0;11;12;13tg\x1b[38;5;1;4mh");
    CHECK(fore(0) == rgb(0xFF0000) && back(1) == rgb(0x808080) && fore(2) == rgb(0x0AC821) && fore(3) == rgb(0x090807) && fore(4) == rgb(0x060504));
    CHECK(fore(5) == rgb(0x010203) && back(6) == rgb(0x0B0C0D) && fore(7) == rgb(0xAA0000) && r.term.cell(7, 0).attributes == console_underline && r.right());
    // what's erased is in the color that's behind
    r.write("\x1b[0;42m\x1b[2J");
    CHECK(back(9) == rgb(0x00AA00) && r.right());
    // iCE colors
    r.write("\x1b[0m\x1b[H\x1b[5;41mx");
    CHECK(back(0) == rgb(0xAA0000));
    r.write("\x1b[?33h");
    CHECK(back(0) == rgb(0xFF5555) && r.term.ice_colors() && r.right());
    // the palette changes what's there already
    r.write("\x1b[?33l\x1b[H\x1b[0;31mx");
    r.term.color(1, gfx::rgb_pixel<24>(1, 2, 3));
    CHECK(fore(0) == rgb(0x010203));
    r.write("\x1b]104;1\x07\x1b]P2abcdef\x1b[32m\x1b[Hy");
    CHECK(fore(0) == rgb(0xABCDEF) && r.term.color(1) == gfx::rgb_pixel<24>(0xAA, 0, 0) && r.right());
    r.write("\x1b]11;#102030\x07\x1b[0m\x1b[2J");
    CHECK(back(5) == rgb(0x102030) && r.right());
}
namespace {
template <size_t Depth>
void shows(uint32_t fore, uint32_t back) {
    counted c;
    {
        term_rig<Depth> r(80, 25, c.alloc);
        CHECK_EQ(size_t(c.now), size_t(80 * 25 * (4 + (Depth == 4 ? 1 : Depth / 4))));
        r.write("\x1b[38;2;200;100;51;48;5;208mx\x1b[0;91my");
        CHECK_EQ(r.term.cell(0, 0).foreground.logical_value(), rgb(fore).logical_value());
        CHECK_EQ(r.term.cell(0, 0).background.logical_value(), rgb(back).logical_value());
        CHECK(r.term.cell(1, 0).foreground == rgb(0xFF5555) && r.right());
        c.fail = true;
        r.term.grid(100, 25);
        CHECK(r.term.grid() == size16(80, 25) && r.term.cell(1, 0).character == 'y');
    }
    CHECK(c.now == 0);
}
}  // namespace
TEST(console_bit_depths) {
    shows<4>(0xAA5500, 0xAA5500);
    shows<8>(0xD75F5F, 0xFF8700);
    shows<16>(0xCE6531, 0xFF8700);
    shows<24>(0xC86433, 0xFF8700);
    STATIC_CHECK(console<surface_type, 4>::palette_type::size == 16 && console<surface_type, 4>::palette_type::writable && console<surface_type>::palette_type::size == 256);
}
TEST(console_history) {
    term_rig<> r;
    r.term.history(3);
    r.write("1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7");
    CHECK(r.term.history_size() == 2 && r.row(-2, "1") && r.row(-1, "2") && r.row(0, "3") && r.row(4, "7"));
    CHECK(r.term.scroll_y() == r.term.scroll_dimensions().height && r.term.scroll_y() == 2 * r.term.cell_dimensions().height && r.right());
    r.write("\r\n8\r\n9\r\n10");
    CHECK(r.term.history_size() == 3 && r.row(-3, "3") && r.row(4, "10") && r.right());
    // scrolled back, it stays at what's being read
    r.term.scroll_to(0, r.term.cell_dimensions().height, false);
    CHECK(r.right());
    r.write("\r\n11");
    CHECK(r.term.scroll_y() == 0 && r.row(-3, "4") && r.right());
    r.term.scroll_to(0, 10000, false);
    r.write("\r\n12");
    CHECK(r.term.scroll_y() == r.term.scroll_dimensions().height && r.right());
    // with a finger
    r.at(60, 20);
    r.drag(60, 20, 60, 70, 6, 16);
    r.up();
    r.wait(1200);
    CHECK(r.term.scroll_y() < r.term.scroll_dimensions().height && r.right());
    // a different size keeps it
    r.term.grid(6, 3);
    CHECK(r.row(2, "12") && r.row(-3, "7") && r.term.history_size() == 3 && r.at(2, 2) && r.right());
    r.term.grid(12, 6);
    CHECK(r.row(2, "12") && r.row(0, "10") && r.row(5, "") && r.right());
    r.write("\x1b[3J");
    CHECK(r.term.history_size() == 0 && r.row(0, "10") && r.right());
}
TEST(console_characters) {
    term_rig<> r;
    // a VT100's lines, and the other set
    r.write("\x1b(0lqk\x1b(Bq\x1b)0\x0ex\x0f" "x");
    CHECK(r.term.cell(0, 0).character == 0x250C && r.term.cell(1, 0).character == 0x2500 && r.term.cell(2, 0).character == 0x2510 && r.term.cell(3, 0).character == 'q');
    CHECK(r.term.cell(4, 0).character == 0x2502 && r.term.cell(5, 0).character == 'x' && r.right());
    // DOS's, with symbols for control codes, from the encoder
    term_rig<> dos;
    dos.term.encoding(text_encoding::cp437);
    dos.term.dialect(console_dialect::ansi_sys);
    dos.write("\x01\x03\x0e\x7f\xdb\xb0\xc9\xff!");
    static const uint32_t want[] = {0x263A, 0x2665, 0x266B, 0x2302, 0x2588, 0x2591, 0x2554, ' ', '!'};
    for (int i = 0; i < 9; ++i) CHECK_EQ(dos.term.cell(i, 0).character, want[i]);
    CHECK(dos.right());
    // all of them, and that nothing's lost
    for (int c = 1; c < 32; ++c) {
        if (c == 7 || c == 8 || c == 9 || c == 10 || c == 13 || c == 26 || c == 27) continue;
        const char text[] = {'\x1b', '[', 'H', char(c), 0};
        dos.write(text);
        uint8_t b = 0;
        size_t n = 1;
        CHECK(text_encoding::cp437.from_utf32(int32_t(dos.term.cell(0, 0).character), &b, &n) == gfx::text_result::success && b == c && dos.at(1, 0));
    }
    // and others don't
    r.write("\x1b[2J\x1b[H\x01\x0c" "a");
    CHECK(r.at(1, 1));
    // two bytes to a character, codes and all
    term_rig<> wide;
    wide.term.encoding(text_encoding::utf16le);
    CHECK(wide.term.write("\x1b\0[\0" "3\0" "1\0m\0h\0i\0", 14) == uix_result::success && wide.row(0, "hi") && wide.term.cell(0, 0).foreground == rgb(0xAA0000));
}
TEST(console_sends_keys) {
    term_rig<> r;
    CHECK(!r.term.focus());
    r.listen();
    CHECK(r.term.focus() && r.right());
    r.type('a');
    r.type(0xE9);
    CHECK(r.sends("a\xC3\xA9") && r.row(0, ""));
    r.tap(key_code::enter);
    r.tap(key_code::backspace);
    r.tap(key_code::escape);
    r.tap(key_code::tab);
    r.tap(key_code::tab, modifier_shift);
    CHECK(r.sends("\r\x7f\x1b\t\x1b[Z") && r.term.focused());
    r.tap(key_code::up);
    r.tap(key_code::left, modifier_control);
    r.tap(key_code::del);
    r.tap(key_code::f1);
    r.tap(key_code(int(key_code::f1) + 4));
    CHECK(r.sends("\x1b[A\x1b[1;5D\x1b[3~\x1bOP\x1b[15~"));
    r.write("\x1b[?1h");
    r.tap(key_code::up);
    r.tap(key_code::home);
    CHECK(r.sends("\x1bOA\x1bOH"));
    r.type('c', modifier_control);
    r.type('x', modifier_alt);
    CHECK(r.sends("\x03\x1bx"));
    // what it's asked
    r.write("\x1b[3;4H\x1b[6n\x1b[5n\x1b[c");
    CHECK(r.sends("\x1b[3;4R\x1b[0n\x1b[?6c"));
    r.term.local_echo(true);
    r.write("\x1b[2J\x1b[H");
    r.type('h');
    r.type('i');
    r.tap(key_code::backspace);
    r.tap(key_code::enter);
    CHECK(r.row(0, "h") && r.at(0, 1) && r.right());
    // a keyboard on the display does too
    r.sends("");
    static keyboard<surface_type> screen_keys;
    screen_keys.bounds({0, 40, W - 1, H - 1});
    r.root.controls().push_back(screen_keys);
    r.rig::at(8, 46);
    r.up();
    CHECK(r.sends("q"));
    r.root.controls().remove(screen_keys);
}
TEST(console_cursor) {
    term_rig<> r;
    r.write("\x1b[?25l");
    (void)r.update();
    CHECK(r.lit() == 0);
    r.write("\x1b[?25h");
    (void)r.update();
    const int block = r.lit();
    const size16 cell = r.term.cell_dimensions();
    CHECK_EQ(block, cell.width * cell.height);
    r.write("\x1b[4 q");
    (void)r.update();
    CHECK(r.term.cursor_style() == console_cursor::underline && r.lit() > 0 && r.lit() < block / 4 && r.right());
    r.write("\x1b[1 q");
    r.listen();
    (void)r.update();
    CHECK(r.lit() < block);  // an outline
    CHECK(r.term.focus());
    (void)r.update();
    CHECK_EQ(r.lit(), block);
    r.wait(570);
    CHECK(r.lit() == 0);
    r.disp.focus(nullptr);
    r.wait(1300);
    CHECK(r.disp.state() == update_state::idle);
    // text that blinks
    r.write("\x1b[?25l\x1b[5mX");
    (void)r.update();
    const int on = r.lit();
    r.wait(570);
    CHECK(on > 0 && r.lit() == 0);
    r.write("\x1b[2J");
    r.wait(1300);
    CHECK(r.disp.state() == update_state::idle && r.right());
}
TEST(console_shapes_meet) {
    using namespace helpers;
    // lines go to the edges that they should, at every size, and are where the next cell's are
    struct grid final {
        bool on[40][40];
        int w, h;
        static void add(int x1, int y1, int x2, int y2, uint8_t, void* s) {
            grid& g = *(grid*)s;
            CHECK(x1 >= 0 && y1 >= 0 && x2 < g.w && y2 < g.h);
            for (int y = y1; y <= y2; ++y)
                for (int x = x1; x <= x2; ++x) g.on[y][x] = true;
        }
        void draw(uint32_t c) {
            memset(on, 0, sizeof(on));
            CHECK(console_shape(c, w, h, &grid::add, this));
        }
        uint64_t edge(int side) const {
            uint64_t r = 0;
            for (int i = 0; i < (side % 2 ? h : w); ++i) r |= uint64_t(side == 0 ? on[0][i] : side == 1 ? on[i][w - 1] : side == 2 ? on[h - 1][i] : on[i][0]) << i;
            return r;
        }
        // all of it's one piece, but for what's double
        int pieces() const {
            bool seen[40][40] = {};
            int n = 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    if (!on[y][x] || seen[y][x]) continue;
                    ++n;
                    int stack[1600], top = 0;
                    stack[top++] = y * 40 + x;
                    seen[y][x] = true;
                    while (top != 0) {
                        const int p = stack[--top], py = p / 40, px = p % 40;
                        for (int k = 0; k < 4; ++k) {
                            const int qx = px + (k == 0) - (k == 1), qy = py + (k == 2) - (k == 3);
                            if (qx < 0 || qy < 0 || qx >= w || qy >= h || !on[qy][qx] || seen[qy][qx]) continue;
                            seen[qy][qx] = true;
                            stack[top++] = qy * 40 + qx;
                        }
                    }
                }
            return n;
        }
    };
    static grid g;
    static const struct {
        uint32_t c;
        uint32_t like[4];  // the straight line that each arm is like, or 0
        int pieces;
    } shapes[] = {{0x2500, {0, 0x2500, 0, 0x2500}, 1}, {0x250C, {0, 0x2500, 0x2502, 0}, 1}, {0x253C, {0x2502, 0x2500, 0x2502, 0x2500}, 1}, {0x2554, {0, 0x2550, 0x2551, 0}, 2}, {0x255D, {0x2551, 0, 0, 0x2550}, 2},
                  {0x2557, {0, 0, 0x2551, 0x2550}, 2}, {0x255A, {0x2551, 0x2550, 0, 0}, 2}, {0x256C, {0x2551, 0x2550, 0x2551, 0x2550}, 4}, {0x2560, {0x2551, 0x2550, 0x2551, 0}, 3}, {0x2566, {0, 0x2550, 0x2551, 0x2550}, 3},
                  {0x2563, {0x2551, 0, 0x2551, 0x2550}, 3}, {0x2569, {0x2551, 0x2550, 0, 0x2550}, 3}, {0x255F, {0x2551, 0x2500, 0x2551, 0}, 2}, {0x2564, {0, 0x2550, 0x2502, 0x2550}, 2}, {0x256B, {0x2551, 0x2500, 0x2551, 0x2500}, 1},
                  {0x256A, {0x2502, 0x2550, 0x2502, 0x2550}, 1}, {0x2552, {0, 0x2550, 0x2502, 0}, 1}, {0x2553, {0, 0x2500, 0x2551, 0}, 1}, {0x2556, {0, 0, 0x2551, 0x2500}, 1}, {0x255B, {0x2502, 0, 0, 0x2550}, 1},
                  {0x254B, {0x2503, 0x2501, 0x2503, 0x2501}, 1}, {0x250F, {0, 0x2501, 0x2503, 0}, 1}, {0x2542, {0x2503, 0x2500, 0x2503, 0x2500}, 1}};
    for (g.w = 5; g.w < 24; ++g.w)
        for (g.h = g.w; g.h < g.w * 2 + 4 && g.h < 40; ++g.h)
            for (const auto& s : shapes) {
                uint64_t want[4];
                for (int i = 0; i < 4; ++i) {
                    want[i] = 0;
                    if (s.like[i] == 0) continue;
                    g.draw(s.like[i]);
                    want[i] = g.edge(i);
                    CHECK(want[i] != 0 && want[i] == g.edge(i ^ 2));
                }
                g.draw(s.c);
                for (int i = 0; i < 4; ++i)
                    if (s.like[i] != 0) CHECK_EQ(g.edge(i), want[i]);
                if (g.pieces() != s.pieces) {
                    printf("    U+%04X is %d pieces at %d by %d\n", unsigned(s.c), g.pieces(), g.w, g.h);
                    CHECK(false);
                }
            }
    // blocks fill all of it between them
    static const uint32_t pairs[][2] = {{0x2580, 0x2584}, {0x258C, 0x2590}, {0x2599, 0x259D}, {0x2596, 0x259C}, {0x259A, 0x259E}, {0x1FB00, 0x1FB3B}};
    for (g.w = 4; g.w < 20; ++g.w)
        for (g.h = 6; g.h < 33; ++g.h)
            for (const auto& p : pairs) {
                static bool first[40][40];
                g.draw(p[0]);
                memcpy(first, g.on, sizeof(first));
                g.draw(p[1]);
                bool ok = true;
                for (int y = 0; y < g.h; ++y)
                    for (int x = 0; x < g.w; ++x) ok = ok && first[y][x] != g.on[y][x];
                CHECK(ok);
            }
}
namespace {
template <size_t Depth>
void mash(uint32_t seed, int kind) {
    const auto next = [&](uint32_t n) { return (seed = seed * 1103515245u + 12345u) / 65536u % n; };
    term_rig<Depth> r(uint16_t(4 + next(20)), uint16_t(2 + next(9)));
    if (kind & 1) r.term.history(next(12));
    if (kind & 2) r.term.font_size(12);  // (then it scrolls)
    if (kind & 4) r.term.encoding(text_encoding::cp437), r.term.dialect(console_dialect::ansi_sys);
    if (kind & 8) r.listen(), (void)r.term.focus();
    static const char ends[] = "@ABCDEFGHIJKLMPSTXZ`abcdfghlmnrstu";
    static const char* const others[] = {"\x1b" "7", "\x1b" "8", "\x1b" "D", "\x1b" "M", "\x1b" "E", "\x1b(0", "\x1b(B", "\x1b[?7l", "\x1b[?7h", "\x1b[?5h", "\x1b[?5l", "\x1b[?6h", "\x1b[?6l", "\x1b[?25l", "\x1b[?25h", "\x1b[?1049h", "\x1b[?1049l", "\x1b[0 q", "\x1b[4 q", "\x1b[6 q", "\x1b[!p", "\x1b#8", "\x1b]4;3;#123456\x07", "\x1b[5m", "\x1b[?33h", "\x1b[?33l"};
    static const char* const text[] = {"word ", "\r\n", "\n", "\t", "\b", "\xE2\x95\xAC", "\xE2\x96\x92", "W", "jg_y", "\xF0\x9F\xAC\x95", "\xC3\xA9", "\xE2\x94\x81", "abcdefghij"};
    bool ok = true;
    for (int i = 0; i < 150 && ok; ++i) {
        char all[400];
        size_t n = 0;
        for (uint32_t k = 1 + next(5); k != 0; --k) {
            const uint32_t what = next(10);
            if (what < 5) {
                n += size_t(snprintf(all + n, sizeof(all) - n, "%s", text[next(13)]));
            } else if (what < 9) {
                n += size_t(snprintf(all + n, sizeof(all) - n, "\x1b["));
                for (uint32_t j = next(4); j != 0; --j) n += size_t(snprintf(all + n, sizeof(all) - n, "%u;", unsigned(next(3) == 0 ? next(120) : next(12))));
                all[n++] = ends[next(sizeof(ends) - 1)];
                all[n] = 0;
            } else {
                n += size_t(snprintf(all + n, sizeof(all) - n, "%s", others[next(26)]));
            }
        }
        CHECK(r.term.write(all, n) == uix_result::success);
        if (next(12) == 0) r.term.scroll_to(int32_t(next(60)), int32_t(next(200)), false);
        if (next(40) == 0) r.term.grid(uint16_t(2 + next(25)), uint16_t(1 + next(12)));
        if (next(20) == 0) r.wait(600);
        ok = r.right();
        const point16 c = r.term.cursor();
        ok = ok && c.x < r.term.grid().width && c.y < r.term.grid().height;
    }
    if (!ok) printf("    seed %u, kind %d, depth %d\n", unsigned(seed), kind, int(Depth));
    CHECK(ok);
}
}  // namespace
// whatever's written to it, what's drawn is what would be if all of it was
TEST(console_draws_what_changed) {
    for (int kind = 0; kind < 16; ++kind) {
        mash<4>(uint32_t(100 + kind), kind);
        mash<24>(uint32_t(200 + kind), kind);
        if (kind % 4 == 0) mash<8>(uint32_t(300 + kind), kind), mash<16>(uint32_t(400 + kind), kind);
    }
}
// bytes that could be anything
TEST(console_takes_anything) {
    uint32_t seed = 99;
    static term_rig<> r(17, 6);
    r.listen();
    r.term.history(5);
    for (int i = 0; i < 3000; ++i) {
        uint8_t bytes[64];
        for (uint8_t& b : bytes) {
            seed = seed * 1103515245u + 12345u;
            b = uint8_t(seed >> 16);
            if (seed >> 24 & 1u) b = uint8_t("\x1b[;:0123456789?mHrJKLM@ ]"[(seed >> 18) % 26]);
        }
        if (i % 500 == 0) r.term.encoding(i % 1000 == 0 ? text_encoding::utf8 : i % 1500 == 0 ? text_encoding::cp437 : text_encoding::utf16be);
        CHECK(r.term.write(bytes, sizeof(bytes)) == uix_result::success);
    }
    CHECK(r.right());
}
