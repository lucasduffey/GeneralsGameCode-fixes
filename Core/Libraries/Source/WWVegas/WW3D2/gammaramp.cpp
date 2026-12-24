/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "gammaramp.h"

#include "Lib/BaseType.h"

#include <math.h>

void Calculate_Gamma_Ramp(unsigned short (&ramp)[GAMMA_RAMP_SIZE], float gamma, float bright, float contrast, bool uselimit)
{
    gamma=clamp(0.6f,gamma,6.0f);
    bright=clamp(-0.5f,bright,0.5f);
    contrast=clamp(0.5f,contrast,2.0f);
    float oo_gamma=1.0f/gamma;

    float limit;

    // IML: I'm not really sure what the intent of the 'limit' variable is. It does not produce useful results for my purposes.
    if (uselimit) {
        limit=(contrast-1)/2*contrast;
    } else {
        limit = 0.0f;
    }

    // HY - arrived at this equation after much trial and error.
    for (int i=0; i<GAMMA_RAMP_SIZE; i++) {
        float in,out;
        in=i/256.0f;
        float x=in-limit;
        x=clamp(0.0f,x,1.0f);
        x=powf(x,oo_gamma);
        out=contrast*x+bright;
        out=clamp(0.0f,out,1.0f);
        ramp[i]=(unsigned short) (out*65535);
    }
}
