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

For taps, swipes, pinches and the like, there are [gestures](#6.9), which do that for you.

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
| an encoder that's turned | the next one, or the one before |

**A control that has it is drawn in the theme's `focused` style, once a key's been used.** Touching something gives it the focus too, but it doesn't look any different for it, so an application with only a touch panel never sees any of this.

**While a [message_box](control_reference.md#4.20) is open, the focus stays in it.**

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

Derive from `input` for something that UIX doesn't have. `on_update()` is called at the start of each `display::update()`, and it can raise events of its own. For something with keys, derive from `key_source`, which has the repeating and the focus. For a knob that turns and can be pressed, there's [`encoder_input`](#6.11).

<a name="6.9"></a>

## 6.9 Gestures

A `gesture_recognizer` makes gestures out of a control's events. Add the ones that you want, and give it everything that the control's handler gets:

```cpp
static uix::gesture_recognizer gestures(picture);
static uix::tap_gesture tap;
static uix::swipe_gesture swipe;
tap.on_gesture_callback([](const uix::tap_gesture& g, void*) {
    if (g.taps() != 2) return false;                  // only a double tap
    show_menu(g.location());
    return true;                                      // it's been handled
});
swipe.on_gesture_callback([](const uix::swipe_gesture& g, void*) {
    if (abs(g.movement().x) < abs(g.movement().y)) return false;
    if (g.movement().x < 0) next_picture();
    else previous_picture();
    return true;
});
gestures.add(tap);
gestures.add(swipe);
picture.touchable(true);                              // (an image_box lets touches through, to begin with)
picture.on_event_callback([](const uix::event& e, uix::control_base&, void*) { return gestures.process(e); });
```

In a control of your own, make them members, and call `process()` from [`on_event()`](custom_controls.md#8.4).

| gesture | what it is | what it has |
| --- | --- | --- |
| `tap_gesture` | One finger that comes down and goes up in the same place. | `taps()`, which counts the ones that are soon after each other. `interval()` is how soon: 300 milliseconds |
| `long_press_gesture` | One finger that's held still. If it's handled, there's no click after it. | `delay()`, which is 500 milliseconds, or what its constructor's given |
| `swipe_gesture` | One finger that goes `UIX_SWIPE_DISTANCE` pixels (40) or more, and is lifted within half a second. | `movement()` |
| `pinch_gesture` | Two fingers that move apart, together, or both the same way. | `scale()`, `movement()` and `phase()` |

They all have the `location()`, in the *control's* coordinates, and the `time()`. A pinch's location is half way between the fingers.

**A tap is sent at once**, and not after waiting to see if there's another. So before each double tap there's a tap, with a `taps()` of 1.

**A pinch goes on for a while**, so it's sent many times. `phase()` is `began`, then `changed` each time that a finger moves, and then `ended`, or `canceled` if it was taken away. `scale()` is from when it began: 2 is twice as far apart. So keep what you had then, and work from that:

```cpp
static uix::gesture_recognizer gestures(title);
static uix::pinch_gesture pinch;
pinch.on_gesture_callback([](const uix::pinch_gesture& g, void*) {
    static int32_t began;
    if (g.phase() == uix::gesture_phase::began) began = title.actual_font_size().raw;
    else if (g.phase() == uix::gesture_phase::changed) title.font_size(uix::fixed24_8::from_raw(began * g.scale().raw / 256));
    return true;
});
gestures.add(pinch);
title.touchable(true);
title.on_event_callback([](const uix::event& e, uix::control_base&, void*) { return gestures.process(e); });
```

**They work along with scrolling.** One finger scrolls as it always does, and there's no tap or swipe from it then. When a second comes down, a pinch takes both, and nothing scrolls until they've been lifted.

**On a panel,** the gestures are for all that's in it. So a tap on a button is a tap on the panel as well, unless the button's handler has returned `true` for the click.

**The last that was added is asked first.** If it's handled something, the others don't get it. So to have a tap at the edge mean something else, add another `tap_gesture`, and return `false` from it for the ones that aren't at the edge.

A gesture and its recognizer have to outlive their use, as [everything does](architecture.md#1.4). A gesture that's destroyed takes itself out.

<a name="6.10"></a>

## 6.10 Writing a gesture

The four above have nothing that yours can't. Derive from `gesture_of`, with your class as its argument, and override what you need to hear of. This one is two fingers that come down, and go up again without having moved:

```cpp
class two_finger_tap : public uix::gesture_of<two_finger_tap> {
    bool m_ready = false;

   protected:
    bool on_press(const uix::gesture_contact&) override {
        m_ready = contacts() == 2;
        return false;                                 // it may be somebody else's yet
    }
    bool on_move(const uix::gesture_contact& c, uint32_t) override {
        if (c.moved) m_ready = false;
        return false;
    }
    bool on_release(const uix::gesture_contact& c, uint32_t now) override {
        if (!m_ready) return false;
        m_ready = false;
        at(c.location, now);                          // for location() and time()
        return send();                                // calls the callback, and returns what it did
    }
    void on_reset() override { m_ready = false; }
};

void setup_undo(uix::gesture_recognizer& gestures) {
    static two_finger_tap undo;
    undo.on_gesture_callback([](const two_finger_tap&, void*) {
        undo_last();
        return true;
    });
    gestures.add(undo);
}
```

The callback is given your class, so whatever else there is to know about the gesture can be a member of it, with a getter.

| override | when it's called |
| --- | --- |
| `on_press(c)` | A finger came down. It's in `contacts()` already. |
| `on_move(c, now)` | One moved. |
| `on_release(c, now)` | One was lifted. It's in `contacts()` until after this. |
| `on_cancel(c, now)` | One was taken away. If that's because something's begun to scroll by it, it's still in `contacts()`, and can be claimed. |
| `on_click(location, now)` | The control was clicked. It's after the last `on_release()`. |
| `on_time(now)` | Before each frame, while `wants_time()` returns `true`. |
| `on_reset()` | What's happening is another gesture's. Forget what was half done. |

They return `true` if it's been handled. **Then the gestures after this one get an `on_reset()` in place of it**, so anything that you keep between calls has to be put back there.

- **`contacts()`** is how many fingers are down, and `contact(index)` is one of them, in the order that they came down. A `gesture_contact` has where it came down and where it is, in the *display's* coordinates, when it came down, and whether it's `moved`.
- **`claim()`** takes the fingers, once you're sure. Nothing scrolls or clicks by them after that, and no other gesture hears of them, until they've all been lifted. A pinch does it as soon as there are two. So a control can have a pinch or the one above, but not both.
- **`wants_time()`** is for gestures that wait. While it's `true`, [`display::state()`](display.md#2.4) is never `idle`, so only return it when there's something to wait for.

Don't add or remove gestures in a gesture's callback.

<a name="6.11"></a>

## 6.11 Encoders

An encoder is a knob that turns without an end, and can be pressed. **All of an application can be used with only that.** An `encoder_input` asks how far it's been turned, and whether it's down:

```cpp
static uix::encoder_input wheel([](uix::encoder_data& data, void*) {
    data.turned = clicks_turned();                    // since the last time. More than 0 is clockwise
    data.pressed = wheel_is_down();
});
disp.add(wheel);
```

Reading the pins is your driver's job. It's best done with a counter in the hardware or an interrupt, as `update()` can be too seldom to see every click.

![A slider over two buttons. Turned once, the slider has a yellow outline. Pressed, it's blue, as it's being edited. Turned again, its value is higher](images/encoders.png)

| | |
| --- | --- |
| turning it | It moves the focus to the next control, or the one before. |
| pressing it | It presses what has the focus: a button, a switch, a check box. |
| pressing it on something with a value | It begins to *edit* that. Then turning changes the value, and another press leaves off. |
| holding it | It goes back. It leaves off editing, or else it's `key_code::escape`, which closes a drop-down or a message box. Your handler on the root panel hears of it otherwise, and could go back a screen. |

Two buttons and a third do as well as a knob: `turned` is 1 for one of them and -1 for the other, when they go down.

**What's being edited is drawn in the theme's `pressed` style.** Sliders, knobs, spin boxes, rollers, lists, tabs, tile views and text boxes on several lines are edited. A drop-down opens with its list being edited already, so it's a press, a turn and a press.

- **There's nothing to type with.** A `text_box` can be read with an encoder, and not written in.
- **A press is sent when it's let go of**, as until then it could be to hold it. `hold_delay()` is how long that is: 600 milliseconds. With 0, holding it means nothing and a press is sent at once.
- **For big ranges,** a slider's `step()` is how far a click goes. Or use a [spin_box](control_reference.md#4.18), which goes by digits.

`editing()` says whether a control's being edited, and begins or ends it from code. It ends by itself when the focus moves, and when the display's touched, as both can be used together:

```cpp
volume.editing(true);                                 // it gets the focus, and the encoder changes it
if (volume.editing()) title.text("Volume");
```

[→ Scrolling](scrolling.md)

[← Themes](themes.md)
