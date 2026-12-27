# SPDX-License-Identifier: Apache-2.0
"""Run with python3 from a checkout. Requires ispc and a C++17 compiler.
Check the hex tiling lookups in C++ and ISPC without linking a renderer.
"""
import json
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / 'lib/map/projection'
attrs = json.loads((root / 'json/hex_tiling.json').read_text())['attributes']
assert attrs['attrHexTiling']['default'] == 'false'

vector = '''
#include "HexTiling.h"
export void look(uniform const float s[], uniform const float t[], uniform float out[], uniform int count) {
    foreach (i = 0 ... count) {
        HexTile tiles[3];
        hexTiles(s[i], t[i], 8241, 1.f, 1.f, .5f, tiles);
        for (uniform int k = 0; k < 3; ++k) {
            out[15*i + 5*k] = tiles[k].s;
            out[15*i + 5*k + 1] = tiles[k].t;
            out[15*i + 5*k + 2] = tiles[k].cosine;
            out[15*i + 5*k + 3] = tiles[k].sine;
            out[15*i + 5*k + 4] = tiles[k].weight;
        }
    }
}
'''
scalar = '''
#include "HexTiling.h"
#include "look.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <vector>
using namespace moonshine::projection;

float image(float s, float t) { return sin(6.2831853f*(s + 2*t)) + .6f*sin(6.2831853f*(3*s - t)); }

float shade(float s, float t, float rotation = 1.f, float offset = 1.f)
{
    HexTile tiles[3];
    hexTiles(s, t, 8241, rotation, offset, .5f, tiles);
    float sum = 0;
    for (const HexTile& tile : tiles) sum += tile.weight*image(tile.s, tile.t);
    return sum;
}

int main()
{
    std::mt19937 random(7);
    std::uniform_real_distribution<float> range(-20.f, 20.f);
    const int n = 100000;
    std::vector<float> s(n), t(n), out(15*n);
    for (int i = 0; i < n; ++i) { s[i] = range(random); t[i] = range(random); }
    ispc::look(s.data(), t.data(), out.data(), n);

    double parity = 0, step = 0, plain = 0, mean = 0, a = 0, b = 0, ab = 0;
    for (int i = 0; i < n; ++i) {
        HexTile tiles[3];
        hexTiles(s[i], t[i], 8241, 1.f, 1.f, .5f, tiles);
        float total = 0;
        for (int k = 0; k < 3; ++k) {
            const HexTile& p = tiles[k];
            const float* q = &out[15*i + 5*k];
            const float all[5] = { p.s, p.t, p.cosine, p.sine, p.weight };
            for (int j = 0; j < 5; ++j) parity = std::max(parity, double(std::abs(all[j] - q[j])));
            assert(p.weight >= 0 && std::abs(p.cosine*p.cosine + p.sine*p.sine - 1) < 1.e-5);
            total += p.weight;
        }
        assert(std::abs(total - 1) < 1.e-5);
        const float here = shade(s[i], t[i]), next = shade(s[i] + 1, t[i]);
        step = std::max(step, double(std::abs(here - shade(s[i] + 1.e-4f, t[i] + 1.e-4f))));
        // Without turn and shift every piece shows the original texture.
        plain = std::max(plain, double(std::abs(shade(s[i], t[i], 0, 0) - image(s[i], t[i]))));
        mean += here; a += here*here; b += next*next; ab += here*next;
    }
    const double repeat = ab/std::sqrt(a*b);
    printf("vector %.2g, largest step %.2g, unturned %.2g, mean %.2g, repeat %.2g\\n",
           parity, step, plain, mean/n, repeat);
    assert(parity < 1.e-4 && step < 2.e-2 && plain < 1.e-3 && std::abs(mean/n) < .02 && std::abs(repeat) < .03);
}
'''
with tempfile.TemporaryDirectory() as temp:
    path = Path(temp)
    (path / 'look.ispc').write_text(vector)
    (path / 'test.cc').write_text(scalar)
    subprocess.run([os.environ.get('ISPC', 'ispc'), '-O2', '--target=host', '--wno-perf', '-DISPC', f'-I{root}',
                    'look.ispc', '-o', 'look.o', '-h', 'look.h'], cwd=path, check=True)
    subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', f'-I{root}', 'test.cc', 'look.o',
                    '-o', 'test'], cwd=path, check=True)
    subprocess.run([path / 'test'], check=True)
