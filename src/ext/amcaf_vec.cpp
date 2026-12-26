// AMCAF: the rotation of points in space (R002-R009, R175). Words and 16 by 16 bits products throughout, with
// 8 bits of fraction (the sine's peak is 256), as the library has them.

#include "ext/amcaf.h"

using namespace amos;
using namespace amos::amcaf;

namespace {

int32_t product(int16_t a, int16_t b) { return int32_t(a) * b; }
int16_t shifted(int32_t v) { return int16_t(v >> 8); }

// DIVS.W's quotient; the low word of the dividend when it does not fit
int16_t quotient(int32_t dividend, int16_t divisor)
{
    int64_t q = int64_t(dividend) / divisor;
    return q > 32767 || q < -32768 ? int16_t(dividend) : int16_t(q);
}

// R175: the point rotated, moved by Vec Rot Pos, and x and y divided by z
void rotate(int32_t x, int32_t y, int32_t z)
{
    int32_t out[3];
    // (the library takes z first: each result is a row of the matrix, its columns in turn)
    for (int i = 0; i < 3; i++) {
        uint32_t row = VecMatrix + 6 * uint32_t(i);
        out[i] = int32_t(uint32_t(product(int16_t(z), s16(row))) + uint32_t(product(int16_t(y), s16(row + 2))) +
                         uint32_t(product(int16_t(x), s16(row + 4))));
    }
    out[0] = int32_t(uint32_t(out[0]) + (uint32_t(int32_t(s16(VecX))) << 8));
    out[1] = int32_t(uint32_t(out[1]) + (uint32_t(int32_t(s16(VecY))) << 8));
    // (rounded: the last bit shifted out added)
    int16_t depth = int16_t((out[2] >> 8) + (out[2] >> 7 & 1) + s16(VecZ));
    s16(VecRotZ, depth);
    if (!depth)
        fon_call();
    s16(VecRotX, quotient(out[0], depth));
    s16(VecRotY, quotient(out[1], depth));
}

} // namespace

extern "C" {

// VEC ROT POS x,y,z
void amcaf_vec_rot_pos(int32_t x, int32_t y, int32_t z)
{
    s16(VecX, x);
    s16(VecY, y);
    s16(VecZ, z);
}

// VEC ROT ANGLES x,y,z (1024 to a turn)
void amcaf_vec_rot_angles(int32_t x, int32_t y, int32_t z)
{
    s16(VecAngleX, (x & 1023) * 2);
    s16(VecAngleY, (y & 1023) * 2);
    s16(VecAngleZ, (z & 1023) * 2);
}

// VEC ROT PRECALC: the matrix of the angles
void amcaf_vec_rot_precalc()
{
    const int16_t *sine = sine_table();
    int16_t s[3], c[3];
    for (uint32_t i = 0; i < 3; i++) {
        int angle = s16(VecAngleZ + 2 * i) / 2;
        s[i] = sine[angle];
        c[i] = sine[(angle + 256) & 1023];
        s16(786 + 4 * i, s[i]);
        s16(788 + 4 * i, c[i]);
    }
    int16_t m[9];
    m[0] = shifted(product(c[0], c[1]));
    m[1] = shifted(product(s[0], c[1]));
    m[2] = s[1];
    int16_t both = shifted(product(s[2], s[1]));
    m[3] = shifted(product(s[0], c[2]) + product(both, c[0]));
    m[4] = int16_t(-shifted(product(c[0], c[2]) - product(both, s[0])));
    m[5] = int16_t(-shifted(product(s[2], c[1])));
    both = shifted(product(c[2], s[1]));
    m[6] = shifted(product(s[2], s[0]) - product(both, c[0]));
    m[7] = int16_t(-shifted(product(s[2], c[0]) + product(both, s[0])));
    m[8] = shifted(product(c[2], c[1]));
    for (uint32_t i = 0; i < 9; i++)
        s16(VecMatrix + 2 * i, m[i]);
}

// =VEC ROT X(x,y,z) ... : the point rotated, one of its coordinates; without it, those of the last one
int32_t amcaf_vec_rot_x_3(int32_t x, int32_t y, int32_t z)
{
    rotate(x, y, z);
    return s16(VecRotX);
}
int32_t amcaf_vec_rot_y_3(int32_t x, int32_t y, int32_t z)
{
    rotate(x, y, z);
    return s16(VecRotY);
}
int32_t amcaf_vec_rot_z_3(int32_t x, int32_t y, int32_t z)
{
    rotate(x, y, z);
    return s16(VecRotZ);
}
int32_t amcaf_vec_rot_x_0() { return s16(VecRotX); }
int32_t amcaf_vec_rot_y_0() { return s16(VecRotY); }
int32_t amcaf_vec_rot_z_0() { return s16(VecRotZ); }
}

#if !defined(__mc68000__)
#include "runtime/bindings/ext_amcaf_vec.inc"
#endif
