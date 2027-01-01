# uix

<img src="logo.png" alt="uix" width="236">

A user interface library for embedded and IoT devices, drawn with [gfx](https://codewitch-honey-crisis.github.io/gfx_web/) 3.



**[Visit the UIX web for documentation, repo and a designer](https://codewitch-honey-crisis.github.io/uix_web/).**

![The same controls in the dark theme and in the light one](docs/images/gallery.png)

**This is uix 2, and is still in active development.** So far there's the display (its buffers, the areas to draw and the flushes, in partial and direct modes), a suite of controls, themes with gradients, textures and shadows, events, touch, gestures, mice, keyboards, joypads and encoders. Animation and layouts are still to come.

```cpp
using display_type = uix::display<gfx::rgb_pixel<16, gfx::endian::big>>;
using surface_type = display_type::surface_type;
static display_type disp({320, 240});
static gfx::font_glyph_cache glyphs;
static uix::panel<surface_type> main_panel;
static uix::label<surface_type> title;

title.font(font);                   // any gfx font
title.text("CPU");                  // (it isn't copied)
title.bounds({0, 0, 31, 119});
title.text_orientation(uix::text_orientation::vertical_up);
title.font_size(0);                 // as big as fits. Or a size, and autosize(true) to fit the label to it
main_panel.controls({&title});
disp.glyph_cache(&glyphs);
disp.root(main_panel);
```

## Controls

| | |
|---|---|
| `label` | text in any font, that fits its control or that its control fits, level or running up or down, with an icon on any side of it |
| `button` | text and an icon, or a panel for anything else |
| `slider`, `progress_bar` | level or upright. A slider can have steps |
| `knob` | turns with the finger |
| `gauge` | shows a value with an arc, a needle or both |
| `switch_control` | on or off, level or upright |
| `check_box`, `radio_button` | something to tick, with text beside it. A `radio_group` has one of its buttons chosen at a time |
| `spin_box` | a number, with less and more at its ends. It can have decimals, and keys change it a digit at a time |
| `image_box` | PNG, JPEG, SVG or TinyVG, sized to fit. With a `cache_allocator()` it's decoded once |
| `icon_box` | an alpha map in the theme's color, or yours |
| `graph` | lines that scroll over a grid, of the same length or not. With a `cache_allocator()` only what's new is drawn |
| `qr_code`, `barcode` | QR codes up to version 40, Code 128 and EAN-13. Barcodes are level or upright |
| `battery` | with a low level and charging, level or upright |
| `list` | rows of text that scroll, as many as you like. `selectable()` keeps one marked |
| `drop_down` | one of several things, from a list that opens over everything else |
| `roller` | one of several things, on a wheel that comes to rest on a row |
| `message_box` | a question over everything else, with up to three buttons |
| `text_box` | text to edit, on one line or on several, in an array of yours or in memory that grows. It can hide a password |
| `keyboard` | an onscreen one, in any font. Its layout is US English, or yours |
| `console` | a terminal, with VT102 and ANSI codes, 16 colors to 24-bit, a history, and what ANSI art needs |
| `scroll_panel` | other controls, that scroll by touch: across, down or both. It can come to rest only in certain places |
| `tab_view`, `tile_view` | pages to swipe between, with tabs or on a grid |
| `panel` | other controls |
| `painter` | whatever a callback paints. Or derive from `control` |

`../uix_demo` is a project with them all on one page that scrolls. How a control looks comes from its `theme()`, or that of the nearest thing it's in that has one, or else `default_theme`. There's a `light_theme` too.

**Scrolling** follows the finger, goes on after a flick, and springs back from its ends. A finger on a button in it presses that until it's moved 10 pixels. A slider or a knob keeps a finger that's going its way. It goes by the clock, so it covers the same ground at 10 frames a second as at 60.

**Memory:** uix takes none by itself. What's big or grows (a graph's samples, a QR code, the two caches) comes from a `gfx::allocator` that you give it, or gfx's default one: the heap, or its static heap if you define `GFX_STATIC_HEAP`.

## Touch

Touch is an input that's read by each `update()`. A handler hears of its control's events, and of the ones that nothing in it has handled:

```cpp
static uix::pointer_input touch([](uix::pointer_data& data, void*) {
    uint16_t x, y;
    if (read_touch(&x, &y)) data.add(x, y);    // once for each finger
});
main_panel.on_event_callback([](const uix::event& e, uix::control_base& sender, void*) {
    if (e.type != uix::event_type::click) return false;
    next_page();
    return true;                               // it's been handled
});
disp.add(touch);
```

`key_input`, `joypad_input` and `encoder_input` are the same, for keyboards, joypads and encoders. The docs have [those, mice and the focus](docs/input.md#6.4).

**With only an encoder,** turning it moves the focus, and pressing it presses what's there or begins to change its value. [It's enough for a whole application](docs/input.md#6.11).

**Gestures** are taps, long presses, swipes and pinches, and [ones of your own](docs/input.md#6.10). A `gesture_recognizer` makes them out of a control's events, and they work along with scrolling.

## Getting it

The library is `htcw_uix` everywhere, and depends on `htcw_gfx` 3. It needs a C++17 compiler.

Until gfx 3.0.0 is published, the package managers can't find it, so point your project at both folders:

- **CMake:** `add_subdirectory()` this folder. It uses the `gfx` folder beside it.
- **PlatformIO:** `lib_extra_dirs = <path to gfx3_test>`, and `lib_deps = htcw_gfx` and `htcw_uix`.
- **ESP-IDF:** name both in your project's `idf_component.yml`, with their folders:
  ```yaml
  dependencies:
    codewitch-honey-crisis/htcw_gfx:
      version: "^3.0.0"
      override_path: "<path to gfx3_test>/gfx"
    codewitch-honey-crisis/htcw_uix:
      version: "^2.0.0"
      override_path: "<path to gfx3_test>/uix"
  ```
- **Zephyr:** list both in `ZEPHYR_EXTRA_MODULES`, with gfx's own dependencies, and set `CONFIG_HTCW_GFX=y` and `CONFIG_HTCW_UIX=y`.
- **Arduino:** copy both into the sketchbook's `libraries` folder.

## Tests

`tests/docs/check_docs.py` compiles the examples in the docs, and checks their links and pictures. It takes a build folder of the tests. `docs/samples` is the program that draws the pictures.

```
cmake -S tests -B tests/build && cmake --build tests/build && ctest --test-dir tests/build --output-on-failure
```
