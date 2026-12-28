#ifndef UIX_CORE_HPP
#define UIX_CORE_HPP
/// @file uix_core.hpp
/// What the rest of uix is built on.
#include <gfx.hpp>

/// @brief The major version.
#define UIX_VERSION_MAJOR 2
/// @brief The minor version.
#define UIX_VERSION_MINOR 0
/// @brief The patch version.
#define UIX_VERSION_PATCH 0

namespace uix {
/// @brief What uix's calls return: gfx's result, so that there's one set of errors to handle.
using uix_result = gfx::gfx_result;

// gfx's types that uix takes, or that are of use in an on_paint(), so that a using namespace uix has them. They
// are gfx's own, so it's no trouble to be using namespace gfx as well

// positions
/// @brief A location (unsigned).
using point16 = gfx::point16;
/// @brief A width and height (unsigned).
using size16 = gfx::size16;
/// @brief A rectangle (unsigned).
using rect16 = gfx::rect16;
/// @brief A path over points that can be changed (unsigned).
using path16 = gfx::path16;
/// @brief A path over points that can't be changed (unsigned).
using const_path16 = gfx::const_path16;
/// @brief A path over points in PROGMEM (unsigned).
using progmem_path16 = gfx::progmem_path16;
/// @brief A location. Controls' coordinates are these.
using spoint16 = gfx::spoint16;
/// @brief A width and height.
using ssize16 = gfx::ssize16;
/// @brief A rectangle. Controls' bounds are these.
using srect16 = gfx::srect16;
/// @brief A width and height that can be more than 32767: how far something scrolls.
using ssize32 = gfx::ssize32;
/// @brief The space inside each edge of something.
using smargins16 = gfx::smargins16;
/// @brief A path over points that can be changed.
using spath16 = gfx::spath16;
/// @brief A path over points that can't be changed.
using const_spath16 = gfx::const_spath16;
/// @brief A path over points in PROGMEM.
using progmem_spath16 = gfx::progmem_spath16;
#ifndef GFX_NO_FLOATING_POINT
/// @brief A floating point location.
using pointr = gfx::pointr;
/// @brief A floating point width and height.
using sizer = gfx::sizer;
/// @brief A floating point rectangle.
using rectr = gfx::rectr;
/// @brief A floating point path over points that can be changed.
using pathr = gfx::pathr;
/// @brief A floating point path over points that can't be changed.
using const_pathr = gfx::const_pathr;
/// @brief A floating point path over points in PROGMEM.
using progmem_pathr = gfx::progmem_pathr;
#endif
/// @brief A fixed point location.
using pointfx = gfx::pointfx;
/// @brief A fixed point width and height.
using sizefx = gfx::sizefx;
/// @brief A fixed point rectangle.
using rectfx = gfx::rectfx;
/// @brief A fixed point path over points that can be changed.
using pathfx = gfx::pathfx;
/// @brief A fixed point path over points that can't be changed.
using const_pathfx = gfx::const_pathfx;
/// @brief A fixed point path over points in PROGMEM.
using progmem_pathfx = gfx::progmem_pathfx;
/// @brief Which way up a rectangle's content is.
using rect_orientation = gfx::rect_orientation;

// numbers, as the draws take them
/// @brief A fixed point number with 16 bits after the point.
using fixed16_16 = gfx::fixed16_16;
/// @brief The same, unsigned.
using ufixed16_16 = gfx::ufixed16_16;
/// @brief A fixed point number with 8 bits after the point: a coordinate, or a font size.
using fixed24_8 = gfx::fixed24_8;
/// @brief A coordinate, made from any kind of number.
using coord = gfx::coord;
/// @brief A scale or another plain number, made from any kind.
using scalar = gfx::scalar;
/// @brief An angle in degrees, made from any kind of number.
using angle = gfx::angle;
/// @brief A location, made from any kind of point.
using coord_point = gfx::coord_point;
/// @brief A point of plain numbers, made from any kind.
using scalar_point = gfx::scalar_point;
/// @brief A rectangle, made from any kind.
using coord_rect = gfx::coord_rect;
/// @brief A path, made from any kind.
using coord_path = gfx::coord_path;
/// @brief A rounded rectangle's corners.
using corner_radii = gfx::corner_radii;

// how things are drawn
/// @brief Which parts of a shape that crosses itself are inside.
using fill_rule = gfx::fill_rule;
/// @brief How a line ends.
using line_cap = gfx::line_cap;
/// @brief How lines meet.
using line_join = gfx::line_join;
/// @brief An outline's width, caps, joins and dashes.
using stroke_style = gfx::stroke_style;
/// @brief How a shadow's edge fades.
using shadow_edge = gfx::shadow_edge;
/// @brief A shadow's offset, blur and the rest.
using shadow_style = gfx::shadow_style;
/// @brief Whether a copy blends or replaces.
using copy_mode = gfx::copy_mode;
/// @brief A way of dithering.
using dither_mode = gfx::dither_mode;
/// @brief How a picture is sampled when its size changes.
using resample_mode = gfx::resample_mode;
/// @brief Quarter turns and mirroring.
using rotation = gfx::rotation;
/// @brief What a gradient does past its ends.
using spread_method = gfx::spread_method;
/// @brief A transform, in fixed point.
using matrix = gfx::matrix;
/// @brief No transform.
using identity_matrix = gfx::identity_matrix;
#ifndef GFX_NO_FLOATING_POINT
/// @brief A transform, in floating point.
using matrixr = gfx::matrixr;
/// @brief A shape made of lines and curves, in floating point.
using geometryr = gfx::geometryr;
#endif
/// @brief A shape made of lines and curves.
using geometry = gfx::geometry;

// These are templates, so they're brought in whole: an alias for one couldn't work its arguments out from what
// it's made from, as in linear_gradient(from, to, stops)
/// @brief A color to paint with.
using gfx::solid_paint;
/// @brief One of a gradient's colors, and where it is.
using gfx::gradient_stop;
/// @brief A gradient along a line.
using gfx::linear_gradient;
/// @brief A gradient out from a point.
using gfx::radial_gradient;
/// @brief A gradient around a point.
using gfx::conic_gradient;
/// @brief A bitmap to paint with.
using gfx::texture;
/// @brief Any of those, decided as the program runs.
using gfx::any_paint;

// pixels and memory
/// @brief A byte order.
using endian = gfx::endian;
/// @brief The names of pixels' channels.
using channel_name = gfx::channel_name;
/// @brief Where memory comes from.
using allocator = gfx::allocator;
/// @brief Scratch memory for draws.
using draw_cache = gfx::draw_cache;
/// @brief Rendered glyphs, kept to be drawn again.
using font_glyph_cache = gfx::font_glyph_cache;
/// @brief Scratch memory for draws, of a fixed size.
using gfx::static_draw_cache;
/// @brief Red, green and blue: most panels'.
using gfx::rgb_pixel;
/// @brief Red, green, blue and alpha.
using gfx::rgba_pixel;
/// @brief Red, green and blue of 6 bits, in 3 bytes.
using gfx::rgb666_pixel;
/// @brief Shades of gray, and black and white.
using gfx::gsc_pixel;
/// @brief An index into a palette.
using gfx::indexed_pixel;
/// @brief Only alpha: an icon's.
using gfx::alpha_pixel;
/// @brief Hue, saturation and value.
using gfx::hsv_pixel;
/// @brief Hue, saturation and lightness.
using gfx::hsl_pixel;
/// @brief Colors by their names, in any kind of pixel: color<uix_pixel>::orange
using gfx::color;
/// @brief A bitmap over memory of yours.
using gfx::bitmap;
/// @brief One that can't be changed: an icon, usually.
using gfx::const_bitmap;
/// @brief One with its memory in it.
using gfx::static_bitmap;
/// @brief A part of another draw target: what controls paint on.
using gfx::surface;

// text
/// @brief Maps text's bytes to characters.
using text_encoder = gfx::text_encoder;
/// @brief The encodings that come with gfx.
using text_encoding = gfx::text_encoding;
/// @brief Any font.
using font = gfx::font;
/// @brief A font made of bitmaps: .fon or .vlw.
using raster_font = gfx::raster_font;
/// @brief A font made of outlines: .ttf or .otf.
using vector_font = gfx::vector_font;
/// @brief Text, its font and its size.
using text_info = gfx::text_info;
/// @brief Where text sits in its rectangle.
using text_justify = gfx::text_justify;
/// @brief Where text can be cut into lines.
using text_wrap = gfx::text_wrap;
/// @brief Puts glyphs in their places.
using text_layout = gfx::text_layout;
/// @brief A line that a layout has broken text into.
using text_line = gfx::text_line;
/// @brief The layout that comes with gfx.
using default_text_layout = gfx::default_text_layout;
/// @brief Keeps a layout's work for the next time.
using text_layout_cache = gfx::text_layout_cache;

// images
/// @brief Any image.
using image = gfx::image;
/// @brief An image made of pixels: PNG or JPEG.
using raster_image = gfx::raster_image;
/// @brief An image made of shapes: SVG or TinyVG.
using vector_image = gfx::vector_image;
/// @brief An image whose kind is found out by looking at it.
using any_image = gfx::any_image;

// uix's own
/// @brief Any color, with alpha. It's what controls and themes take, whatever the display's pixels are.
using uix_pixel = gfx::rgba_pixel<32>;
/// @brief A gradient's color stop, for uix_paint and for gfx's gradients.
using uix_stop = gfx::gradient_stop<uix_pixel>;
/// @brief A version of uix: major, minor and patch.
using uix_version = gfx::gfx_version;

/// @brief The version of uix that was compiled (rather than the headers', which are the
/// UIX_VERSION_ macros). They differ if a build has two copies of the library in it.
/// @return the version
uix_version version();
/// @brief The clock: milliseconds, from any time, that never jump. It's Arduino's millis(), ESP-IDF's
/// esp_timer or Zephyr's uptime. Anywhere else (Windows, Linux, macOS) it's the standard library's
/// steady_clock. Define UIX_MILLISECONDS() to be something else.
/// @return the time
uint32_t milliseconds();
}  // namespace uix
#endif
