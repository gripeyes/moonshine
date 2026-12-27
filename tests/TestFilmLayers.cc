// SPDX-License-Identifier: Apache-2.0
// Standalone optical response and coverage tests. Link to MoonRay shading.
#include "../dso/material/DwaBase/LayerWalk.h"
#include <cassert>
#include <cstring>

int main()
{
    film::Interface film;
    film.medium.index = 2.2;
    film.medium.thickness = 347;
    film::build(film.medium, film.matrix, film.table);
    for (float mu : {.0001f,.01f,.25f,1.f}) {
        for (float rough : {0.f, .5f, 1.f}) {
            for (float coverage : {0.f,.25f,1.f}) {
                float input[64] = {0,0,1,std::sqrt(1-mu*mu),0,mu,1,1,1,1,1,1};
                input[15] = 2;
                input[31] = 1;
                for (int i : {16,32}) {
                    input[i+1] = 1.5f;
                    input[i+2] = rough;
                    input[i+7] = 1;
                    input[i+8] = input[i+9] = input[i+10] = 1;
                }
                input[32] = coverage;
                layer_walk::Layer l;
                l.rough = rough;
                l.coating = &film;
                float white[6], black[6], bare[6];
                layer_walk::resolve(input,white,0,&film);
                layer_walk::resolve(input,bare,0);
                if (!coverage) assert(!std::memcmp(white,bare,sizeof(white)));
                for (int c=0;c<3;c++) {
                    const double reflected = layer_walk::reflected(l,{input[3],0,mu},c);
                    assert(std::abs(white[c]+white[c+3]+coverage*reflected-1)<2.e-5);
                }
                input[16] = 1;
                input[17] = 1.25f;
                input[6] = input[7] = input[8] = 0;
                layer_walk::resolve(input,black,0,&film);
                layer_walk::resolve(input,bare,0);
                if (!coverage) assert(!std::memcmp(black,bare,sizeof(black)));
                for (float v : black) assert(std::isfinite(v) && v>=0 && v<=1);
                if (coverage && mu==1.f) assert(std::abs(black[0]-black[2])>.0001f);
            }
        }
    }
}
