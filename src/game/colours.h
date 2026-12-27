/* Written by tools/art/palette.py. Do not edit. */
#ifndef COLOURS_H
#define COLOURS_H

#define C_CLEAR 227
#define C_SIGN 137

/* The eight rows of a letter, for each colour of the Spectrum. */
#define TEXT_SHADES \
    { 0, 0, 0, 0, 0, 0, 0, 0 }, \
    { 26, 26, 25, 25, 24, 24, 23, 23 }, \
    { 98, 98, 97, 97, 96, 96, 95, 95 }, \
    { 117, 117, 116, 116, 115, 115, 114, 114 }, \
    { 44, 44, 43, 43, 42, 42, 41, 41 }, \
    { 135, 135, 134, 134, 133, 133, 132, 132 }, \
    { 87, 87, 86, 86, 85, 85, 84, 84 }, \
    { 143, 143, 142, 142, 141, 141, 140, 140 }

/* The first of eight colours of the signs, for red to yellow. */
#define SIGN_RAMPS 91, 110, 37, 120, 80

#endif
