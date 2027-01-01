// What the displays need to know about how the panel is held. A project fills
// this in from a motion sensor, or makes it up if it doesn't have one.
// No Pico SDK dependencies, so this compiles on a desktop machine too.

#pragma once

struct Vec3 {
    float x = 0;
    float y = 0;
    float z = 0;
};

// Vectors are in the panel frame: X points along the LEDs towards increasing
// canvas column, Y towards decreasing canvas row, and Z out of the LED face
// towards the viewer.
struct MotionState {
    Vec3 accel;      // latest accelerometer reading, in g
    Vec3 gravity;    // low-pass filtered reading; points up, about 1 g long
    Vec3 gyro;       // rotation rate, degrees per second

    // Direction of "down" across the LED face, in canvas units (column to
    // the right, row downwards). Its length runs from 0 when the panel is
    // flat to 1 when the panel is upright.
    float downCol = 0;
    float downRow = 1;
    float tilt = 0;          // length of (downCol, downRow)

    // Angle of the down direction, radians, measured from +column towards
    // +row. Holds its last value while the panel is close to flat.
    float downAngle = 1.5707963f;

    bool faceDown = false;   // panel has been facing the table for a while
};
