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

#pragma once

#include "WWLib/always.h"
#include "WWMath/vector3.h"
#include "renderstate.h"
#include <d3d8types.h>
#include <string.h>

inline D3DVECTOR To_D3DVECTOR(const Vector3& v)
{
	D3DVECTOR dxv;
	dxv.x = v.X;
	dxv.y = v.Y;
	dxv.z = v.Z;
	return dxv;
}

inline D3DCOLORVALUE To_D3DCOLORVALUE(const Vector3& rgb, float a)
{
	D3DCOLORVALUE dxc;
	dxc.r = rgb.X;
	dxc.g = rgb.Y;
	dxc.b = rgb.Z;
	dxc.a = a;
	return dxc;
}

static_assert_cpp98(sizeof(RenderLightState) == sizeof(D3DLIGHT8), "Light state size mismatch");
static_assert_cpp98(int(RenderLightType_Point) == int(D3DLIGHT_POINT), "Light type value mismatch");
static_assert_cpp98(int(RenderLightType_Spot) == int(D3DLIGHT_SPOT), "Light type value mismatch");
static_assert_cpp98(int(RenderLightType_Directional) == int(D3DLIGHT_DIRECTIONAL), "Light type value mismatch");

inline D3DLIGHT8 To_D3DLIGHT8(const RenderLightState& light)
{
	D3DLIGHT8 dxl;
	memcpy(&dxl, &light, sizeof(dxl));
	return dxl;
}

inline RenderLightState To_RenderLightState(const D3DLIGHT8& dxl)
{
	RenderLightState light;
	memcpy(&light, &dxl, sizeof(light));
	return light;
}
