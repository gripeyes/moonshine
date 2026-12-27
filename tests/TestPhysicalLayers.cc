// SPDX-License-Identifier: Apache-2.0
// Standalone transport tests. Link to MoonRay shading and scene_rdl2.
#include "../dso/material/DwaBase/LayerWalk.h"
#include <cassert>
#include <cstring>

int main()
{
    float input[64] = {0,0,1, 0,0,1, 1,1,1, 1,1,1};
    input[31] = 1.f;
    float a[387], b[387];
    using layer_walk::resolve;
    // A masked middle film cannot move any RNG stream or change adjacent IORs.
    input[16] = .7f;
    input[17] = 1.52f;
    input[18] = .2f;
    input[19] = .8f;
    input[20] = .24f;
    input[24] = .8f;
    input[25] = .4f;
    input[26] = 1.f;
    input[48] = 1.f;
    input[49] = 1.25f;
    input[50] = .32f;
    for (int paths : {0,4096}) {
        resolve(input,a,paths);
        input[33] = 3.f;
        input[36] = 1.e6f;
        input[43] = 1.e6f;
        resolve(input,b,paths);
        assert(!std::memcmp(a,b,(paths ? 387 : 6)*sizeof(float)));
        for (int i=0;i<(paths ? 387 : 6);++i) assert(std::isfinite(a[i]) && a[i]>=0.f);
    }
    input[48] = 0.f;
    input[16] = input[17] = 1.f;
    input[18] = input[19] = 0.f;
    // Transmission at one mm must apply once on each crossing. No
    // scene-unit factor enters a thickness already in millimetres.
    input[20] = 1.f;
    resolve(input,a,0);
    assert(std::abs(a[3]-.64f)<1.e-6f && std::abs(a[4]-.16f)<1.e-6f && a[5]==1.f);
    input[24] = input[25] = 1.f;
    input[27] = input[28] = input[29] = .55f;
    input[30] = .7f;
    for (float index : {1.f,1.5f,2.69f,3.f}) {
        input[17] = index;
        for (float mu : {1.f,.25f,.01f,.0001f}) {
            input[3] = std::sqrt(1.f-mu*mu);
            input[5] = mu;
            resolve(input,a,0);
            resolve(input,b,4096);
            const moonray::shading::DielectricFresnel f(1.f,index);
            const float reflection = index==1.f ? 0.f : f.eval(mu).r;
            for (int k=0;k<3;k++) {
                assert(std::abs(a[k]+a[k+3]+reflection-1.f)<2.e-5f);
                assert(std::abs(b[384+k]+reflection-1.f)<2.e-4f);
                double sum=0;
                for (int j=0;j<128;++j) sum+=b[j*3+k]/128.;
                assert(std::abs(sum-b[384+k])<2.e-4);
            }
        }
    }
}
