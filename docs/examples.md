#### [← Back to index](index.md)

<a name="12"></a>

# 12. Whole examples

Three screens, each a class that has its controls as members and sets them up in its constructor. That's a good way to make any screen: everything that has to last is in one place, and there's nothing to clean up.

The pictures were drawn by the code that's here, which is also in [samples/examples.hpp](samples/examples.hpp).

They take `display_type` and `surface_type` to be [as they are in the first example](index.md), and include `<stdio.h>`, `<gfx.hpp>` and `<uix.hpp>`.

<a name="12.1"></a>

## 12.1 A thermostat

![A thermostat: Living room and a switch at the top, an arc from blue to orange around 21 degrees, and round buttons for less and more](images/example_thermostat.png)

- **One handler is on the panel**, and hears of everything in it. It changes the value, and then `show()` brings the rest up to date. With that in one function, nothing can be left behind.
- **The gauge holds the temperature**, so there's no variable to keep in step with it. Its `range()` keeps it from going too far.
- **The theme makes the buttons round and the arc a gradient.** It's on the panel, so they all have it.

```cpp
class thermostat {
    uix::panel<surface_type> m_screen;
    uix::label<surface_type> m_room, m_number, m_state;
    uix::gauge<surface_type> m_ring;
    uix::button<surface_type> m_less, m_more;
    uix::switch_control<surface_type> m_on;
    char m_number_text[8];

    // everything that depends on the temperature or the switch, in one place
    void show() {
        snprintf(m_number_text, sizeof(m_number_text), "%d\xC2\xB0", int(m_ring.value()));
        m_number.text(m_number_text);
        m_state.text(m_on.value() ? "Heating" : "Off");
        for (uix::control_base* c : {(uix::control_base*)&m_ring, (uix::control_base*)&m_number, (uix::control_base*)&m_less, (uix::control_base*)&m_more}) c->enabled(m_on.value());
    }
    bool heard(const uix::event& e) {
        if (e.type == uix::event_type::click && e.target == &m_less) m_ring.value(m_ring.value() - 1);
        else if (e.type == uix::event_type::click && e.target == &m_more) m_ring.value(m_ring.value() + 1);
        else if (e.type != uix::event_type::value_changed) return false;
        show();
        return true;
    }

   public:
    thermostat(display_type& disp, const gfx::font& face) {
        static constexpr uix::uix_stop warmth[] = {{0, uix::uix_pixel(66, 165, 245, 255)}, {1, uix::uix_pixel(255, 112, 67, 255)}};
        static uix::control_theme theme = uix::default_theme;
        theme.normal.accent = {warmth, uix::gradient_fit::across};
        for (uix::control_style* s : {&theme.normal, &theme.pressed, &theme.disabled, &theme.focused, &theme.hovered}) s->radius = 255;

        for (uix::label<surface_type>* l : {&m_room, &m_number, &m_state}) l->font(face);
        m_room.text("Living room");
        m_room.font_size(20);
        m_room.text_justify(uix::text_justify::center_left);
        m_room.bounds({16, 10, 199, 41});
        m_on.value(true);
        m_on.bounds({252, 12, 303, 39});

        m_ring.range(10, 30);
        m_ring.value(21);
        m_ring.line_width(12);
        m_ring.bounds({80, 52, 239, 211});
        m_number.font_size(54);
        m_number.bounds({110, 92, 209, 151});
        m_state.font_size(15);
        m_state.color(uix::uix_pixel(160, 170, 184, 255));
        m_state.bounds({110, 150, 209, 173});

        m_less.text("-");
        m_more.text("+");
        for (uix::button<surface_type>* b : {&m_less, &m_more}) {
            b->font(face);
            b->font_size(30);
        }
        m_less.bounds({16, 176, 63, 223});
        m_more.bounds({256, 176, 303, 223});

        m_screen.theme(&theme);
        m_screen.background(uix::uix_pixel(16, 18, 22, 255));
        m_screen.controls({&m_room, &m_on, &m_ring, &m_number, &m_state, &m_less, &m_more});
        m_screen.on_event_callback([](const uix::event& e, uix::control_base&, void* self) { return static_cast<thermostat*>(self)->heard(e); }, this);
        show();
        disp.root(m_screen);
    }
};
```

<a name="12.2"></a>

## 12.2 A monitor

![A monitor for a server: a card with a gauge for the CPU, one for the memory, a graph of both, and a battery that's charging](images/example_monitor.png)

This one's for a display of 480x272.

- **The cards are panels**, so what's in them has the same bounds in both, and one loop sets them up.
- **Each card has a theme of its own**, that's `default_theme` with the color of its line in the graph.
- **The graph has a cache.** A new sample only draws the end of the lines, and the gauges and their numbers are all else that's drawn.
- `add()` is for your loop. Changing several things before an `update()` draws them all in one frame.

```cpp
class monitor {
    static constexpr int samples = 61;

    uix::panel<surface_type> m_screen, m_cards[3];
    uix::label<surface_type> m_title, m_names[2], m_values[2], m_legend[2];
    uix::gauge<surface_type> m_gauges[2];
    uix::graph<surface_type> m_history;
    uix::graph_line m_cpu, m_memory;
    uix::battery<surface_type> m_battery;
    char m_value_text[2][8];

   public:
    monitor(display_type& disp, const gfx::font& face, gfx::allocator& big)
        : m_cpu(samples, uix::uix_pixel(38, 198, 218, 255), big), m_memory(samples, uix::uix_pixel(255, 167, 38, 255), big) {
        static uix::control_theme themes[2] = {uix::default_theme, uix::default_theme};
        themes[0].normal.accent = m_cpu.color();
        themes[1].normal.accent = m_memory.color();
        static const char* const names[] = {"CPU", "Memory"};

        m_title.font(face);
        m_title.text("build-server");
        m_title.text_justify(uix::text_justify::center_left);
        m_title.bounds({14, 8, 299, 35});
        m_battery.level(76);
        m_battery.charging(true);
        m_battery.bounds({420, 11, 465, 32});

        for (int i = 0; i < 2; ++i) {
            // a card has its own coordinates, so what's in the two of them is in the same places
            m_cards[i].framed(true);
            m_cards[i].background(uix::uix_pixel(26, 30, 38, 255));    // darker than the theme's, so that the gauge's track shows
            m_cards[i].theme(&themes[i]);
            m_cards[i].bounds(uix::srect16(uix::spoint16(int16_t(12 + i * 152), 44), uix::ssize16(142, 216)));
            m_gauges[i].line_width(10);
            m_gauges[i].bounds({16, 14, 125, 123});
            m_values[i].font(face);
            m_values[i].font_size(26);
            m_values[i].bounds({36, 48, 105, 87});
            m_names[i].font(face);
            m_names[i].font_size(20);
            m_names[i].text(names[i]);
            m_names[i].bounds({8, 136, 133, 167});
            m_legend[i].font(face);
            m_legend[i].font_size(14);
            m_legend[i].text(i == 0 ? "8 cores" : "of 32 GB");
            m_legend[i].color(uix::uix_pixel(160, 170, 184, 255));
            m_legend[i].bounds({8, 166, 133, 189});
            m_cards[i].controls({&m_gauges[i], &m_values[i], &m_names[i], &m_legend[i]});
        }
        m_history.lines({&m_cpu, &m_memory});
        m_history.grid(3, 4);
        m_history.line_width(2);
        m_history.cache_allocator(&big);
        m_history.bounds({316, 44, 467, 259});

        m_screen.background(uix::uix_pixel(16, 18, 22, 255));
        m_screen.controls({&m_title, &m_battery, &m_cards[0], &m_cards[1], &m_history});
        disp.root(m_screen);
    }
    // call it as often as there's something new. In percent
    void add(int cpu, int memory) {
        const int values[] = {cpu, memory};
        for (int i = 0; i < 2; ++i) {
            m_gauges[i].value(values[i]);
            snprintf(m_value_text[i], sizeof(m_value_text[i]), "%d%%", values[i]);
            m_values[i].text(m_value_text[i]);
        }
        m_history.add({int16_t(cpu), int16_t(memory)});
    }
};
```

<a name="12.3"></a>

## 12.3 A page of settings

![A page of settings in purple and white, as it begins and scrolled to its end: cards for Wi-Fi, night mode, volume, brightness and the language](images/example_settings.png)

This is for a display of 240x320, upright.

- **The page scrolls** and the bar at the top doesn't, as they're two panels in the root. The bar is last, so it's in front of the shadow of whatever goes under it.
- **There are two themes**: one for what's touched, and one for the cards. What's in a card would have the card's, so it's given the other.
- **A slider in a page that scrolls** keeps a finger that goes across, and lets the page have one that goes up or down. There's nothing to set up for that.

```cpp
class settings {
    static constexpr int rows = 5;

    uix::panel<surface_type> m_screen, m_bar, m_cards[rows];
    uix::scroll_panel<surface_type> m_page;
    uix::button<surface_type> m_back;
    uix::label<surface_type> m_title, m_names[rows];
    uix::switch_control<surface_type> m_wifi, m_night;
    uix::slider<surface_type> m_volume, m_brightness;
    uix::drop_down<surface_type> m_language;

    static const uix::control_theme& theme() {
        static uix::control_theme t = [] {
            uix::control_theme r = uix::light_theme;
            for (uix::control_style* s : {&r.normal, &r.pressed, &r.disabled, &r.focused, &r.hovered}) {
                s->radius = 10;
                s->accent = uix::uix_pixel(94, 53, 177, 255);
                s->handle.border = s->accent;
            }
            return r;
        }();
        return t;
    }
    // the same, for the cards: white, with a shadow, and no outline
    static const uix::control_theme& card_theme() {
        static uix::control_theme t = [] {
            uix::control_theme r = theme();
            r.normal.background = uix::uix_pixel(255, 255, 255, 255);
            r.normal.border_width = 0;
            r.normal.shadow_color = uix::uix_pixel(40, 30, 80, 60);
            r.normal.shadow = uix::shadow_style({0, 2}, 5);
            return r;
        }();
        return t;
    }

   public:
    settings(display_type& disp, const gfx::font& face) {
        static const char* const names[rows] = {"Wi-Fi", "Night mode", "Volume", "Brightness", "Language"};
        static const char* const languages[] = {"English", "Fran\xC3\xA7" "ais", "Deutsch", "Espa\xC3\xB1ol"};
        const uix::uix_pixel page(243, 241, 249, 255), accent(94, 53, 177, 255), white(255, 255, 255, 255);

        m_back.font(face);
        m_back.font_size(16);
        m_back.text("Back");
        m_back.bounds({8, 8, 67, 39});
        m_title.font(face);
        m_title.font_size(20);
        m_title.text("Settings");
        m_title.color(white);
        m_title.bounds({72, 4, 167, 43});
        m_bar.background(accent);
        m_bar.bounds({0, 0, 239, 47});
        m_bar.controls({&m_back, &m_title});

        // a card for each setting: its name, and what it's set with
        uix::control<surface_type>* const setters[rows] = {&m_wifi, &m_night, &m_volume, &m_brightness, &m_language};
        int16_t y = 10;
        for (int i = 0; i < rows; ++i) {
            const bool tall = i >= 2;                          // it has a row of its own
            const int16_t high = tall ? 74 : 48;
            m_names[i].font(face);
            m_names[i].font_size(16);
            m_names[i].text(names[i]);
            m_names[i].text_justify(uix::text_justify::center_left);
            m_names[i].bounds({12, int16_t(tall ? 6 : 12), 150, int16_t(tall ? 29 : 35)});
            setters[i]->bounds(tall ? uix::srect16(12, 34, 203, 63) : uix::srect16(156, 11, 203, 36));
            setters[i]->theme(&theme());                       // or it'd have the card's
            m_cards[i].framed(true);
            m_cards[i].theme(&card_theme());
            m_cards[i].bounds({12, y, 227, int16_t(y + high - 1)});
            m_cards[i].controls({&m_names[i], setters[i]});
            m_page.controls().push_back(m_cards[i]);
            y = int16_t(y + high + 10);
        }
        m_wifi.value(true);
        m_volume.value(70);
        m_brightness.value(45);
        m_language.items().font(face);
        m_language.items().items(languages);
        m_language.selected(0);

        m_page.background(page);
        m_page.scroll_ways(false, true);                       // only down
        m_page.margin(10);
        m_page.bounds({0, 48, 239, 319});
        m_screen.theme(&theme());
        m_screen.background(page);
        m_screen.controls({&m_page, &m_bar});
        disp.root(m_screen);
    }
    uix::scroll_panel<surface_type>& page() { return m_page; }
};
```

<a name="12.4"></a>

## 12.4 Running them

Make one once the display's been set up, and keep it for as long as it's showing:

```cpp
disp.buffers(uix::update_mode::partial, sizeof(buffer1), buffer1, buffer2);
disp.on_flush_callback([](const uix::flush_info& info, void*) { start_transfer(info.bounds, info.data); });
disp.glyph_cache(&glyphs);
disp.add(touch);

static thermostat screen(disp, face);
for (;;) disp.update();
```

To go from one to another, make them both, take `disp.root()` out of their constructors, and call it [when you change screens](display.md#2.6).

There's a bigger one in the test repository: [uix_demo](https://github.com/codewitch-honey-crisis/gfx3_test/tree/main/uix_demo) has every control there is on one page, on eight boards.

[← Migrating from UIX 1.x](migrating.md)
