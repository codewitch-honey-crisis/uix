#### [← Back to index](index.md)

<a name="6"></a>

# 6. Events and input

<a name="6.1"></a>

## 6.1 Handling events

Each control has one handler, and a `void*` for whatever it needs:

```cpp
main_panel.on_event_callback([](const uix::event& e, uix::control_base& sender, void* state) {
    if (e.type != uix::event_type::click) return false;
    if (e.target == &ok) save_settings();
    return true;                                      // it's been handled
}, nullptr);
```

**An event goes to the control, and then to each one that it's in**, until a handler returns `true`. So one handler on a panel can serve everything in it: `e.target` is the control that it happened to, and `sender` is the one that the handler was given to.

| event | when |
| --- | --- |
| `press` | Something came down on it. |
| `move` | That moved. It can be outside of the control now, and it still belongs to it. |
| `release` | It was lifted, inside the control or not. |
| `cancel` | It was taken away: by a panel that's begun to scroll, or because the control was hidden, disabled or taken off the display. There's no `release` or `click` after it. |
| `click` | It was lifted inside of the control. Sliding off and back on again still counts. |
| `value_changed` | The user changed its value. |
| `enter`, `leave` | [A mouse](#6.4) came over it, or went off it. |
| `focus`, `blur` | It got [the focus](#6.5), or lost it. |
| `key_press`, `key_release` | [A key](#6.6) went down, or came up. |

An `event` also has the `time`, and the `device` that it's from. From a touch panel or a mouse it has the `contact`, the `pointer` and the `location`, in the *display's* coordinates, and from a keyboard or a joypad the `key`, its `modifiers`, the `character` and whether it's a `repeat`.

So a panel's handler can look after a whole page:

```cpp
main_panel.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type == uix::event_type::value_changed && e.target == &volume) level.value(volume.value());
    else if (e.type == uix::event_type::value_changed && e.target == &wifi) connect();
    else if (e.type == uix::event_type::click && e.target == &ok) save_settings();
    else return false;                                // it's none of those, so somebody else may want it
    return true;
});
```

A class of yours can have its handler as a member. Give it `this`, and get it back from the `void*`. [The examples](examples.md) are all made that way.

**Only return `true` for what you've handled.** A handler on the root panel that returns it for everything also takes the keys that would have moved the focus.

**A handler can move, hide, add and remove controls**, and change the display's root. It mustn't destroy the control that the event's for, or anything that it's in.

A disabled control's handler doesn't hear of anything but a `cancel`, a `blur` and a `leave`.

<a name="6.2"></a>

## 6.2 A touch panel

A `pointer_input` calls you each `update()`, to ask what's touching:

```cpp
static uix::pointer_input touch([](uix::pointer_data& data, void*) {
    uint16_t x, y;
    if (read_touch(&x, &y)) data.add(x, y);           // once for each finger
});
disp.add(touch);
```

The callback must not wait.

- **Numbers.** If your controller has a number for each finger, give it as the third argument. Without one, a point is taken to be whichever was nearest the last time.
- **Queued reports.** If there's another report waiting, set `data.more`, and it's asked again at once. A quick tap isn't lost in a slow frame then.
- **Fingers that come and go.** Some controllers (an FT6x36) lose sight of a finger that's still there. `release_delay(30)` waits 30 milliseconds before it believes them.

<a name="6.3"></a>

## 6.3 Contacts

Each finger is a *contact*. **It belongs to the control that it came down on until it's lifted**, wherever it goes, and each is on its own. So two fingers can hold two buttons, or be on the same control. There can be 10 of them, or as many as [`UIX_CONTACTS`](configuration.md) says.

`event::contact` says which one an event is about. A control that uses several asks the pointer for the rest:

```cpp
if (e.pointer != nullptr && e.pointer->count(*e.target) == 2) pinch(e);
```

<a name="6.4"></a>

## 6.4 A mouse

A mouse is a `pointer_input` too. It adds a point while its button's down, as a finger does. The difference is that it's somewhere when it isn't, and **that's what `hover()` says**:

```cpp
static uix::pointer_input mouse([](uix::pointer_data& data, void*) {
    int x, y;
    bool button;
    if (!read_mouse(&x, &y, &button)) return;         // there isn't one, or it's off the display
    data.hover(x, y);                                 // each time, whether a button's down or not
    if (button) data.add(x, y);
});
disp.add(mouse);
```

What it's over is drawn in the theme's `hovered` style, and gets an `enter`, and a `leave` when it goes. `hovered()` says whether a control is the one. Only the frontmost `touchable()` control is, as with a touch.

While the button's down, what was pressed keeps the mouse, and nothing else is hovered. A touch panel never calls `hover()`, so nothing there looks hovered. UIX doesn't draw a mouse pointer.

<a name="6.5"></a>

## 6.5 The focus

Keys have no place on the display, so they go to the control that has *the focus*. There's one at a time, or none.

```cpp
ok.focus();                                           // gives it the focus. false if it can't have it
if (ok.focused()) disp.focus(nullptr);                // takes it away
disp.focus_next();                                    // and disp.focus_next(true) for the one before
uix::control_base* const now = disp.focused();
```

A control can have it if it's `focusable()`, visible, enabled and on a display. Giving it to something in a panel that's scrolled away scrolls to it. It's lost when the control is hidden, disabled or taken out, or another root is shown.

**It moves by itself** when a key goes down that nothing has a use for:

| key | goes to |
| --- | --- |
| tab, a joypad's right shoulder | the next one, in the order that they're drawn in, and round again after the last |
| shift and tab, a joypad's left shoulder | the one before |
| an arrow, a joypad's pad or left stick | the nearest one that way |

**A control that has it is drawn in the theme's `focused` style, once a key's been used.** Touching something gives it the focus too, but it doesn't look any different for it, so an application with only a touch panel never sees any of this.

![Three buttons and a switch. After a touch, nothing's marked. After tab, the first has a yellow outline. After right and then down, the switch has it](images/focus.png)

<a name="6.6"></a>

## 6.6 Keyboards

A `key_input` calls you each `update()`, to ask which keys have gone down or come up since the last time:

```cpp
static uix::key_input keys([](uix::key_data& data, void*) {
    int code;
    bool down;
    if (!next_key(&code, &down)) return;              // your keyboard, or a few buttons
    if (code >= ' ' && down) data.type(uint32_t(code));                             // it types something
    else if (code >= ' ') data.release(uix::key_code::character, uint32_t(code));
    else if (down) data.press(uix::key_code::enter);
    else data.release(uix::key_code::enter);
    data.more = true;                                 // ask again: there may be another
});
disp.add(keys);
```

Three buttons that are left, right and enter are a keyboard, as far as this is concerned.

The controls use the keys that you'd expect. Enter or a space presses a button and changes a switch, the arrows move sliders and go through lists, and escape closes a drop-down.

Your handlers hear of the rest, so a shortcut goes on the root panel:

```cpp
main_panel.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
    if (e.type != uix::event_type::key_press || e.character != 's' || e.modifiers != uix::modifier_control) return false;
    save_settings();
    return true;
});
```

A key that's held repeats, after half a second and then each 80 milliseconds. `repeat(delay, interval)` changes that, and `repeat(0, 0)` stops it, for a keyboard that does it itself.

A [text_box](control_reference.md#4.14) and a [console](control_reference.md#4.16) are for typing in, and there's a [keyboard](control_reference.md#4.15) for a display with nothing else to type with. A control of your own can use `event::character`, which is Unicode.

<a name="6.7"></a>

## 6.7 Joypads

A `joypad_input` asks what's held, as a touch panel does:

```cpp
static uix::joypad_input pad([](uix::joypad_data& data, void*) {
    if (left_is_down()) data.buttons |= uix::pad_left;
    if (a_is_down()) data.buttons |= uix::pad_a;
    data.axes[0] = stick_x();                         // from -32767 to 32767
    data.axes[1] = stick_y();
});
disp.add(pad);
```

**Its buttons are keys**, so whatever can be used with a keyboard can be used with one of these:

| | is |
| --- | --- |
| the directional pad, the left stick | the arrows |
| A | `key_code::enter` |
| B | `key_code::escape` |
| the shoulders | `key_code::previous` and `key_code::next` |
| X, Y, the triggers, the sticks pressed, start and select | `key_code::pad_x` and so on, which are for your handlers |

For a game, ask it what's held, from your loop or a [ticker](custom_controls.md#8.6):

```cpp
if (pad.down(uix::pad_a)) jump();
steer(pad.axis(0));
```

<a name="6.8"></a>

## 6.8 Other devices

Derive from `input` for something that UIX doesn't have. `on_update()` is called at the start of each `display::update()`, and it can raise events of its own. For something with keys, derive from `key_source`, which has the repeating and the focus. Encoders aren't in yet, but one that's read as left, right and enter works as a `key_input`.

[→ Scrolling](scrolling.md)

[← Themes](themes.md)
