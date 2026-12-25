# uix notes

The plan is `../uix 2.0 plan.md`, and the history is in `../NOTES.md`.

## Docs

`docs/` has a page for each topic, made like gfx's. `tests/docs/check_docs.py` compiles every example in them, so run it when the API changes. It also checks that each picture is there and is used.

- **The pictures** are drawn by `docs/samples`, with uix itself. Run it again when how a control looks changes: `cmake -S docs/samples -B docs/samples/build && cmake --build docs/samples/build && docs/samples/build/uix_doc_samples`. There's one function for each picture.
- **The whole examples** in `examples.md` are `docs/samples/examples.hpp`, word for word, and `check_docs.py` complains if they aren't. Change both.
- **The logo** is `logo.svg`, and it's kept to what gfx reads: the `pictures_and_icons` picture draws it with `skip_unreadable(false)`. The letters are strokes, so there's no font. `logo.png` and `logo.webp` were drawn from it with gfx, at twice its size.
- `cover()`, `placed()` and `paint_controls()` are explained in section 8.5, with an example of each way to override a panel's `on_paint()`. The doc comments have the short version. If the names still aren't clear after that, it's the names that need changing.
- The website is `../uix_web`, which reads these pages from GitHub (`DOCS_ROOT` in its `src/docs/DocPage.jsx`), so they show there once they're pushed.

## Where the docs weren't clear

What the user's review of Dec 24 took to be missing, and wasn't. Each is somewhere that the docs let a reader down, so each has been rewritten. If another one of these comes up, it's the page that needs work.

| what the review asked for | what there was | where it's said now |
| --- | --- | --- |
| text that runs top to bottom | `text_orientation::vertical_down`. The reference only named `vertical_up` | 4.1 names all three, and says how it differs from `uix_orientation` |
| `milliseconds()` on Windows and POSIX | `steady_clock`, since it was written. The docs and the doc comment only listed the boards | 2.9 has a table |
| `flush_complete()` in the first example | only a comment at the end of a line | the example calls it, in bold, and 2.3 says what happens without it |
| swapping whole screens | `display.root()`. "Screen" was only in 1.1, and nobody looks there | 2.6 is called "The root panel, and changing screens", with an example, and the migrating page links to it |
| a thread for each display | it worked, and 1.6 was called "One thread" | 1.6 says what each needs of its own. There's a test for it |
| what the background is, and what alpha means | not explained. **And there was a bug behind the question:** with a root panel that could be seen through, what was in the buffer showed | 1.7, and `display::background_color()` |
| lines of different lengths | allowed, but each was stretched to the graph's width, so they scrolled at different speeds | 4.9, and they share a scale now |
| 8.6, things that move | an example with no words, that never started its ticker | 8.6 has the three steps and three examples |
| a logo on a QR code | nothing about it. It's only error correction, so there's no feature | 4.10, with sizes that were tried |

Two of the docs' own examples were wrong: `items({"Red", "Green"})` kept a pointer to an array that was gone by the next line. That doesn't compile any more.
