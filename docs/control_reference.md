#### [← Back to index](index.md)

<a name="4"></a>

# 4. Control reference

Every one of these is a template on the [surface type](architecture.md#1.3). What they all have (bounds, visibility, themes, events) is on [the page before](controls.md).

Setting a value yourself doesn't send `value_changed`. That's for when the *user* changes it, so a handler can set other controls without going round in circles.

```cpp
volume.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::value_changed) return false;
    level.value(volume.value());                      // a progress bar that shows the same. It sends nothing
    return true;
});
```

<a name="4.1"></a>

## 4.1 label

Text, in any font that GFX has, with an icon beside it if you like.

```cpp
title.font(face);
title.text("CPU");                                    // it isn't copied
title.color(uix::uix_pixel(255, 171, 0, 255));        // until then, it's the theme's foreground
title.text_justify(uix::text_justify::center_left);
title.bounds({0, 0, 99, 29});
```

![Labels: text that fits its control, text of 24 pixels, a control that fits its text, a long line that's broken, icons on each side, a gradient, and text that runs level, up and down](images/labels.png)

How big the text is depends on two things:

| `font_size()` | `autosize()` | |
| --- | --- | --- |
| 0 | either | The text is the largest that fits the control. This is how it begins. |
| a size | `false` | The text is that size, and is cut off if it's too big. |
| a size | `true` | The *control* is the size of its text. Its top left stays where it is. |

- **`text_orientation()`** turns it: `uix::text_orientation::vertical_up` reads from the bottom to the top, and `vertical_down` from the top to the bottom. `horizontal` is how it begins. (It's a button's as well. `uix_orientation` is another thing: which way a slider or a switch runs.)
- **`text_wrap()`** breaks long lines. They aren't broken to begin with.
- **`margins()`** is the space at each edge of the control. They're the control's own edges, however the text's turned.
- **`icon(bitmap, side, gap)`** puts an icon on any side of the text, in the text's color. With no text, it's in the middle.
- **`color()`** and **`background()`** take a color, or [a gradient or a texture](themes.md#5.4).
- **`layout_cache()`** keeps the text's measurements, for text that changes a lot.

```cpp
static uix::label<surface_type> notes;
notes.font(face);
notes.font_size(17);
notes.text("A long line that's broken to fit");
notes.text_wrap(uix::text_wrap::word);
notes.text_justify(uix::text_justify::top_left);
notes.margins({8, 6, 8, 6});                          // left, top, right, bottom
notes.bounds({10, 10, 149, 95});

title.icon(bell_bitmap, uix::icon_side::left, 6);     // 6 pixels from the text
title.text_orientation(uix::text_orientation::vertical_up);
```

For a number that changes, keep the text somewhere, and set it again:

```cpp
static char number[8];
snprintf(number, sizeof(number), "%d%%", int(volume.value()));
title.text(number);
```

It lets touches through.

<a name="4.2"></a>

## 4.2 button

Something to press. It has text and an icon, as a label has.

```cpp
ok.font(face);
ok.font_size(18);
ok.text("OK");
ok.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::click) return false;
    save_settings();
    return true;
});
```

It's a panel too, for when text and an icon aren't enough. Labels and pictures in it let touches through, so that the whole of it is still one button.

![Buttons: with text, with an icon beside it and over it, a round one with only an icon, one whose text runs up, one that's pressed, one that's disabled, and a big one with two labels and a progress bar in it](images/buttons.png)

The big one is made like this (but for its second label):

```cpp
static uix::button<surface_type> lamp;
static uix::label<surface_type> lamp_name;
static uix::progress_bar<surface_type> lamp_level;
lamp.bounds({160, 16, 319, 111});
lamp_name.font(face);
lamp_name.font_size(20);
lamp_name.text("Lamp");
lamp_name.icon(bell_bitmap);
lamp_name.bounds({12, 8, 147, 37});                   // in the button
lamp_level.value(70);
lamp_level.bounds({12, 68, 147, 79});
lamp.controls({&lamp_name, &lamp_level});
```

And the round one is only a [theme](themes.md#5.3) with a `radius` of 255:

```cpp
static uix::control_theme round = uix::default_theme;
round.normal.radius = round.pressed.radius = 255;
round.normal.background = uix::uix_pixel(33, 150, 243, 255);
round.normal.border_width = 0;

static uix::button<surface_type> alarm;
alarm.theme(&round);
alarm.icon(bell_bitmap);                              // with no text, it's in the middle
alarm.bounds({16, 16, 63, 63});
```

<a name="4.3"></a>

## 4.3 slider and progress_bar

A value along a track, from `minimum()` to `maximum()`.

![Two sliders, a progress bar, one with a gradient, and two sliders and a progress bar that are upright](images/sliders.png)

```cpp
volume.range(0, 11);
volume.step(1);                                       // what the user's values are multiples of
volume.value(5);
volume.orientation(uix::uix_orientation::vertical);   // the maximum's at the top
```

A slider sends `value_changed` as it's dragged, and a `release` when it's let go of. If acting on a value is slow, wait for that.

With keys, the arrows that go its way move it a step, page up and page down a tenth of the way, and home and end all of it. The other two arrows are left to move the focus.

A progress bar has the same members, and can't be touched. When its value changes, only the part that's different is drawn.

```cpp
level.range(0, 4096);                                 // of something in kilobytes, say
level.value(1433);
level.bounds({16, 98, 265, 115});
```

A slider's handle is as big as the slider is thick, and its line is a third of that. So the `bounds()` say how big it all is, and 32 pixels or more is easy to get hold of.

<a name="4.4"></a>

## 4.4 knob and gauge

![A knob, and gauges with an arc, a needle, both, and both over half a circle](images/dials.png)

A **knob** is a value that's turned. It follows the finger around its middle from wherever it's touched, so it never jumps. Left and right turn it with keys.

A **gauge** only shows a value, and lets touches through. `pointer()` says how: `gauge_pointer::arc` fills an arc up to it, `needle` points to it, and `both` does both.

```cpp
speed.range(0, 220);
speed.pointer(uix::gauge_pointer::needle);
speed.marks(12);                                      // one for each 20, with one at each end
speed.line_width(6);                                  // the arc's. Until then, it's a tenth of the gauge
speed.value(88);
```

Both have `angles(start, sweep)`, which says where they go, in degrees clockwise from the right. It's 135 and 270 to begin with, which leaves a gap at the bottom. For half a circle, with its flat side down:

```cpp
speed.angles(180, 180);
```

The arc is in the theme's `accent`, on its `background`, and the needle and the marks are in its `foreground`. For a number in the middle, put a label over it:

```cpp
static uix::label<surface_type> speed_text;
speed.bounds({14, 14, 125, 125});
speed_text.font(face);
speed_text.bounds({44, 46, 95, 89});
main_panel.controls({&speed, &speed_text});           // the label's in front
```

<a name="4.5"></a>

## 4.5 switch_control

On or off. A tap changes it, and sends `value_changed`. (`switch` is a word in C++ already.)

![Switches that are off and on: level, upright, and square and green. Then batteries: at 70%, low, and one that stands and is charging](images/switches.png)

```cpp
wifi.value(true);
if (wifi.value()) connect();
```

It can be upright, with on at the top. It's round at the ends, and `track_radius` in [its style](themes.md#5.6) makes it as square as you like.

```cpp
wifi.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::value_changed) return false;
    volume.enabled(wifi.value());                     // what can't be used without it is gray until it's on
    return true;
});
```

<a name="4.6"></a>

## 4.6 image_box

A picture: PNG, JPEG, SVG or TinyVG, opened with GFX. `fit()` says how it's sized:

| | |
| --- | --- |
| `image_fit::contain` | as big as it can be with all of it showing (to begin with) |
| `image_fit::cover` | as small as it can be with no gaps, and cut off at the edges |
| `image_fit::none` | its own size |

![The same photo with contain, cover and none, the UIX logo, and icons: in white, in blue, turned, and in a gradient](images/pictures_and_icons.png)

A picture is a decoder and an image, that last for as long as the control does:

```cpp
static gfx::file_stream logo_file("logo.svg");
static gfx::svg_image_decoder logo_decoder(logo_file);
if (logo_decoder.initialize() == gfx::gfx_result::success) {
    static const gfx::vector_image logo_image(logo_decoder);
    picture.image(&logo_image);                       // an SVG is sharp at any size
    picture.fit(uix::image_fit::contain);
    picture.bounds({10, 10, 159, 137});
}
```

For one that's in flash, use a `gfx::const_buffer_stream` in place of the file. PNGs and JPEGs have a decoder each, and are a `gfx::raster_image`.

It's decoded each time that it's drawn, and in partial mode that's once for each strip that it's in. **Give it a `cache_allocator()` and it's decoded once**, and copied after that. It takes the control's width times its height in pixels.

```cpp
picture.background_color(uix::uix_pixel(0, 0, 0, 255));
picture.cache_allocator(&psram);
picture.image(&photo_image);
```

The cache is in the display's pixels, which can't be seen through. So for it to be used, there has to be a solid `background_color()`, as above, or else pixels with alpha for the cache: `image_box<surface_type, gfx::rgba_pixel<32>>`.

<a name="4.7"></a>

## 4.7 icon_box

An icon: a bitmap of only alpha, such as one from GFX's tools. It's drawn at its own size, in the middle of the control, in the theme's foreground or in the `color()` that you give it. That can be [a gradient or a texture](themes.md#5.4) too.

```cpp
static uix::icon_box<surface_type> bell;
bell.icon(bell_bitmap);
bell.color(uix::uix_pixel(38, 198, 218, 255));
bell.rotation(uix::rotation::rotate90);               // by quarter turns
bell.bounds({0, 0, 47, 47});
```

<a name="4.8"></a>

## 4.8 painter

A control that a callback paints, for when it isn't worth [deriving one](custom_controls.md).

```cpp
dial.on_paint_callback([](surface_type& destination, const uix::paint_context& context, void*) {
    gfx::draw::filled_ellipse(destination, uix::srect16(0, 0, 99, 99), uix::uix_pixel(0, 200, 83, 255), context.scratch(), context.clip);
});
```

If it paints every pixel, say so with `opaque(true)`, and what's behind it isn't drawn for nothing.

It can draw anything that GFX can. Here's a sound wave, from an array:

```cpp
static uint8_t loudness[22];                          // 0 to 48
static uix::painter<surface_type> wave;
wave.on_paint_callback([](surface_type& destination, const uix::paint_context& context, void* state) {
    const uint8_t* const high = static_cast<const uint8_t*>(state);
    for (int i = 0; i < 22; ++i) {
        const uix::srect16 bar(int16_t(2 + i * 8), int16_t(49 - high[i]), int16_t(6 + i * 8), int16_t(50 + high[i]));
        gfx::draw::filled_rounded_rectangle(destination, bar, uix::uix_pixel(38, 198, 218, 255), 2, context.scratch(), context.clip);
    }
}, loudness);
wave.bounds({140, 0, 319, 99});

loudness[21] = 30;                                    // when what it draws has changed,
wave.invalidate();                                    // say so
```

![A green circle, and a sound wave made of round bars](images/painters.png)

Something that's only a line or two isn't worth a control of its own either:

```cpp
static const uix::spoint16 corners[] = {{4, 40}, {60, 8}, {120, 40}, {176, 8}};
static uix::painter<surface_type> zigzag;
zigzag.on_paint_callback([](surface_type& destination, const uix::paint_context& context, void*) {
    gfx::draw::polyline(destination, uix::const_spath16(corners), uix::uix_pixel(255, 167, 38, 255), 3, uix::line_cap::round, uix::line_join::round, 4, context.scratch(), context.clip);
});
zigzag.bounds({10, 10, 190, 58});
```

For a light that's on or off, there's [an led](custom_controls.md#8.1) to copy.

<a name="4.9"></a>

## 4.9 graph

Lines that scroll to the left as samples are added, over a grid.

![A graph with two lines over a grid, and another where one line is a third as long as the other, and is at the right](images/graphs.png)

```cpp
static uix::graph_line cpu(101, uix::uix_pixel(0, 200, 83, 255)), gpu(101, uix::uix_pixel(255, 160, 0, 255));
usage.lines({&cpu, &gpu});
usage.range(0, 100);
usage.cache_allocator(&psram);

usage.add({42, 17});                                  // a sample for each line, in their order
```

Each line holds its last so many samples, in memory of yours or from an allocator.

**The lines needn't be the same length.** The one that holds the most samples fills the graph's width, and all of them have their samples as far apart as its are. So a line with half as many shows the newest half, at the right, and they scroll together. `add()` still gives a sample to each.

```cpp
static uix::graph_line minute(61, uix::uix_pixel(0, 200, 83, 255)), last_ten(11, uix::uix_pixel(255, 64, 129, 255));
usage.lines({&minute, &last_ten});
```

**With a `cache_allocator()`, each sample only draws the end of the lines**, which is many times faster. It's at its best where samples are a whole number of pixels apart, and `best_width()` works that out.

```cpp
const int width = uix::graph<surface_type>::best_width(310, 101);     // 303: the most that's 310 or less, for 101 samples
usage.bounds(uix::srect16(uix::spoint16(5, 60), uix::ssize16(int16_t(width), 120)));
usage.grid(6, 4);                                     // squares across, and down
usage.line_width(2);
```

`lines()` is what's in it, and each line's samples can be gone over as well, from the oldest:

```cpp
for (const uix::graph_line& line : usage.lines()) {
    int32_t total = 0;
    for (int16_t sample : line) total += sample;
    if (!line.empty()) report(total / int32_t(line.size()), line.back());
}
```

<a name="4.10"></a>

## 4.10 qr_code and barcode

```cpp
if (link.text("https://example.com") != uix::uix_result::success) link.visible(false);
product.text("400638133393", uix::barcode_type::ean13);
```

![Two QR codes, one with an icon in the middle, a Code 128 barcode, an EAN-13 one, and one that's upright](images/codes.png)

They're drawn as big as fits in whole pixels, with the margin that readers need. They're black on white whatever the theme, as not every reader takes them any other way.

`text()` can fail, if it's too long or isn't a kind of text that the code can hold. The text isn't needed afterward.

**To put a logo in the middle of a QR code,** put it in front. There's nothing special about the ones that you see: the code isn't made any differently. It's the error correction that makes up for what's covered, so ask for the most of that:

```cpp
link.bounds({0, 0, 199, 199});
if (link.text("https://example.com", uix::qr_correction::high) == uix::uix_result::success) {
    logo.icon(logo_bitmap);
    logo.color(uix::uix_pixel(230, 60, 20, 255));
    logo_back.background(uix::uix_pixel(255, 255, 255, 255));     // a little white around it
    logo_back.bounds({80, 80, 119, 119});
    logo.bounds({0, 0, 39, 39});
    logo_back.controls({&logo});
    main_panel.controls({&link, &logo_back});
}
```

Keep it to a quarter of the code's width at the most, in the middle, and away from the three big squares. (Codes of 25 to 81 squares were read with a third of their width covered, by two readers. But that leaves nothing for dirt, glare or a poor camera.) An `image_box` does for a picture. Try it with a phone before you print a thousand.

<a name="4.11"></a>

## 4.11 list and drop_down

Rows of text that [scroll](scrolling.md). Only the rows that show are drawn, so there can be as many as you like.

![A list with its third row selected, a drop-down that says Choose one, one with a choice made, and one that's open](images/lists.png)

```cpp
list1.font(face);
static const char* const colors[] = {"Red", "Green", "Blue"};
list1.items(colors);                                  // neither the array nor the text is copied, so it's static
list1.selectable(true);                               // a tap marks a row, and sends value_changed

// or ask for each as it's drawn
list1.items([](size_t index, void*) -> const char* {
    static char text[24];
    snprintf(text, sizeof(text), "Row %u", unsigned(index));
    return text;
}, 1000);
```

With keys, up and down go through the rows, and on to the next control past either end. Enter is a tap on the row that's selected. In a drop-down that's open they stay in the list, until enter or escape closes it.

`selected()` is the row that's marked, or -1. In a list that isn't `selectable()`, it's the one that was tapped last, by the time that the `click` is sent. `items()` with nothing in it is the rows' text, to go over.

A `drop_down` is one row, and a list that opens over everything else. Its `items()` **is that list**, so set the rows and the font there:

```cpp
theme_choice.items().font(face);
static const char* const themes[] = {"Dark", "Light"};
theme_choice.items().items(themes);
theme_choice.hint("Choose one");                      // what it says until something is
```

Both send `value_changed` when the user picks another row:

```cpp
theme_choice.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::value_changed) return false;
    main_panel.theme(theme_choice.selected() == 1 ? &uix::light_theme : &uix::default_theme);
    return true;
});
theme_choice.rows(4);                                 // the most that show at once. It scrolls if there are more
```

It opens downward, or upward if there's more room there.

<a name="4.12"></a>

## 4.12 battery

How full a battery is, from its `level()`, on its side or standing. At `low_level()` or under it turns `low_color()`, and `charging(true)` puts a bolt on it.

```cpp
static uix::battery<surface_type> power;
power.level(76);                                      // in percent
power.low_level(20);
power.charging(true);
power.bounds({266, 8, 311, 29});
```

They're in the picture of [the switches](#4.5).

<a name="4.13"></a>

## 4.13 scroll_panel

A panel that scrolls when what's in it is bigger than it is. See [Scrolling](scrolling.md).

![A panel of buttons: as it begins, scrolled halfway, and pulled past its end](images/scrolling.png)

<a name="4.14"></a>

## 4.14 text_box

Text that the user can change, on one line or on several. It takes keys while it has [the focus](input.md#6.5), from a keyboard or from the one [on the display](#4.15), and a touch puts the caret where it is.

```cpp
static uix::text_box<surface_type> name_box, notes_box;
name_box.font(face);
name_box.hint("Your name");                           // it isn't copied
name_box.bounds({10, 10, 199, 43});

notes_box.font(face);
notes_box.multiline(true);                            // enter makes a new line, and long ones wrap
notes_box.bounds({10, 54, 199, 179});
main_panel.controls({&name_box, &notes_box});
```

![A text box with a hint, one with text in it, one with a password, one with three lines and a caret, and one with some of its text selected](images/text_boxes.png)

**It keeps the text itself**, unlike a label, and there are two ways for it to:

```cpp
static char ssid[33];                                 // 32 bytes, and the terminator
name_box.buffer(ssid);                                // when it's full, nothing more can be typed

notes_box.buffer(psram);                              // memory that grows as it's needed, from an allocator
```

Until it's told, it's the second, from GFX's default allocator (or the one that its constructor is given). It takes nothing until there's text. `text()` is the text, wherever it's kept.

`value_changed` is for each change that the user makes. **Enter in a box of one line is yours:** UIX has no use for it, so it goes on to your handler:

```cpp
name_box.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::key_press || e.key != uix::key_code::enter) return false;
    save_settings();
    return true;
});
```

- **`password('*')`** draws every character as that one. `text()` still has what was typed.
- **`accepted("0123456789.-")`** is the only characters that can be typed, and **`max_length()`** the most.
- **`read_only(true)`** lets it be scrolled, and not changed.
- **`text_wrap()`** and **`text_justify()`** are as a label's. With no wrapping, long lines scroll across.
- **`caret()`**, **`select()`** and **`insert()`** are for code to edit it with, for a paste button, say. Positions are in bytes, as `text()` is.
- **`encoding()`** is UTF-8, or any other `text_encoder`.

| key | |
| --- | --- |
| the arrows, home, end, page up and page down | They move the caret. With control, left and right go by words, and home and end to the ends of it all. With shift, they select. |
| backspace, delete | They take out a character, or with control a word, or what's selected. |
| control and A | It selects everything. |

An arrow at the end that it's going to moves the focus on, so a joypad doesn't get stuck. All of the text is measured each time that it changes, so give one with a lot of it a `layout_cache()`.

<a name="4.15"></a>

## 4.15 keyboard

A keyboard on the display, like a phone's. What's typed goes to whatever has the focus, and **touching it doesn't move the focus**.

```cpp
static uix::keyboard<surface_type> keys;
keys.font(face);                                      // any font. It finds a size that goes with the keys
keys.bounds({0, 120, 319, 239});
main_panel.controls().push_back(keys);
```

![Two keyboards under text boxes: one in the dark theme with its letters and the E pressed, and one in the light theme with digits and symbols](images/keyboards.png)

A key types when it's let go of, so a finger can slide to the right one. If another goes down first, the first one types then, so that quick typing comes out in order. Backspace types at once, and repeats while it's held. Shift is for one letter, and two quick taps are for all of them. The arrows and such are drawn by UIX, so the font only needs what's written on the keys.

To show it only when there's something to type in, look for the focus. This one handler does for every text box on the panel:

```cpp
static uix::text_box<surface_type> name_box;
static uix::keyboard<surface_type> keys;
keys.visible(false);
name_box.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type == uix::event_type::focus) keys.visible(true);
    if (e.type == uix::event_type::blur) keys.visible(false);
    return false;
});
```

`target()` sends what's typed to one control, whatever has the focus. For a joypad or a few buttons, set that and make the keyboard `focusable(true)`. Then the arrows go from key to key, and enter presses one.

**What's on it is up to its `layout()`**, as where text goes is up to GFX's `text_layout`. A `qwerty_layout` is what it has to begin with: the letters as they are in the US, and two pages of digits and symbols, with all of ASCII. It has a `gap` and `margins`. For another language, or a number pad, derive from `keyboard_layout` and place the keys:

```cpp
class number_pad : public uix::keyboard_layout {
   public:
    uix::uix_result layout(const uix::keyboard_state&, const uix::srect16& bounds, uix::keyboard_key_callback callback, void* state) const override {
        const int w = bounds.width() / 3, h = bounds.height() / 4;
        for (int i = 0; i < 12; ++i) {
            const uix::srect16 at(uix::spoint16(int16_t(bounds.x1 + i % 3 * w), int16_t(bounds.y1 + i / 3 * h)), uix::ssize16(int16_t(w - 4), int16_t(h - 4)));
            const uix::keyboard_key key = i == 11 ? uix::keyboard_key(at, uix::key_code::backspace, uix::keyboard_icon::backspace, true)
                                                  : uix::keyboard_key(at, uint32_t("123456789.0"[i]));
            const uix::uix_result r = callback(key, state);
            if (r != uix::uix_result::success) return r;
        }
        return uix::uix_result::success;
    }
};
```

A key can also be shift, go to another page (`keyboard_action::page`), or hold control or alt for the next one (`keyboard_action::modifier`), for a [console](#4.16). The state that it's given says which page and whether shift's on.

<a name="4.16"></a>

## 4.16 console

A terminal: rows and columns of text, with VT102 and ANSI escape codes for colors, moving the cursor and the rest.

```cpp
static uix::console<surface_type> term;
term.font(face);                                      // a monospaced one
term.font_size(14);
term.bounds({0, 0, 319, 239});
term.write("\x1b[1;32mReady\x1b[0m\r\n");
```

![A console with a prompt, a box with bars in it, text with attributes and two rows of colors, and one with a picture of a sunset made of blocks](images/consoles.png)

**The same settings always give the same number of columns and rows:**

| `grid()` | `font_size()` | |
| --- | --- | --- |
| 0, 0 | a size | As many as fit the control. This is how it begins, at 16. |
| 80, 25 | 0 | 80 by 25, in the largest size that fits the control. |
| 80, 25 | a size | 80 by 25 at that size. If that's bigger than the control, it scrolls both ways. |

Lines wrap at the last column, however many there are. Either of the two in `grid()` can be 0 by itself.

**How many colors it keeps** is a template argument, `uix::console<surface_type, 4>`:

| `BitDepth` | bytes for each character | colors |
| --- | --- | --- |
| 4 | 5 | The palette's 16. Others are drawn as the nearest of them. |
| 8 | 6 | The palette's 256, which are xterm's. 24-bit ones are the nearest of them. |
| 16 | 8 | The palette's 256, and 24-bit ones in 16 bits, which is all that most panels show. |
| 24 | 10 | The palette's 256, and 24-bit ones exactly. It's this if you don't say. |

So 80 by 25 is 10000 bytes at 4 bits, and 20000 at 24, from the allocator that its constructor is given. `history(200)` keeps 200 lines that have gone off the top, to be scrolled back to, at as much again for each. If there isn't the memory, `write()` returns `out_of_memory`.

`palette()` is one of GFX's writable palettes. Changing a color in it changes what's been written already:

```cpp
static uix::console<surface_type, 4> green(psram);
green.color(7, gfx::rgb_pixel<24>(51, 255, 51));
green.foreground_color(uix::uix_pixel(51, 255, 51, 255));       // text that isn't given a color
```

- **Lines, boxes, blocks and shades are drawn by UIX**, so they meet whatever the font is, and it needn't have them. `draws_boxes(false)` takes them from the font, for a PC's 8 by 16 one at its own size.
- **An escape code can be cut anywhere**, with the rest in the next `write()`. Text is in `encoding()`.
- **`newline_returns(true)`** is for text that ends its lines with only `"\n"`.
- **There's no alternate screen.** What switches to one (`vi`, `less`) gets a clear screen, and leaves one.
- Characters are one column wide each, italics are upright, and double size lines are drawn as plain ones.

**For typing,** say where the bytes go. Then it can have the focus. It doesn't show what's typed, as that's for what's at the other end, unless it's `local_echo(true)`:

```cpp
static uix::console<surface_type> term;
term.on_input_callback([](const uint8_t* data, size_t size, void*) {
    send_to_serial(data, size);                       // the arrows and such are escape codes
});
```

**For ANSI art,** have it behave as DOS did, in DOS's characters:

```cpp
static uix::console<surface_type> art;
art.font(face);
art.font_size(0);                                     // as big as fits
art.grid(80, 25);                                     // as wide as the art is
art.history(500);                                     // most of it's taller than a screen
art.encoding(uix::text_encoding::cp437);
art.dialect(uix::console_dialect::ansi_sys);
art.cursor_visible(false);
```

The dialect wraps a full line at once, puts the cursor at the top left when the screen's cleared, and stops at byte 26, so that a SAUCE record isn't drawn. The encoder has the symbols for bytes under 32. `ice_colors(true)` is for art that uses blinking for bright backgrounds. After one file, `reset()` gets it ready for the next.

<a name="4.17"></a>

## 4.17 check_box and radio_button

Something to tick, with text beside it. All of it can be touched, and not only the box.

![Three check boxes, two of them ticked. Three radio buttons, with the second chosen. Two spin boxes, one of them with a digit chosen. And a roller with Flat white in the middle](images/choices.png)

```cpp
static uix::check_box<surface_type> milk;
milk.font(face);
milk.font_size(18);
milk.text("Oat milk");                                // it isn't copied
milk.value(true);
milk.bounds({10, 10, 159, 41});
```

A tap changes it, and sends `value_changed`. `box_size()` is as big as goes with the font, unless you say.

**A `radio_button` is one of several**, and a `radio_group` is what makes them so. Choosing one clears the others:

```cpp
static uix::radio_button<surface_type> small, medium, large;
static uix::radio_group sizes;                        // it isn't a control, and the buttons can be in any panels
sizes.buttons({&small, &medium, &large});
sizes.selected(1);

main_panel.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::value_changed) return false;
    level.value(sizes.selected() * 50);               // 0, 1 or 2, or -1 for none
    return true;
});
```

Only the one that's been chosen sends a `value_changed`, so there's one for each choice. Moving the focus over them doesn't choose anything: enter does, or a press of an encoder.

<a name="4.18"></a>

## 4.18 spin_box

A number to set exactly, with a button at each end for less and more. Holding one goes on, and after two seconds by ten times as much.

```cpp
static uix::spin_box<surface_type> target;
target.font(face);
target.range(50, 300);
target.step(5);
target.decimals(1);                                   // 5.0 to 30.0
target.value(215);                                    // 21.5
target.bounds({10, 60, 159, 99});
```

It has what [a slider](#4.3) has: `range()`, `step()` and `value()`. **They're whole numbers, whatever `decimals()` says.** That's only where the point's drawn.

| with | |
| --- | --- |
| up, down | They change it by a step. |
| left, right | They choose a digit, and then up and down change it by 10 steps, or 100. So a big number doesn't take long. |
| page up, page down, home, end | as a slider |
| [an encoder](input.md#6.11) | A press begins, with the last digit. Each press after that goes on to the next one, and the one after the first digit leaves off. |

There's a picture of it [above](#4.17).

<a name="4.19"></a>

## 4.19 roller

A wheel to choose from, for a time or a date, or anything with a few choices that are worth seeing together. What's in the middle is chosen.

```cpp
static uix::roller<surface_type> hour;
hour.font(face);
hour.items([](size_t index, void*) -> const char* {
    static char text[4];
    snprintf(text, sizeof(text), "%02u", unsigned(index));
    return text;
}, 24);
hour.selected(7);
hour.bounds({10, 10, 89, 129});                       // how many rows show is up to its height
```

The rows are given as [a list's](#4.11) are, in an array or by a callback, and only the ones that show are drawn or asked for. It turns under the finger, goes on after a flick, and always comes to rest on a row. A tap on a row goes to that one.

**`value_changed` is sent once, when it's let go of** and where it'll stop is known, and not for each row on the way. There's no going round from the last to the first.

There's a picture of it [above](#4.17).

<a name="4.20"></a>

## 4.20 message_box

Something to say or to ask, over everything else, with up to three buttons. Nothing under it can be used until it's closed.

![A message box that asks Delete this recipe? with Cancel and Delete, over a screen that's darker for it. And one in the light theme with three lines of text and an OK button](images/message_boxes.png)

```cpp
static uix::message_box<surface_type> ask;
static const char* const answers[] = {"Cancel", "Delete"};
ask.font(face);
ask.title("Delete this recipe?");
ask.text("There's no getting it back.");              // none of these are copied
ask.buttons(answers);
ask.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::value_changed) return false;
    if (ask.answer() == 1) save_settings();
    return true;
});
ok.on_event_callback([](const uix::event& e, uix::control_base& sender, void*) {
    if (e.type != uix::event_type::click) return false;
    ask.open(*sender.display());                      // or disp
    return true;
});
```

**`open()` doesn't wait.** It shows the box and returns, and the answer's an event: `value_changed`, to the box's own handler, once it's closed. `answer()` is which button it was. No panel hears of it, as the box isn't in one by then. So the handler can open it again, or another.

- **Escape closes it too**, as a joypad's B does, or an encoder that's held. Then `answer()` is -1. `escapes(false)` is for one that has to have an answer.
- **The first button has the focus**, so make that the one that does no harm. When it's closed, what had the focus before has it again.
- **It finds its own size**, from its text and its font. Long lines are broken, and if there's too much for the display the text scrolls, by touch or with up and down. An encoder can't get to those, so keep it short. `box_width()` sets how wide it is.
- `background()` is what's drawn over everything that's behind it, and `button_at(1).theme(&red)` has a button stand out.

All of the display is drawn again when it opens and when it closes, and what's behind it is mixed with the background, so it isn't for something that comes and goes often.

<a name="4.21"></a>

## 4.21 tab_view and tile_view

Pages to go between by swiping. They always come to rest on one, and going to another sends `value_changed`.

![A tab view with Lights, Heat and More, the same one halfway through a swipe, and a tile view halfway through one](images/pages.png)

**A `tab_view` has a tab for each**, at the top or the bottom:

```cpp
static uix::tab_view<surface_type> tabs;
static uix::tab_page<surface_type> lights("Lights"), heat("Heat");
tabs.font(face);                                      // the tabs'. What's in the pages has its own
tabs.bounds({0, 0, 319, 239});
tabs.pages({&lights, &heat});
lights.controls({&volume, &wifi});                    // a page is a panel
tabs.at_bottom(true);
```

`selected()` is the page that shows, from 0. The tabs share the width evenly, so there's room for a few with short names.

**A `tile_view` has nothing but the pages**, and they're on a grid, so there can be one above another as well as beside it:

```cpp
static uix::tile_view<surface_type> home;
static uix::tile<surface_type> clock(0, 0), weather(1, 0), alarms(0, 1);     // column, row
home.bounds({0, 0, 319, 239});
home.tiles({&clock, &weather, &alarms});
home.current(weather);                                // goes there
if (home.current() == &weather) weather.background(uix::uix_pixel(10, 40, 90, 255));
```

The grid can have gaps, and a swipe to one comes back. In either of them:

- **The pages are the size of the view**, which sees to that. So give what's in them bounds from the page's top left.
- **The view says which are `visible()`**: the ones that show, and no others. So hide what's in a page, and not the page.
- **What's in a page has the finger first.** A slider keeps one that's going its way, and a `scroll_panel` that goes up and down in pages that go across just works.

| with | tab_view | tile_view |
| --- | --- | --- |
| the arrows | Left and right go through the tabs, when they have the focus. | They go to the next tile that way, when the view has the focus. |
| page up, page down | the page before, and the next, from anything in it | the same, in the order that the tiles were added in |
| [an encoder](input.md#6.11) | A press on the tabs, and then it goes through them. | A press on the view, which has an outline when it has the focus. |

If there's nothing but touch, or the tiles are for showing things and not for using, `home.focusable(false)` leaves the view out of it.

[→ Themes](themes.md)

[← Controls and panels](controls.md)
