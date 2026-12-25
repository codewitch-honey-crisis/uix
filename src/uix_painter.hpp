#ifndef UIX_PAINTER_HPP
#define UIX_PAINTER_HPP
/// @file uix_painter.hpp
/// A control that a callback paints.
#include "uix_control.hpp"

namespace uix {
/// @brief A control that a callback paints, for when it isn't worth deriving one.
/// @tparam SurfaceType what it's painted on: the display's surface_type
template <typename SurfaceType>
class painter : public control<SurfaceType> {
   public:
    /// @brief Paints it. It's called for each part of it that's in a buffer.
    /// @param destination the control: (0, 0) is its top left corner
    /// @param context the part to paint, and the display's caches
    /// @param state what was given with the callback
    typedef void (*on_paint_callback_type)(SurfaceType& destination, const paint_context& context, void* state);

   private:
    on_paint_callback_type m_callback;
    void* m_state;
    bool m_opaque;

   protected:
    void on_paint(SurfaceType& destination, const paint_context& context) override {
        if (m_callback != nullptr) m_callback(destination, context, m_state);
    }

   public:
    /// @brief One that paints nothing.
    painter() : m_callback(nullptr), m_state(nullptr), m_opaque(false) {}
    /// @brief Sets what paints it.
    /// @param callback the callback, or null
    /// @param state something for it, or null
    void on_paint_callback(on_paint_callback_type callback, void* state = nullptr) {
        m_callback = callback;
        m_state = state;
        this->invalidate();
    }
    bool opaque() const override { return m_opaque; }
    /// @brief Says that the callback paints every pixel, so that what's behind it needn't be.
    /// @param value true if it does
    void opaque(bool value) { m_opaque = value; }
};
}  // namespace uix
#endif
