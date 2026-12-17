#include "gestures.hpp"

GestureDetector::GestureDetector()
: overLastFrame(false)
, armed(true)
, strokes(0)
, quietMs(0)
{
}

bool GestureDetector::shakeDetected(const Orientation &orientation, uint32_t elapsed_ms)
{
    if (!orientation.isPresent())
    {
        return false;
    }

    bool over = orientation.movement() > MATRIX_SHAKE_THRESHOLD;

    // How long the movement has been below the threshold.  This does double
    // duty: it is what abandons a half counted shake, and it is how the board
    // is given time to be still again before another shake is recognised.
    if (over)
    {
        quietMs = 0;
    }
    else
    {
        quietMs += elapsed_ms;
    }

    // Rising through the threshold is one swing of the board.
    bool rising = over && !overLastFrame;
    overLastFrame = over;

    if (quietMs > MATRIX_SHAKE_SETTLE_MS)
    {
        // Still for long enough: forget any half counted shake and be ready
        // for the next one.  Reached before the swing below is counted, but
        // the movement having just risen has already cleared quietMs, so a
        // swing is never dropped.
        strokes = 0;
        armed = true;
        return false;
    }

    if (rising)
    {
        ++strokes;
    }

    if (armed && strokes >= MATRIX_SHAKE_STROKES)
    {
        strokes = 0;
        armed = false;
        return true;
    }

    return false;
}
