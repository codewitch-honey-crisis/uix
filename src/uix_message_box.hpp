#ifndef UIX_MESSAGE_BOX_HPP
#define UIX_MESSAGE_BOX_HPP
/// @file uix_message_box.hpp
/// Questions that have to be answered.
#include "uix_button.hpp"
#include "uix_scroll.hpp"

namespace uix {
/// @brief Something to say or to ask, over everything else, with up to three buttons to answer with. Nothing under it can be used until
/// it's been closed.
///
///     static const char* const answers[] = {"Cancel", "Delete"};
///     ask.font(face);
///     ask.title("Delete it?");
///     ask.text("There's no getting it back.");
///     ask.buttons(answers);
///     ask.on_event_callback([](const uix::event& e, uix::control_base&, void*) {
///         if (e.type != uix::event_type::value_changed) return false;
///         if (ask.answer() == 1) delete_it();
///         return true;
///     });
///     ask.open(disp);
///
/// **An answer closes it, and then sends value_changed** to the handler that's given to the box itself. Escape does too, and then answer()
/// is -1. It's in nothing by then, so no panel hears of it.
///
/// It gets the focus when it opens, and keeps it. When it's closed, what had the focus before has it again.
///
/// What's behind it is its background(), which is the whole display's: a black that's half seen through, to begin with.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class message_box final : public panel<SurfaceType> {
   public:
    /// @brief The most buttons.
    static constexpr size_t capacity = 3;

   private:
    panel<SurfaceType> m_box;
    label<SurfaceType> m_title, m_text;
    scroll_panel<SurfaceType> m_scroll;
    button<SurfaceType> m_buttons[capacity];
    const control_base* m_before;  // what had the focus. It's only looked for
    size_t m_count;
    fixed24_8 m_font_size;
    int16_t m_width;
    int8_t m_answer;
    bool m_escapes, m_arranging;

    void arrange() {
        const int w = this->dimensions().width, h = this->dimensions().height;
        if (w < 1 || h < 1 || m_arranging) return;
        m_arranging = true;
        const int size = int(m_font_size.raw >> 8), pad = size * 3 / 4;
        int wide = m_width > 0 ? m_width : w * 4 / 5 > size * 20 ? size * 20 : w * 4 / 5;
        if (wide > w) wide = w;
        const int inside = wide - pad * 2, high = m_count != 0 ? size * 2 + 4 : 0;
        if (inside < 8) {
            m_arranging = false;
            return;
        }
        // as high as its text, if there's room for that
        const auto room_for = [&](label<SurfaceType>& l, int across) {
            if (l.text() == nullptr || l.font() == nullptr || *l.text() == 0) return 0;
            l.bounds(srect16(0, 0, int16_t(across - 1), 8191));
            return int(l.text_dimensions().height) + size / 4;
        };
        const int title = room_for(m_title, inside);
        int text = room_for(m_text, inside);
        const int rest = pad + title + (title != 0 && text != 0 ? pad / 2 : 0) + (high != 0 ? pad + high : 0) + pad;
        const int shown = rest + text > h ? (h - rest < 0 ? 0 : h - rest) : text;
        // (with the bar beside it, if it scrolls)
        if (shown < text) text = room_for(m_text, inside - 8);
        const int all = rest + shown > h ? h : rest + shown, x = (w - wide) / 2, top = (h - all) / 2;
        m_box.bounds(srect16(int16_t(x), int16_t(top), int16_t(x + wide - 1), int16_t(top + all - 1)));
        int y = pad;
        m_title.bounds(srect16(int16_t(pad), int16_t(y), int16_t(pad + inside - 1), int16_t(y + title - 1)));
        y += title + (title != 0 && text != 0 ? pad / 2 : 0);
        m_scroll.bounds(srect16(int16_t(pad), int16_t(y), int16_t(pad + inside - 1), int16_t(y + shown - 1)));
        m_text.bounds(srect16(0, 0, int16_t((shown < text ? inside - 8 : inside) - 1), int16_t(text - 1)));
        m_scroll.scroll_to(0, 0, false);
        y = all - pad - high;
        const int n = int(m_count), gap = pad / 2;
        for (int i = 0; i < int(capacity); ++i) {
            m_buttons[i].visible(i < n);
            if (i >= n) continue;
            // (from where each begins, so that what doesn't divide isn't left at the end)
            const int x1 = (inside + gap) * i / n, x2 = (inside + gap) * (i + 1) / n - gap - 1;
            m_buttons[i].bounds(srect16(int16_t(pad + x1), int16_t(y), int16_t(pad + x2), int16_t(y + high - 1)));
        }
        m_arranging = false;
    }
    void finish(int answer, const event& e) {
        m_answer = int8_t(answer);
        event changed = e;
        changed.type = event_type::value_changed;
        changed.target = this;
        // (first, as the handler may open it again)
        close();
        (void)this->raise(changed);
    }

   protected:
    bool modal() const override { return true; }
    bool holds(bool) const override { return true; }
    void on_resize() override { arrange(); }
    bool on_event(const event& e) override {
        if (!is_open()) return false;
        if (e.type == event_type::click)
            for (size_t i = 0; i < m_count; ++i)
                if (e.target == &m_buttons[i]) {
                    finish(int(i), e);
                    return true;
                }
        if (e.type == event_type::key_press) {
            if (e.key == key_code::escape) {
                if (m_escapes && !e.repeat) finish(-1, e);
                return true;
            }
            // up and down are for the text, as the buttons are all side by side
            const int page = m_scroll.dimensions().height * 7 / 8, line = int(m_font_size.raw >> 8) * 2;
            const int by = e.key == key_code::up ? -line : e.key == key_code::down ? line : e.key == key_code::page_up ? -page : e.key == key_code::page_down ? page : 0;
            if (by != 0) m_scroll.scroll_to(0, m_scroll.scroll_y() + by);
            return by != 0;
        }
        return e.type != event_type::key_release;
    }

   public:
    /// @brief One with nothing in it, and no buttons.
    message_box() : m_before(nullptr), m_count(0), m_font_size(16), m_width(0), m_answer(-1), m_escapes(true), m_arranging(false) {
        this->background(uix_pixel(0, 0, 0, 128));
        m_box.framed(true);
        m_title.text_justify(uix::text_justify::top_left);
        m_text.text_justify(uix::text_justify::top_left);
        m_title.text_wrap(uix::text_wrap::word);
        m_text.text_wrap(uix::text_wrap::word);
        m_scroll.scroll_ways(false, true);
        m_scroll.controls().push_back(m_text);
        m_box.controls().push_back(m_title);
        m_box.controls().push_back(m_scroll);
        for (button<SurfaceType>& b : m_buttons) {
            b.visible(false);
            m_box.controls().push_back(b);
        }
        panel<SurfaceType>::controls().push_back(m_box);
        font_size(16);
    }
    /// @brief The title.
    /// @return the text, or null
    const char* title() const { return m_title.text(); }
    /// @brief Sets the title.
    /// @param value the text, in UTF-8, or null for none. **It isn't copied**
    void title(const char* value) {
        m_title.text(value);
        arrange();
    }
    /// @brief The text under the title.
    /// @return the text, or null
    const char* text() const { return m_text.text(); }
    /// @brief Sets the text under the title. Long lines are broken, and it scrolls if there isn't room for it all.
    /// @param value the text, in UTF-8, or null for none. **It isn't copied**
    void text(const char* value) {
        m_text.text(value);
        arrange();
    }
    /// @brief Sets the buttons, from the left. The first has the focus when it opens, so make that the one that does no harm.
    /// @param strings what's on them, in UTF-8. The array's only read here, but **the text isn't copied**
    template <size_t Count>
    void buttons(const char* const (&strings)[Count]) {
        static_assert(Count <= capacity, "there are at most 3 buttons");
        m_count = Count;
        for (size_t i = 0; i < Count; ++i) m_buttons[i].text(strings[i]);
        arrange();
    }
    /// @brief One of its buttons, to give it a theme of its own, say, or an icon. uix places it, and hears of its clicks.
    /// @param index which one, from 0 to 2
    /// @return the button
    button<SurfaceType>& button_at(size_t index) { return m_buttons[index < capacity ? index : capacity - 1]; }
    /// @brief Sets the font for all of it.
    /// @param value the font (it must outlive the box)
    void font(const uix::font& value) {
        m_title.font(value);
        m_text.font(value);
        for (button<SurfaceType>& b : m_buttons) b.font(value);
        arrange();
    }
    /// @brief Sets a font for the title alone: a bold one, say. Call it after font().
    /// @param value the font (it must outlive the box)
    void title_font(const uix::font& value) {
        m_title.font(value);
        arrange();
    }
    /// @brief The font's size.
    /// @return the size in pixels
    fixed24_8 font_size() const { return m_font_size; }
    /// @brief Sets the font's size: 16 to begin with. The title's a quarter more, and the spaces and the buttons go by it.
    /// @param value the size in pixels, 8 or more
    void font_size(coord value) {
        m_font_size = value.raw < 2048 ? fixed24_8(8) : fixed24_8(value);
        m_title.font_size(fixed24_8::from_raw(m_font_size.raw * 5 / 4));
        m_text.font_size(m_font_size);
        for (button<SurfaceType>& b : m_buttons) b.font_size(m_font_size);
        arrange();
    }
    /// @brief Sets how wide the box is.
    /// @param value the width in pixels, or 0 for four fifths of the display, and not more than 20 times the font's size, as it is to begin with
    void box_width(int value) {
        m_width = int16_t(value < 0 ? 0 : value);
        arrange();
    }
    /// @brief Whether escape closes it.
    /// @return true if it does
    bool escapes() const { return m_escapes; }
    /// @brief Sets whether escape closes it, as holding an encoder does: it does, to begin with. One with no buttons needs this, or close().
    /// @param value true if it does
    void escapes(bool value) { m_escapes = value; }
    /// @brief Which button it was closed with.
    /// @return the button, from 0, or -1 if it was escape, or there's been no answer yet
    int answer() const { return m_answer; }
    /// @brief Whether it's open.
    /// @return true if it is
    bool is_open() const { return this->parent() != nullptr; }
    /// @brief Shows it, over whatever's on a display.
    /// @param on the display. In an event handler, it's *sender.display()
    /// @return false if the display has no root panel
    bool open(display_base& on) {
        if (is_open()) return this->display() == &on;
        m_answer = -1;
        m_before = on.focused();
        if (!on.show_over(*this)) return false;
        arrange();
        // (if there's nothing in it to have the focus, the keys come to it anyway)
        if (m_count == 0 || !m_buttons[0].focus()) (void)on.focus(nullptr);
        return true;
    }
    /// @brief Closes it with no answer. Nothing's sent.
    void close() {
        display_base* const on = this->display();
        if (on == nullptr) return;
        this->hide_over(*this);
        (void)on->focus_again(m_before);
        m_before = nullptr;
    }

   private:
    // (what's in it is its own)
    using panel<SurfaceType>::controls;
    using panel<SurfaceType>::framed;
};
}  // namespace uix
#endif
