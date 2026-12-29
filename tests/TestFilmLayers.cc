// SPDX-License-Identifier: Apache-2.0
// Standalone optical response and coverage tests. Link to MoonRay shading.
#include "../dso/material/DwaBase/LayerFlux.h"
#include <cassert>
#include <cstring>

int main()
{
    // Direct n,k must give the analytic normal-incidence power. Check
    // stored averages against integration through the real lookup.
    film::Medium conductor;
    conductor.metal = 1;
    for (int c=0;c<3;c++) {
        conductor.n[c] = .25 + c;
        conductor.k[c] = 3.5 - c;
    }
    for (double d : {0., 365., 2000.}) {
        conductor.thickness = d;
        float table[198];
        film::build(conductor,{},table);
        for (int c=0;c<3;c++) {
            const double n = conductor.n[c], k = conductor.k[c];
            if (!d) assert(std::abs(table[192+c]-((1-n)*(1-n)+k*k)/((1+n)*(1+n)+k*k))<1.e-6);
            double sum = 0;
            for (int j=0;j<32768;++j) {
                const float mu = (j+.5f)/32768;
                const double r = moonray::shading::evalFilmResponse(table,mu)[c];
                assert(r>=0 && r<=1);
                sum += 2*mu*r/32768;
            }
            assert(std::abs(sum-table[195+c])<1.e-6);
        }
    }
    film::Interface film;
    film.medium.index = 2.2;
    film.medium.thickness = 347;
    film::build(film.medium, film.matrix, film.table);
    for (float mu : {.0001f,.01f,.25f,1.f}) {
        for (float rough : {0.f, .5f, 1.f}) {
            for (float coverage : {0.f,.25f,1.f}) {
                float input[LAYER_INPUTS] = {0,0,1,std::sqrt(1-mu*mu),0,mu,1,1,1,1,1,1};
                input[15] = 2;
                input[31] = 1;
                for (int i : {16,32}) {
                    input[i+1] = 1.5f;
                    input[i+2] = rough;
                    input[i+7] = 1;
                    input[i+8] = input[i+9] = input[i+10] = 1;
                }
                input[32] = coverage;
                layer_flux::Layer l;
                l.rough = rough;
                l.coating = &film;
                float white[6], black[6], bare[6];
                layer_flux::resolve(input,white,false,&film);
                layer_flux::resolve(input,bare);
                if (!coverage) assert(!std::memcmp(white,bare,sizeof(white)));
                const auto reflected = layer_flux::reflected(l, {input[3],0,mu});
                for (int c=0;c<3;c++) {
                    assert(std::abs(white[c]+white[c+3]+coverage*reflected[c]-1)<2.e-5);
                }
                input[16] = 1;
                input[17] = 1.25f;
                input[6] = input[7] = input[8] = 0;
                layer_flux::resolve(input,black,false,&film);
                layer_flux::resolve(input,bare);
                if (!coverage) assert(!std::memcmp(black,bare,sizeof(black)));
                for (float v : black) assert(std::isfinite(v) && v>=0 && v<=1);
                if (coverage && mu==1.f) assert(std::abs(black[0]-black[2])>.0001f);
            }
        }
    }
}
