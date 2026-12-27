# SPDX-License-Identifier: Apache-2.0
"""Run with python3 from a checkout. Requires ispc and a C++17 compiler.
Compile the production functions in isolation, without linking a renderer.
"""
import json
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / 'lib/material/dwabase'
attrs = json.loads((root / 'json/clearcoat.json').read_text())['attributes']
assert attrs['attrClearcoatRoughening']['default'] == 'false'


def functions(path):
    src = (root / path).read_text()
    start = src.rindex('\n', 0, src.index('\ncoatBlurWidth('))
    end = src.index('\n}', src.index('\ncoatedRoughness(')) + 2
    return src[start:end]


source = (root / 'ispc/DwaBase.ispc').read_text()
guard = next(line.strip() for line in source.splitlines() if 'if (roughen &&' in line)
guard = guard.replace('isEntering(state)', 'entering')
vector = '''
static const uniform float sEpsilon = 1.e-6f;
inline float lerp(float a, float b, float t) { return a + t*(b-a); }
''' + functions('ispc/DwaBase.ispc') + '''
export void widths(uniform float r[], uniform float c[], uniform float w[],
                   uniform float n[], uniform float m[], uniform float out[], uniform float mixed[], uniform int count, uniform bool roughen) {
    foreach (i = 0 ... count) {
        float a = coatBlurWidth(w[i], n[i], m[i]);
        bool entering = (i & 1) != 0;
        mixed[i] = r[i];
        ''' + guard + '''
            mixed[i] = coatedRoughness(r[i], c[i], a);
        }
        out[i] = coatedRoughness(r[i], c[i], a);
    }
}
'''
scalar = '''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include "width.h"
using namespace std;
namespace scene_rdl2 { namespace math { using std::abs; using std::sqrt; using std::pow; } }
constexpr float sEpsilon = 1.e-6f;
#define finline inline
float lerp(float a, float b, float t) { return a + t*(b-a); }
''' + functions('DwaBase.cc') + '''
int main() {
    float r[4096], c[4096], w[4096], n[4096], m[4096], out[4096], mixed[4096];
    int count = 0;
    for (float base : {0.f, .01f, .1f, .5f, 1.f})
    for (float weight : {0.f, .25f, 1.f})
    for (float coat : {0.f, .1f, .55f, 1.f})
    for (float eta : {0.f, .5f, 1.f, 1.01f, 1.5f, 2.f, 10.f})
    for (float mu : {.05f, .5f, 1.f}) {
        r[count]=base; c[count]=weight; w[count]=coat; m[count]=mu; n[count++]=eta;
    }
    ispc::widths(r,c,w,n,m,out,mixed,count,false);
    for (int i=0; i<count; ++i) assert(mixed[i]==r[i]);
    ispc::widths(r,c,w,n,m,out,mixed,count,true);
    float worst = 0;
    for (int i=0; i<count; ++i) {
        float a = coatBlurWidth(w[i],n[i],m[i]);
        assert(mixed[i]==((i&1)?out[i]:r[i]));
        float x = coatedRoughness(r[i],c[i],a);
        double bent = std::sqrt(std::max(1.e-6,double(n[i])*n[i]-1.+double(m[i])*m[i]));
        double slope = std::min(1., .5*std::abs(1.-m[i]/bent));
        double expected = std::pow(std::min(1.,std::pow(r[i],4)+2*slope*slope*std::pow(w[i],4)),.25);
        assert(std::abs(x-(r[i]+c[i]*(expected-r[i]))) < 1.e-6);
        assert(std::abs(out[i]-x) < 2.e-6f);
        if (!c[i]) assert(out[i]==r[i] && x==r[i]);
        if (n[i]==1 || !w[i]) assert(a==0);
        worst = std::max(worst,std::abs(out[i]-x));
    }
    printf("%d widths, max scalar/vector difference %.8g\\n",count,worst);
}
'''

def test_coat_width():
    with tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        (tmp / 'width.ispc').write_text(vector)
        (tmp / 'width.cpp').write_text(scalar)
        subprocess.run([os.getenv('ISPC', 'ispc'), 'width.ispc', '-h', 'width.h',
                        '-o', 'width.o'], cwd=tmp, check=True)
        subprocess.run([os.getenv('CXX', 'c++'), '-std=c++17', 'width.cpp',
                        'width.o', '-o', 'test'], cwd=tmp, check=True)
        subprocess.run([str(tmp / 'test')], cwd=tmp, check=True)


if __name__ == '__main__':
    test_coat_width()
