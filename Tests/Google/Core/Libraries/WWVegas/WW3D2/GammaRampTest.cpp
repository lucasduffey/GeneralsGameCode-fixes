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

#include <gtest/gtest.h>

#include "WW3D2/gammaramp.h"

#include <cmath>

TEST(GammaRamp, ChangesMiddleMost)
{
    unsigned short ramp[GAMMA_RAMP_SIZE];
    Calculate_Gamma_Ramp(ramp, 1.0f, 0.0f, 1.0f, false);
    EXPECT_EQ(ramp[0], 0);
    EXPECT_EQ(ramp[128], 32767);
    EXPECT_EQ(ramp[255], 65279);

    // The options menu uses 0.6 to 2.
    Calculate_Gamma_Ramp(ramp, 2.0f, 0.0f, 1.0f, false);
    EXPECT_EQ(ramp[0], 0);
    EXPECT_NEAR(ramp[64], 65535 / 2, 1);
    Calculate_Gamma_Ramp(ramp, 0.6f, 0.0f, 1.0f, false);
    EXPECT_NEAR(ramp[128], 65535 * std::pow(0.5, 1 / 0.6), 1);
}

TEST(GammaRamp, LimitsValues)
{
    unsigned short ramp[GAMMA_RAMP_SIZE];
    unsigned short limited[GAMMA_RAMP_SIZE];
    Calculate_Gamma_Ramp(ramp, 100.0f, 100.0f, 100.0f, false);
    Calculate_Gamma_Ramp(limited, 6.0f, 0.5f, 2.0f, false);
    for (int i = 0; i < GAMMA_RAMP_SIZE; ++i)
    {
        EXPECT_EQ(ramp[i], limited[i]);
    }
    EXPECT_EQ(limited[0], 32767);
    EXPECT_EQ(limited[255], 65535);
}
