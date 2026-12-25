#ifndef UIX_GRAPH_HPP
#define UIX_GRAPH_HPP
/// @file uix_graph.hpp
/// Line graphs that scroll.
#include "uix_control.hpp"

namespace uix {
/// @brief A line for a graph: its color, and its last so many samples.
class graph_line final {
    template <typename SurfaceType>
    friend class graph;
    friend class graph_line_iterator;
    graph_line* m_next;
    allocator* m_alloc;  // null for the caller's buffer
    int16_t* m_samples;
    uint16_t m_capacity, m_size, m_first;
    uix_pixel m_color;
    struct sample_at final {
        const graph_line* line;
        int16_t operator()(size_t index) const { return (*line)[index]; }
    };

   public:
    /// @brief The element type: a sample.
    using value_type = int16_t;
    /// @brief The type of sizes and indexes.
    using size_type = size_t;
    /// @brief Signed distance between iterators.
    using difference_type = gfx::index_diff_t;
    /// @brief What a sample is returned as: a value.
    using reference = int16_t;
    /// @brief The same.
    using const_reference = int16_t;
    /// @brief The iterator type. It's read-only, and random access.
    using iterator = gfx::index_iterator<sample_at>;
    /// @brief The same.
    using const_iterator = iterator;
    /// @brief A line over your own memory.
    /// @param samples the memory
    /// @param capacity how many samples it's for. The most of any line in a graph is what fills its width
    /// @param color the line's color
    graph_line(int16_t* samples, uint16_t capacity, uix_pixel color) : m_next(nullptr), m_alloc(nullptr), m_samples(samples), m_capacity(capacity), m_size(0), m_first(0), m_color(color) {}
    /// @brief A line with memory from an allocator: 2 bytes a sample.
    /// @param capacity how many samples it's for. The most of any line in a graph is what fills its width
    /// @param color the line's color
    /// @param alloc the allocator (it must outlive the line). If it hasn't the memory, capacity() is 0
    graph_line(uint16_t capacity, uix_pixel color, allocator& alloc = gfx::default_allocator())
        : m_next(nullptr), m_alloc(&alloc), m_samples((int16_t*)alloc.allocate(alloc.state, capacity * sizeof(int16_t), alignof(int16_t))), m_capacity(m_samples != nullptr ? capacity : uint16_t(0)), m_size(0), m_first(0), m_color(color) {}
    /// @brief Not copyable.
    graph_line(const graph_line&) = delete;
    /// @brief Not copyable.
    /// @return *this
    graph_line& operator=(const graph_line&) = delete;
    /// @brief Gives back its memory. It mustn't still be in a graph that's used.
    ~graph_line() {
        if (m_alloc != nullptr && m_samples != nullptr) m_alloc->deallocate(m_alloc->state, m_samples, m_capacity * sizeof(int16_t));
    }
    /// @brief The most samples that it holds.
    /// @return the number of samples
    size_t capacity() const { return m_capacity; }
    /// @brief The samples in it.
    /// @return the number of samples
    size_t size() const { return m_size; }
    /// @brief Whether there are none.
    /// @return true if there are none
    bool empty() const { return m_size == 0; }
    /// @brief Whether adding one loses the oldest.
    /// @return true if it does
    bool full() const { return m_size == m_capacity; }
    /// @brief A sample.
    /// @param index which one, from the oldest
    /// @return the sample
    int16_t operator[](size_t index) const {
        index += m_first;
        return m_samples[index >= m_capacity ? index - m_capacity : index];
    }
    /// @brief The oldest sample. There has to be one.
    /// @return the sample
    int16_t front() const { return (*this)[0]; }
    /// @brief The newest sample. There has to be one.
    /// @return the sample
    int16_t back() const { return (*this)[size_t(m_size) - 1]; }
    /// @brief The oldest sample.
    /// @return an iterator at it
    iterator begin() const { return iterator(sample_at{this}, 0); }
    /// @brief Past the newest sample.
    /// @return an iterator past it
    iterator end() const { return iterator(sample_at{this}, m_size); }
    /// @brief The oldest sample.
    /// @return an iterator at it
    iterator cbegin() const { return begin(); }
    /// @brief Past the newest sample.
    /// @return an iterator past it
    iterator cend() const { return end(); }
    /// @brief The line's color.
    /// @return the color
    uix_pixel color() const { return m_color; }
    /// @brief Adds a sample, in place of the oldest if it's full(). For a line that's in a graph, use graph::add().
    /// @param value the sample
    void push_back(int16_t value) {
        if (m_capacity == 0) return;
        if (m_size < m_capacity) {
            m_samples[m_size++] = value;
        } else {
            m_samples[m_first] = value;
            if (++m_first == m_capacity) m_first = 0;
        }
    }
    /// @brief Forgets the samples. For one that's in a graph, use graph::clear_data().
    void clear() { m_size = m_first = 0; }
};

/// @brief Goes over a graph's lines, from the one at the back to the one in front. It only goes forward.
class graph_line_iterator final : public gfx::forward_iterator_base<graph_line_iterator, graph_line> {
    using base_type = gfx::forward_iterator_base<graph_line_iterator, graph_line>;
    friend base_type;
    graph_line* m_at;

    graph_line& deref() const { return *m_at; }
    void increment() { m_at = m_at->m_next; }
    bool equals(const graph_line_iterator& rhs) const { return m_at == rhs.m_at; }

   public:
    /// @brief One that's at the end of any graph's lines.
    graph_line_iterator() : m_at(nullptr) {}
    /// @brief One that's at a line.
    /// @param at the line, or null for the end
    explicit graph_line_iterator(graph_line* at) : m_at(at) {}
};

/// @brief Lines that scroll to the left as samples are added, over a grid.
///
/// Give it a cache_allocator(), and what's drawn is kept, so that each sample only draws the end of the lines: that's
/// many times faster. It takes the control's width times its height, in the display's pixels. It's at its best at
/// a width() where samples are a whole number of pixels apart. At others all of it's drawn for each one.
///
/// **The lines can have different capacities.** The one with the most fills the graph's width, and the samples of the others are as far apart
/// as its are. So one with half as many shows the newest half, at the right, and they scroll together.
///
///     static uix::graph_line cpu(101, uix::uix_pixel(0, 200, 83, 255)), gpu(101, uix::uix_pixel(255, 160, 0, 255));
///     static uix::graph<surface_type> usage;
///     usage.lines({&cpu, &gpu});
///     usage.range(0, 100);
///     usage.cache_allocator(&psram);
///     // each time there's something new
///     usage.add({cpu_percent, gpu_percent});
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class graph : public control<SurfaceType> {
    using pixel_type = typename SurfaceType::pixel_type;
    using bitmap_type = bitmap<pixel_type>;
    static constexpr int k_stack = 128;  // points that are worked out on the stack

    graph_line* m_first;
    allocator* m_alloc;
    void* m_memory;
    size_t m_memory_size;
    bitmap_type m_ring;
    int m_turn;  // the ring's column that's drawn first
    int m_new;   // samples that aren't in it yet
    bool m_stale, m_failed, m_colored;
    pixel_type m_ring_background;
    uix_pixel m_background, m_grid;
    int16_t m_minimum, m_maximum;
    uint8_t m_columns, m_rows;
    fixed24_8 m_line_width;

    int width() const { return this->dimensions().width; }
    int height() const { return this->dimensions().height; }
    fixed24_8 line_size() const { return m_line_width.raw != 0 ? m_line_width : fixed24_8::from_raw((height() + 29) / 30 * 256); }
    // in whole pixels, or more
    int thickness() const { return (line_size().raw + 255) >> 8; }
    static int offset(int span, int k, int parts) { return (span * k + parts / 2) / parts; }
    // the most samples in any line, now and ever. They're the graph's width, and a line with fewer has the newest part of it
    void longest(int* out_size, int* out_capacity) const {
        *out_size = *out_capacity = 0;
        for (const graph_line* l = m_first; l != nullptr; l = l->m_next) {
            if (int(l->m_size) > *out_size) *out_size = int(l->m_size);
            if (int(l->m_capacity) > *out_capacity) *out_capacity = int(l->m_capacity);
        }
    }
    // how far apart samples are, if it's a whole number. Otherwise 0
    int step() const {
        const int aw = width() - 2;
        int size, n;
        longest(&size, &n);
        return n > 1 && aw > n - 1 && (aw - 1) % (n - 1) == 0 ? (aw - 1) / (n - 1) : 0;
    }
    void changed() {
        m_stale = true;
        this->invalidate();
    }
    void release() {
        if (m_memory != nullptr) m_alloc->deallocate(m_alloc->state, m_memory, m_memory_size);
        m_memory = nullptr;
        m_memory_size = 0;
        m_failed = false;
        m_stale = true;
    }
    bool reserve() {
        if (m_memory != nullptr) return true;
        if (m_alloc == nullptr || m_failed || width() < 3 || height() < 3) return false;
        const size16 d{uint16_t(width()), uint16_t(height())};
        m_memory_size = size_t(bitmap_type::sizeof_buffer(d));
        m_memory = m_alloc->allocate(m_alloc->state, m_memory_size, gfx::max_align);
        if (m_memory == nullptr) {
            m_memory_size = 0;
            m_failed = true;
            return false;
        }
        m_ring = bitmap_type(d, m_memory);
        m_stale = true;
        return true;
    }
    // the lines from one of the longest one's samples to another, moved dx to the right, where they're in clip
    template <typename Destination>
    void draw_lines(Destination& to, int from, int until, int dx, const srect16& clip, draw_cache& cache) const {
        const int aw = width() - 2, ah = height() - 2, span = int(m_maximum) - m_minimum;
        int size, all;
        longest(&size, &all);
        for (const graph_line* l = m_first; l != nullptr; l = l->m_next) {
            // (their newest samples are all at the same place)
            const int before = size - int(l->m_size), n = until - before < int(l->m_size) ? until - before : int(l->m_size);
            const int begin = from > before ? from - before : 0;
            if (n < 2 || begin >= n - 1) continue;
            // a piece at a time, if there are more points than there's stack for
            for (int start = begin; start < n - 1;) {
                spoint16 points[k_stack];
                int count = 0, i = start;
                for (; i < n; ++i) {
                    const int x = 1 + ((i + before) * (aw - 1) + (all - 2)) / (all - 1);
                    int v = (*l)[size_t(i)];
                    v = v < m_minimum ? m_minimum : v > m_maximum ? m_maximum : v;
                    const int y = 1 + int((int64_t(int(m_maximum) - v) * (ah - 1) + span - 1) / span);
                    const spoint16 p(int16_t((x > aw ? aw : x) + dx), int16_t(y));
                    if (count > 0 && points[count - 1].x == p.x && points[count - 1].y == p.y) continue;
                    // (without the ones in the middle of a level run)
                    if (count >= 2 && points[count - 1].y == p.y && points[count - 2].y == p.y) --count;
                    else if (count == k_stack) break;
                    points[count++] = p;
                }
                if (count >= 2) (void)gfx::draw::polyline(to, const_spath16(size_t(count), points), l->m_color, line_size(), line_cap::butt, line_join::bevel, 4, cache, clip);
                start = i < n ? i - 1 : n;
            }
        }
    }
    void clear_ring(int x1, int x2, pixel_type px) { (void)m_ring.fill(rect16(uint16_t(x1), 0, uint16_t(x2), uint16_t(height() - 1)), px); }
    // draws some of the graph's columns again, wherever they are in the ring
    void refresh(int x1, int x2, int by, pixel_type back, draw_cache& cache) {
        const int w = width(), h = height(), pad = thickness() / 2 + 1, split = w - m_turn;
        for (int part = 0; part < 2; ++part) {
            const int a = part == 0 ? x1 : (x1 > split ? x1 : split), b = part == 0 ? (x2 < split ? x2 : split - 1) : x2, dx = part == 0 ? m_turn : m_turn - w;
            if (b < a) continue;
            clear_ring(a + dx, b + dx, back);
            // (from far enough back that the joins at the edge are the same ones)
            const int from = (a - pad - 2 * by - 1) / by, until = (b + pad + 2 * by) / by + 2;
            draw_lines(m_ring, from < 0 ? 0 : from, until, dx, srect16(int16_t(a + dx), 0, int16_t(b + dx), int16_t(h - 1)), cache);
        }
    }
    // draws what isn't in the ring yet
    void update_ring(pixel_type back, draw_cache& cache) {
        if (!(back == m_ring_background)) m_stale = true;
        if (!m_stale && m_new == 0) return;
        const int w = width(), h = height(), aw = w - 2, by = step(), pad = thickness() / 2 + 1, strip = m_new * by + pad;
        bool all = m_stale || by == 0 || strip >= aw;
        for (const graph_line* l = m_first; l != nullptr; l = l->m_next) all = all || !l->full();
        if (all) {
            m_turn = 0;
            clear_ring(0, w - 1, back);
            draw_lines(m_ring, 0, 65536, 0, srect16(0, 0, int16_t(w - 1), int16_t(h - 1)), cache);
        } else {
            m_turn = (m_turn + m_new * by) % w;
            // the end of the lines, and where each shorter one begins now, and did: it's moved along
            int size, most;
            longest(&size, &most);
            refresh(aw - strip, w - 1, by, back, cache);
            for (const graph_line* l = m_first; l != nullptr; l = l->m_next) {
                const int at = 1 + (size - int(l->m_size)) * by, x1 = at - m_new * by - pad;
                if (int(l->m_capacity) != most) refresh(x1 < 0 ? 0 : x1, at + pad > w - 1 ? w - 1 : at + pad, by, back, cache);
            }
        }
        m_ring_background = back;
        m_stale = false;
        m_new = 0;
    }
    // Draws the grid where there's only background, so that it's under the lines
    static void grid_run(SurfaceType& to, const srect16& run, const srect16& clip, pixel_type color, pixel_type back) {
        if (!run.intersects(clip)) return;
        const srect16 r = run.crop(clip);
        for (int y = r.y1; y <= r.y2; ++y) {
            const point16 at(uint16_t(r.x1), uint16_t(y));
            if constexpr (pixel_type::bit_depth == 16) {
                gfx::gfx_span s = to.span(at);
                if (s.data != nullptr && (uintptr_t(s.data) & 1u) == 0) {
                    uint16_t* p = (uint16_t*)(void*)s.data;
                    for (int x = r.x1; x <= r.x2; ++x, ++p)
                        if (*p == uint16_t(back.value)) *p = uint16_t(color.value);
                    continue;
                }
            }
            for (int x = r.x1; x <= r.x2; ++x) {
                const point16 p{uint16_t(x), uint16_t(y)};
                if (to.point(p) == back) (void)to.point(p, color);
            }
        }
    }

   protected:
    void on_resize() override { release(); }
    void on_paint(SurfaceType& to, const paint_context& context) override {
        const int w = width(), h = height();
        const srect16& clip = context.clip;
        const pixel_type back = helpers::to_pixel(to, background_color()), line = helpers::to_pixel(to, grid_color());
        bool kept = false;
        // (what's kept is in the display's pixels, without its palette, so there's no drawing lines on it if it has one)
        if constexpr (!pixel_type::is_indexed) {
            if (reserve()) {
                kept = true;
                update_ring(back, context.scratch());
                const int first = w - m_turn;
                (void)gfx::draw::copy(to, spoint16(0, 0), m_ring, rect16(uint16_t(m_turn), 0, uint16_t(w - 1), uint16_t(h - 1)), copy_mode::blend, clip);
                if (m_turn > 0) (void)gfx::draw::copy(to, spoint16(int16_t(first), 0), m_ring, rect16(0, 0, uint16_t(m_turn - 1), uint16_t(h - 1)), copy_mode::blend, clip);
            }
        }
        if (!kept) {
            (void)gfx::draw::fast_filled_rectangle(to, clip, back);
            if (w < 3 || h < 3) return;
            draw_lines(to, 0, 65536, 0, clip, context.scratch());
        }
        (void)gfx::draw::fast_rectangle(to, srect16(0, 0, int16_t(w - 1), int16_t(h - 1)), line);
        for (int k = 0; m_columns != 0 && k <= m_columns; ++k) {
            const int16_t x = int16_t(1 + offset(w - 3, k, m_columns));
            grid_run(to, srect16(x, 1, x, int16_t(h - 2)), clip, line, back);
        }
        for (int k = 0; m_rows != 0 && k <= m_rows; ++k) {
            const int16_t y = int16_t(1 + offset(h - 3, k, m_rows));
            grid_run(to, srect16(1, y, int16_t(w - 2), y), clip, line, back);
        }
    }

   public:
    /// @brief One with no lines, from 0 to 100, with a grid of 10 by 10. It lets touches through.
    graph() : m_first(nullptr), m_alloc(nullptr), m_memory(nullptr), m_memory_size(0), m_ring(), m_turn(0), m_new(0), m_stale(true), m_failed(false), m_colored(false), m_ring_background(), m_background(0, 0, 0, 255), m_grid(0, 0, 0, 0), m_minimum(0), m_maximum(100), m_columns(10), m_rows(10), m_line_width() {
        this->touchable(false);
    }
    ~graph() override { release(); }
    bool opaque() const override { return true; }

    /// @brief The width of the best graph that's no wider than some space, for a number of samples.
    /// @param room the space in pixels
    /// @param samples the samples
    /// @return the width in pixels, or room if samples would be less than a pixel apart
    static int best_width(int room, int samples) { return samples < 2 || room - 3 < samples - 1 ? room : (room - 3) / (samples - 1) * (samples - 1) + 3; }

    /// @brief Sets the lines, in place of the ones that there were. The first is at the back.
    /// @param items the lines (they must outlive the graph's use)
    template <size_t Count>
    void lines(graph_line* const (&items)[Count]) {
        m_first = nullptr;
        for (size_t i = Count; i > 0; --i) {
            items[i - 1]->m_next = m_first;
            m_first = items[i - 1];
        }
        changed();
    }
    /// @brief The lines in it, to go over: for (auto& l : usage.lines()) total += l.back();
    /// @return the lines. The first is at the back
    gfx::range<graph_line_iterator> lines() const { return gfx::range<graph_line_iterator>(graph_line_iterator(m_first), graph_line_iterator()); }
    /// @brief Adds a sample to each line.
    /// @param values the samples, in the lines' order
    template <size_t Count>
    void add(const int16_t (&values)[Count]) { add(values, Count); }
    /// @brief Adds a sample to each line.
    /// @param values the samples, in the lines' order
    /// @param count how many there are. A line past the last gets 0
    void add(const int16_t* values, size_t count) {
        for (graph_line* l = m_first; l != nullptr; l = l->m_next) {
            if (!l->full()) m_stale = true;  // (it isn't scrolling yet)
            l->push_back(count > 0 ? *values : int16_t(0));
            if (count > 0) ++values, --count;
        }
        if (m_new < 32767) ++m_new;
        this->invalidate();
    }
    /// @brief Forgets the samples.
    void clear_data() {
        for (graph_line* l = m_first; l != nullptr; l = l->m_next) l->clear();
        changed();
    }
    /// @brief Changes a line's color.
    /// @param line the line, which has to be one of this graph's
    /// @param value the color
    void line_color(graph_line& line, uix_pixel value) {
        if (value == line.m_color) return;
        line.m_color = value;
        changed();
    }
    /// @brief Sets what the bottom and the top are.
    /// @param minimum the bottom. Samples past either end are drawn at it
    /// @param maximum the top
    void range(int16_t minimum, int16_t maximum) {
        m_minimum = minimum < maximum ? minimum : maximum;
        m_maximum = minimum < maximum ? maximum : minimum;
        if (m_minimum == m_maximum) m_maximum == 32767 ? --m_minimum : ++m_maximum;
        changed();
    }
    /// @brief What the bottom is.
    /// @return the value
    int16_t minimum() const { return m_minimum; }
    /// @brief What the top is.
    /// @return the value
    int16_t maximum() const { return m_maximum; }
    /// @brief Sets the grid.
    /// @param columns how many parts it's in across, or 0 for no upright lines
    /// @param rows how many parts it's in down, or 0 for no level lines
    void grid(uint8_t columns, uint8_t rows) {
        m_columns = columns;
        m_rows = rows;
        this->invalidate();
    }
    /// @brief The grid's color.
    /// @return the color
    uix_pixel grid_color() const { return helpers::alpha_of(m_grid) != 0 ? m_grid : this->style().border.color(); }
    /// @brief Sets the grid's color. Until then it's the theme's border.
    /// @param value the color
    void grid_color(uix_pixel value) {
        m_grid = value;
        this->invalidate();
    }
    /// @brief The color behind it.
    /// @return the color
    uix_pixel background_color() const { return m_colored ? m_background : this->style().background.color(); }
    /// @brief Sets the color behind it. Until then it's the theme's background.
    /// @param value the color. It can't be seen through
    void background_color(uix_pixel value) {
        m_background = value;
        m_colored = true;
        this->invalidate();
    }
    /// @brief How thick the lines are.
    /// @return the width in pixels, or 0 for a thirtieth of the height
    fixed24_8 line_width() const { return m_line_width; }
    /// @brief Sets how thick the lines are.
    /// @param value the width in pixels, or 0 for a thirtieth of the height
    void line_width(coord value) {
        m_line_width = value.raw < 0 ? fixed24_8() : fixed24_8(value);
        changed();
    }
    /// @brief Sets where what's drawn is kept. PSRAM is a good place for it.
    /// @param value the allocator (it must outlive the control), or null to keep nothing. A display with a palette never does
    void cache_allocator(allocator* value) {
        release();
        m_alloc = value;
        this->invalidate();
    }
    /// @brief The memory that it's keeping what's drawn in. It's 0 until it's painted, or if there wasn't enough.
    /// @return the size in bytes
    size_t cache_size() const { return m_memory_size; }
};
}  // namespace uix
#endif
