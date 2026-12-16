#ifndef GESTURES_HPP
#define GESTURES_HPP

#include <stdint.h>

#include "config.h"
#include "orientation.hpp"

/// @brief What the user just asked for.
enum class Gesture
{
    None,
    Next,
    Previous
};

/// @brief Turns the orientation stream into a few simple gestures.
///
/// Two gestures are recognised, chosen so that they cannot be confused with
/// the tilting and turning that the displays use as their own input:
///
///  * shake the board              -> next display
///  * rotate the board in its own
///    plane past the threshold and
///    hold it there                -> next (to the right) or previous (to the
///                                    left) display
///
/// Holding rather than flicking is deliberate.  Rotating the board is also
/// how several of the displays are driven, so a quick turn has to stay a
/// display input and only a sustained hold counts as a request to change
/// display.  A fast spin also suppresses the hold, so a flick of the wrist
/// can never be mistaken for one.
class GestureDetector
{
public:
    GestureDetector();

    /// @brief Call once per frame with the current orientation.
    /// @return the gesture recognised on this frame, which is None most of
    ///         the time.
    Gesture update(const Orientation &orientation, uint32_t elapsed_ms);

private:
    bool shakeArmed;        // re-armed once the movement dies down
    int holdDirection;      // -1 rotating left, +1 rotating right, 0 none
    bool holdFired;         // stops a single hold repeating
    uint32_t holdTime;
};

#endif
