#### [← Back to index](index.md)

<a name="3"></a>

# 3. Controls and panels

This is what all controls have in common. [The next page](control_reference.md) has each kind.

<a name="3.1"></a>

## 3.1 Bounds

`bounds()` is where a control is, *in the panel that it's in*. (0, 0) is that panel's top left.

```cpp
title.bounds({10, 10, 109, 39});                                   // x1, y1, x2, y2: 100 by 30
title.bounds(uix::srect16(uix::spoint16(10, 10), uix::ssize16(100, 30)));   // the same
const uix::ssize16 size = title.dimensions();
```

As everywhere in GFX, x2 and y2 are the last pixels that are *in* it.

```cpp
static uix::panel<surface_type> inner;
inner.bounds({60, 50, 299, 159});                                  // in the root
ok.bounds({40, 30, 159, 79});                                      // in inner, so at (100, 80) on the display
inner.controls({&ok});
main_panel.controls({&inner});
```

![A panel at (60, 50) in the root, with a button at (40, 30) in the panel. Another button goes past the panel's edges, and is cut off there](images/bounds.png)

So to move a panel and all that's in it, move the panel.

A new control has no size, so it isn't seen until it's given one. A control is cut off at its panel's edges, whatever it draws.

To turn a place on the display into a control's own coordinates, as in an event handler, use `to_local()`.

<a name="3.2"></a>

## 3.2 Showing, enabling and touching

| | |
| --- | --- |
| `visible(false)` | It isn't drawn, and it can't be touched. It keeps its place in the panel. |
| `enabled(false)` | It's drawn in the theme's disabled colors, and so is everything in it. It still *takes* touches, and does nothing with them, so that they don't go to what's behind it. |
| `touchable(false)` | It's drawn as usual, and touches go through it. Labels, pictures and gauges begin this way, so that a button with a label on it is all one button. |
| `focusable(true)` | It can have [the focus](input.md#6.5), which is what keys go to. Buttons, sliders, knobs, switches, lists and drop-downs begin this way. |

The first three count for what's in a panel as well, except that what's in one that isn't `touchable()` can still be touched.

<a name="3.3"></a>

## 3.3 Panels

A panel has other controls in it. It's a control itself, so panels go in panels, as deep as you like.

`controls()` with a list sets what's in one. **The order is what's in front:** the first is at the back.

```cpp
main_panel.controls({&header, &list1, &ok});
```

The array is only read there, so a temporary one is fine.

A panel paints its `background()`, and then its controls. It's a color, or [a gradient or a texture](themes.md#5.4), and it's transparent to begin with. Give the root panel a solid one, as then the display's own [background color](architecture.md#1.7) needn't be drawn under it.

```cpp
main_panel.background(uix::uix_pixel(16, 18, 22, 255));
```

**`framed(true)` draws it as a box**, in its theme's style: with a border, round corners and a shadow, if the theme has them. That makes a card. What's in it is only cut off at its edges, and not at its round corners, so leave a little room there.

```cpp
static uix::control_theme card_theme = uix::light_theme;
card_theme.normal.background = uix::uix_pixel(255, 255, 255, 255);
card_theme.normal.border_width = 0;
card_theme.normal.radius = 14;
card_theme.normal.shadow_color = uix::uix_pixel(20, 40, 80, 80);
card_theme.normal.shadow = uix::shadow_style({0, 4}, 10);

static uix::panel<surface_type> card;
card.framed(true);
card.theme(&card_theme);                                           // what's in it has this one too, unless it has its own
card.controls({&title});
```

![Three panels: one with only a background, one that's framed in the light theme, and one that's framed in the theme above, which is white with round corners and a shadow](images/frames.png)

<a name="3.4"></a>

## 3.4 The controls in a panel

`controls()` without a list is a container that you can go over and change. It's meant to feel like one of the standard library's, without needing it:

```cpp
for (auto& c : main_panel.controls()) c.enabled(false);     // each is a control&

main_panel.controls().push_back(ok);                        // in front of the others
main_panel.controls().push_front(header);                   // behind them
main_panel.controls().remove(ok);
const size_t n = main_panel.controls().size();              // (it's kept, not counted)
```

| member | |
| --- | --- |
| `begin()` `end()` `cbegin()` `cend()` | iterators, from the back to the front. They only go forward |
| `size()` `empty()` | |
| `front()` `back()` | the ends of the *list*. **`front()` is the first, which is the one drawn at the back**, as the names are the standard library's |
| `push_back(c)` `push_front(c)` | puts a control in, last or first |
| `insert(position, c)` | puts a control just behind another. It returns an iterator at it, or `end()` if it couldn't go in |
| `erase(position)` | takes one out, and returns an iterator at the next |
| `remove(c)` | takes one out, if it's in there |
| `clear()` | takes them all out |

There are three differences from a `std::list`, as **it holds references and you own the controls**:

- Putting a control in takes it out of wherever it was. If that's the same panel, it moves: `push_back()` brings a control that's in there already to the front.
- Taking one out doesn't destroy it.
- A panel can't be put in itself, or in something that's in it. Then nothing happens.

To take some out as you go, use what `erase()` returns, as an iterator is no good once its control is out:

```cpp
auto all = main_panel.controls();
for (auto i = all.begin(); i != all.end();) {
    if (!i->visible()) i = all.erase(i);
    else ++i;
}
```

With the standard library there, they work with its algorithms:

```cpp
const auto all = main_panel.controls();
const auto shown = std::count_if(all.begin(), all.end(), [](const auto& c) { return c.visible(); });
```

A `const` panel's `controls()` is read-only. The order can be changed at any time, and in event handlers, but not in an `on_paint()`.

Other things that hold several of something can be gone over the same way: a [graph](control_reference.md#4.9)'s `lines()`, the samples in a `graph_line`, and a [list](control_reference.md#4.11)'s `items()`.

<a name="3.5"></a>

## 3.5 Up the tree

From any control, `parent()` is what it's in, and `display()` is the display that it's on, or null if it isn't on one.

`control_at()` is what a touch at a place would go to: the frontmost `touchable()` control there.

[→ Control reference](control_reference.md)

[← The display](display.md)
