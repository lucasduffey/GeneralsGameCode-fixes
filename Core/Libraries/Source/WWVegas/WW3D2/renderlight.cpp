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

#include "renderlight.h"

#include "light.h"
#include "lightenvironment.h"

#include <math.h>
#include <string.h>

static void Copy_Color(float (&dest)[4], const Vector3& rgb, float a)
{
	dest[0] = rgb.X;
	dest[1] = rgb.Y;
	dest[2] = rgb.Z;
	dest[3] = a;
}

static void Copy_Vector(float (&dest)[3], const Vector3& v)
{
	dest[0] = v.X;
	dest[1] = v.Y;
	dest[2] = v.Z;
}

RenderLightState Make_Render_Light(const LightClass& light)
{
	RenderLightState result;
	Vector3 temp;
	memset(&result,0,sizeof(result));

	switch (light.Get_Type())
	{
	case LightClass::POINT:
		result.type=RenderLightType_Point;
		break;
	case LightClass::DIRECTIONAL:
		result.type=RenderLightType_Directional;
		break;
	case LightClass::SPOT:
		result.type=RenderLightType_Spot;
		break;
	}

	light.Get_Diffuse(&temp);
	temp*=light.Get_Intensity();
	Copy_Color(result.diffuse,temp,1.0f);

	light.Get_Specular(&temp);
	temp*=light.Get_Intensity();
	Copy_Color(result.specular,temp,1.0f);

	light.Get_Ambient(&temp);
	temp*=light.Get_Intensity();
	Copy_Color(result.ambient,temp,1.0f);

	temp=light.Get_Position();
	Copy_Vector(result.position,temp);

	light.Get_Spot_Direction(temp);
	Copy_Vector(result.direction,temp);

	result.range=light.Get_Attenuation_Range();
	result.falloff=light.Get_Spot_Exponent();
	result.theta=light.Get_Spot_Angle();
	result.phi=light.Get_Spot_Angle();

	// Inverse linear light 1/(1+D)
	double a,b;
	light.Get_Far_Attenuation_Range(a,b);
	result.attenuation[0]=1.0f;
	if (fabs(a-b)<1e-5)
		// if the attenuation range is too small assume uniform with cutoff
		result.attenuation[1]=0.0f;
	else
		// this will cause the light to drop to half intensity at the first far attenuation
		result.attenuation[1]=(float) 1.0/a;
	result.attenuation[2]=0.0f;

	return result;
}

RenderLightState Make_Render_Light(const LightEnvironmentClass& light_env, int index)
{
	RenderLightState result;
	memset(&result,0,sizeof(result));

	result.type=RenderLightType_Directional;
	Copy_Color(result.diffuse,light_env.Get_Light_Diffuse(index),0.0f);
	Copy_Vector(result.direction,-light_env.Get_Light_Direction(index));

	// (gth) TODO: put specular into LightEnvironment?  Much work to be done on lights :-)'
	if (index==0) {
		result.specular[0] = result.specular[1] = result.specular[2] = 1.0f;
	}

	if (light_env.isPointLight(index)) {
		result.type = RenderLightType_Point;
		Copy_Color(result.diffuse,light_env.getPointDiffuse(index),0.0f);
		Copy_Color(result.ambient,light_env.getPointAmbient(index),0.0f);
		Copy_Vector(result.position,light_env.getPointCenter(index));
		result.range = light_env.getPointOrad(index);

		// Inverse linear light 1/(1+D)
		double a,b;
		b = light_env.getPointOrad(index);
		a = light_env.getPointIrad(index);

//(gth) CNC3 Generals code for the attenuation factors is causing the lights to over-brighten
//I'm changing the Attenuation0 parameter to 1.0 to avoid this problem.
#if 0
		result.attenuation[0]=0.01f;
#else
		result.attenuation[0]=1.0f;
#endif
		if (fabs(a-b)<1e-5)
			// if the attenuation range is too small assume uniform with cutoff
			result.attenuation[1]=0.0f;
		else
			// this will cause the light to drop to half intensity at the first far attenuation
			result.attenuation[1]=(float) 0.1/a;

		result.attenuation[2]=8.0f/(b*b);
	}

	return result;
}
