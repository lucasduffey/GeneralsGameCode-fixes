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

#include "FixedFunctionLight.h"

#include "WW3D2/renderstate.h"

#include <algorithm>
#include <cmath>

namespace
{

Vector3 Get_Row(const Matrix4x4 & matrix, int row)
{
    return Vector3(matrix[row][0], matrix[row][1], matrix[row][2]);
}

Vector3 Cross(const Vector3 & a, const Vector3 & b)
{
    Vector3 result;
    Vector3::Cross_Product(a, b, &result);
    return result;
}

void Copy_Vector(float (&destination)[3], const Vector3 & source)
{
    destination[0] = source.X;
    destination[1] = source.Y;
    destination[2] = source.Z;
}

} // namespace

void FixedFunction::Set_World_View(VertexState & state, const Matrix4x4 & world_view)
{
    for (int row = 0; row < 4; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            state.world_view[row][column] = world_view[row][column];
        }
    }

    // Normals need the transposed inverse. Its rows are the cross products of the other two rows.
    const Vector3 rows[3] = {Get_Row(world_view, 0), Get_Row(world_view, 1), Get_Row(world_view, 2)};
    const float determinant = Vector3::Dot_Product(rows[0], Cross(rows[1], rows[2]));
    // A flat model has no inverse, but its normals still have a direction.
    const float scale = determinant != 0.0f ? 1.0f / determinant : 1.0f;
    for (int row = 0; row < 3; ++row)
    {
        const Vector3 normal_row = Cross(rows[(row + 1) % 3], rows[(row + 2) % 3]) * scale;
        for (int column = 0; column < 3; ++column)
        {
            state.normal_transform[row][column] = normal_row[column];
        }
        state.normal_transform[row][3] = 0.0f;
    }
}

FixedFunction::Light FixedFunction::Make_Light(const RenderLightState & light, const Matrix4x4 & view)
{
    Light result = {};
    std::copy(light.diffuse, light.diffuse + 4, result.diffuse);
    std::copy(light.specular, light.specular + 4, result.specular);
    std::copy(light.ambient, light.ambient + 4, result.ambient);
    std::copy(light.attenuation, light.attenuation + 3, result.attenuation);
    result.type = light.type;
    result.range = light.range;
    result.falloff = light.falloff;
    // Both angles cover the whole cone.
    result.cos_inner_angle = std::cos(light.theta / 2.0f);
    result.cos_outer_angle = std::cos(light.phi / 2.0f);

    const Vector3 position(light.position[0], light.position[1], light.position[2]);
    const Vector3 direction(light.direction[0], light.direction[1], light.direction[2]);
    Vector3 view_position;
    Vector3 view_direction;
    for (int row = 0; row < 3; ++row)
    {
        const Vector3 view_row = Get_Row(view, row);
        view_position[row] = Vector3::Dot_Product(view_row, position) + view[row][3];
        view_direction[row] = Vector3::Dot_Product(view_row, direction);
    }
    view_direction.Normalize();
    Copy_Vector(result.position, view_position);
    Copy_Vector(result.direction, view_direction);
    return result;
}
