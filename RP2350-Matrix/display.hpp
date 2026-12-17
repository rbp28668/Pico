#ifndef DISPLAY_HPP
#define DISPLAY_HPP

#include <stdint.h>

#include "matrix.hpp"
#include "orientation.hpp"

/// @brief One of the things the matrix can show.
///
/// A display is handed the current orientation on every frame and draws into
/// the matrix.  It never sends the frame itself; main() does that once, after
/// the display has finished drawing, so nothing is ever shown half drawn.
///
/// Displays are expected to cope with an absent IMU: the orientation object
/// reports a resting, upright board in that case, so the display simply shows
/// its untilted appearance rather than having to test for the hardware.
class Display
{
public:
    virtual ~Display() {}

    /// @brief Short name, printed at start up and when the display changes.
    virtual const char *name() const = 0;

    /// @brief Called when this display becomes the current one.  Use it to
    /// reset any state that should not carry over from the last time.
    virtual void start(Matrix &, const Orientation &) {}

    /// @brief Draws one frame.
    /// @param elapsed_ms time since the previous frame, for anything that
    ///        moves or animates.
    virtual void update(Matrix &matrix, const Orientation &orientation,
                        uint32_t elapsed_ms) = 0;
};

#endif
