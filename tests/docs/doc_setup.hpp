// What the examples in the docs take to be there: see "About these docs" in docs/index.md, and check_docs.py
#include <algorithm>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <gfx.hpp>
#include <uix.hpp>

bool read_touch(uint16_t* out_x, uint16_t* out_y);
void start_transfer(const uix::rect16& bounds, void* data);
void send_and_wait(const uix::rect16& bounds, void* data);
bool transfer_is_done();
bool read_mouse(int* out_x, int* out_y, bool* out_button);
bool next_key(int* out_code, bool* out_down);
bool left_is_down();
bool a_is_down();
int16_t clicks_turned();
bool wheel_is_down();
int16_t stick_x();
int16_t stick_y();
void jump();
void steer(int16_t by);
void sleep_a_little();
void save_settings();
void connect();
void report(int32_t average, int32_t last);
void pinch(const uix::event& e);
void show_menu(uix::spoint16 at);
void next_picture();
void previous_picture();
void undo_last();
void send_to_serial(const uint8_t* data, size_t size);

namespace given {
using display_type = uix::display<gfx::rgb_pixel<16, gfx::endian::big>>;
using surface_type = display_type::surface_type;
extern display_type disp;
extern uix::panel<surface_type> main_panel, settings_panel, header, tall;
extern uix::scroll_panel<surface_type> scroller;
extern uix::label<surface_type> title;
extern uix::button<surface_type> ok;
extern uix::slider<surface_type> volume;
extern uix::switch_control<surface_type> wifi;
extern uix::progress_bar<surface_type> level;
extern uix::pointer_input touch;
extern gfx::font_glyph_cache glyphs;
extern uint8_t buffer1[320 * 24 * 2], buffer2[320 * 24 * 2];
extern uix::image_box<surface_type> picture;
extern uix::painter<surface_type> dial;
extern uix::graph<surface_type> usage;
extern uix::gauge<surface_type> speed;
extern uix::icon_box<surface_type> logo;
extern uix::panel<surface_type> logo_back;
extern const gfx::const_bitmap<gfx::alpha_pixel<4>> logo_bitmap, bell_bitmap;
extern const gfx::bitmap<gfx::rgb_pixel<16>> wood_bitmap;
extern uix::joypad_input pad;
extern uix::qr_code<surface_type> link;
extern uix::barcode<surface_type> product;
extern uix::list<surface_type> list1;
extern uix::drop_down<surface_type> theme_choice;
extern uix::text_box<surface_type> name_box, notes_box;
extern const gfx::font& face;
extern gfx::vector_image photo_image;
extern gfx::allocator psram;
// (it's in examples.md, and used there too)
class thermostat {
   public:
    thermostat(display_type& disp, const gfx::font& face);
};
}  // namespace given
