#ifndef GESTURES_HPP
#define GESTURES_HPP

#include <stdint.h>

#include "config.h"
#include "orientation.hpp"

/// @brief Watches the orientation stream for the one gesture there is.
///
/// A firm shake moves on to the next display, and nothing else does.  There
/// used to be a second gesture built on turning the board within its own
/// plane, but turning the board is how several of the displays are driven, so
/// it was forever being set off by the very tilting those displays ask for.
///
/// Firm means the board has to be swung back and forth several times.  Each
/// swing takes the movement level up through the threshold, and the detector
/// counts those.  A single knock, or the board being set down on the desk,
/// gives one swing, which is never enough however hard it was.  That is what
/// keeps the display from changing by accident.
///
/// Having recognised a shake, the detector waits for the board to be still
/// before it will recognise another, so shaking on does not run through every
/// display in turn.
class GestureDetector
{
public:
    GestureDetector();

    /// @brief Call once per frame.
    /// @return true on the frame a shake has just been recognised.
    bool shakeDetected(const Orientation &orientation, uint32_t elapsed_ms);

private:
    bool overLastFrame;     // was the movement over the threshold last frame
    bool armed;             // ready to recognise a shake
    int strokes;            // swings of the board counted so far
    uint32_t quietMs;       // how long the movement has been below the threshold
};

#endif
