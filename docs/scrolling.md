#### [← Back to index](index.md)

<a name="7"></a>

# 7. Scrolling

<a name="7.1"></a>

## 7.1 scroll_panel

It's a panel, and it scrolls when what's in it is bigger than it is.

```cpp
scroller.bounds({0, 0, 319, 239});
tall.bounds({0, 0, 319, 899});
scroller.controls({&tall});
scroller.margin(8);                                   // space after the last of what's in it
```

What's in it has coordinates that begin at its top left *when it isn't scrolled*, and **scrolling doesn't change anything's `bounds()`**. You never have to work out where something has got to.

`scroll_ways(across, down)` keeps it to one way. It's both to begin with.

![A panel of buttons: as it begins, scrolled halfway with a bar at its side, and pulled past its end, where there's a gap under the last button](images/scrolling.png)

It's often a column of things, so put them there in a loop:

```cpp
static uix::button<surface_type> rows[6];
static const char* const names[] = {"One", "Two", "Three", "Four", "Five", "Six"};
for (int i = 0; i < 6; ++i) {
    rows[i].font(face);
    rows[i].font_size(18);
    rows[i].text(names[i]);
    rows[i].bounds(uix::srect16(uix::spoint16(10, int16_t(8 + i * 60)), uix::ssize16(136, 52)));
    scroller.controls().push_back(rows[i]);
}
scroller.scroll_ways(false, true);                    // only down
scroller.margin(8);
```

If it's only text, and there's a lot of it, use a [list](control_reference.md#4.11), as that has no control for each row.

<a name="7.2"></a>

## 7.2 How it feels

It follows the finger, goes on when it's let go of, slowing by a tenth every 33 milliseconds, and pulls past its ends and springs back. It goes by the clock, so it covers the same ground at 10 frames a second as at 60.

- **A finger on a button in it presses that.** Once it's moved `UIX_SCROLL_DISTANCE` pixels (10) it's scrolling, and the button gets a `cancel`.
- **A slider or a knob keeps the finger**, if it's going the slider's way.
- **In a panel inside another,** the inner one scrolls if it has somewhere to go, and otherwise the outer one does.
- **Touching it while it's going** stops it, and does nothing else.
- **A second finger** doesn't scroll it as well. If there's a [pinch](input.md#6.9) for it, that takes both.
- **With keys,** page up, page down, home and end scroll it, and it follows [the focus](input.md#6.5).

<a name="7.3"></a>

## 7.3 From code

`scroll_panel` and `list` both have these, from `scroll_area`:

| | |
| --- | --- |
| `scroll_to(x, y, smooth)` | Goes there: gradually, unless `smooth` is false. |
| `scroll_x()` `scroll_y()` | How far it's scrolled. It's less than 0, or too many, while it's pulled past an end. |
| `scroll_to(area, smooth)` | Scrolls just far enough for an area to be seen: a control's `bounds()`, say. |
| `scroll_dimensions()` | The most that it can be scrolled, across and down: how much bigger what's in it is than it is. |
| `scrolling()` | Whether it's being dragged, or is still going. |

A list also has `show(row)`, which scrolls just far enough for a row to be seen.

```cpp
scroller.scroll_to(0, 0);                             // back to the top
scroller.scroll_to(ok.bounds());                      // as far as ok, which is in it
scroller.scroll_to(0, scroller.scroll_dimensions().height, false);    // to the end, at once
list1.show(list1.selected());
```

<a name="7.4"></a>

## 7.4 What it costs

Each step draws all of the panel again. Most of the time goes there, and to sending it: an SPI panel of 320x240 at 40 MHz takes 31 milliseconds to send, however fast it's drawn. So keep what scrolls simple, give pictures a `cache_allocator()`, and give things that are solid a solid background, as then what's behind them isn't drawn.

<a name="7.5"></a>

## 7.5 Coming to rest in places

`snap(across, down)` is for a row of cards, or anything else where stopping halfway looks wrong. It's how far apart the places are, in pixels, and 0 is for anywhere:

```cpp
static uix::panel<surface_type> cards[6];
for (int i = 0; i < 6; ++i) {
    cards[i].framed(true);
    cards[i].bounds(uix::srect16(uix::spoint16(int16_t(i * 160), 10), uix::ssize16(150, 120)));
    scroller.controls().push_back(cards[i]);
}
scroller.scroll_ways(true, false);
scroller.snap(160, 0);                                // at each card's left
```

It follows the finger as ever, and goes to the nearest of them once it's let go of: a flick goes as far as it would have, and a little more or less. Its end is a place to rest too. What's moved to by [the focus](input.md#6.5) is kept to them as well, and `scroll_to(x, y)` isn't.

A list takes `snap(0, list1.row_height())`, to have no row cut off at the top.

For pages as big as the display, use a [tile_view or a tab_view](control_reference.md#4.21), which go one at a time. They, and the [roller](control_reference.md#4.19), are made with `settle()`, which your own `scroll_area` can override: it's given where it would stop, and says where it's to.

[→ Writing a control](custom_controls.md)

[← Events and input](input.md)
