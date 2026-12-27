// SPDX-License-Identifier: Apache-2.0
//
// Hex tiling after Mikkelsen, "Practical Real-Time Hex-Tiling", 2022, with the
// tile size and falloff of the MaterialX hextiledimage node. Shared by C++ and ISPC.
#pragma once

#ifndef ISPC
#include <algorithm>
#include <cmath>
namespace moonshine {
namespace projection {
using std::sqrt; using std::floor; using std::sin; using std::cos; using std::max;
#endif

struct HexTile
{
    float s, t;           // where to look up the texture
    float cosine, sine;   // rotation from the surface to the texture
    float weight;         // the three weights add up to one
};

inline unsigned int
hexHash(unsigned int x)
{
    x = (x ^ (x >> 16)) * 0x7feb352du;
    x = (x ^ (x >> 15)) * 0x846ca68bu;
    return x ^ (x >> 16);
}

inline float
hexRandom(unsigned int x)
{
    return (float)(int)(hexHash(x) >> 8) * 5.9604645e-8f;
}

// Schlick's gain. One half keeps the weight, lower values sharpen the seams.
inline float
hexGain(float x, float falloff)
{
    const float a = (1.f / falloff - 2.f) * (1.f - 2.f * x);
    return x < 0.5f ? x / (a + 1.f) : (a - x) / (a - 1.f);
}

// The weights depend on position only, so color, roughness and normal maps
// with the same seed stay aligned.
inline void
hexTiles(float s, float t, int seed, float rotation, float offset, float falloff, HexTile tiles[3])
{
    // Skew into a grid of triangles whose corners are the tile centers.
    const float size = 3.46410162f;
    const float x = size * (s - 0.57735027f * t);
    const float y = size * 1.15470054f * t;
    const float cellX = floor(x);
    const float cellY = floor(y);
    const float fx = x - cellX;
    const float fy = y - cellY;
    const float upper = fx + fy > 1.f ? 1.f : 0.f;
    const float side = 1.f - 2.f * upper;

    float total = 0.f;
    for (int i = 0; i < 3; ++i) {
        // Corners: the one at the right angle, then its neighbors in x and y.
        const float cornerX = i == 1 ? 1.f - upper : upper;
        const float cornerY = i == 2 ? 1.f - upper : upper;
        const float dx = side * (fx - upper);
        const float dy = side * (fy - upper);
        const float near = max(0.f, i == 0 ? 1.f - dx - dy : (i == 1 ? dx : dy));
        const float cube = near * near * near;
        tiles[i].weight = cube * cube * near;
        total += tiles[i].weight;

        const float idX = cellX + cornerX;
        const float idY = cellY + cornerY;
        const unsigned int id = hexHash(hexHash(hexHash((unsigned int)seed) + (unsigned int)(int)idX) +
                                        (unsigned int)(int)idY);
        const float angle = 6.28318531f * rotation * (hexRandom(id + 1u) - 0.5f);
        tiles[i].cosine = cos(angle);
        tiles[i].sine = sin(angle);

        const float centerS = (idX + 0.5f * idY) / size;
        const float centerT = 0.86602540f * idY / size;
        const float u = s - centerS;
        const float v = t - centerT;
        tiles[i].s = tiles[i].cosine * u - tiles[i].sine * v + centerS + offset * hexRandom(id + 2u);
        tiles[i].t = tiles[i].sine * u + tiles[i].cosine * v + centerT + offset * hexRandom(id + 3u);
    }

    // Fade out tiles that cannot be seen to save their lookups.
    float kept = 0.f;
    for (int i = 0; i < 3; ++i) {
        tiles[i].weight = max(0.f, hexGain(tiles[i].weight / total, falloff) - 0.002f);
        kept += tiles[i].weight;
    }
    for (int i = 0; i < 3; ++i) tiles[i].weight = tiles[i].weight / kept;
}

#ifndef ISPC
} // projection
} // moonshine
#endif
