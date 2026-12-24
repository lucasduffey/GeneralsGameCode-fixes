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

#include "ImageConversion.h"

#include "GPUDevice.h"
#include "MemoryResources.h"

#include <cstdint>
#include <cstring>

using namespace MemoryResources;

namespace
{

// Widens a color of a few bits to 8 bits, so that the largest value stays the largest.
std::uint32_t Widen(unsigned value, unsigned bits)
{
    value &= (1u << bits) - 1;
    return value * 255 / ((1u << bits) - 1);
}

std::uint32_t Make_Pixel(std::uint32_t a, std::uint32_t r, std::uint32_t g, std::uint32_t b)
{
    return a << 24 | r << 16 | g << 8 | b;
}

// Returns false when the format is not supported.
bool Decode_Pixel(WW3DFormat format, const unsigned char * source, std::uint32_t & pixel)
{
    const unsigned value = Get_Bytes_Per_Pixel(format) >= 2 ? source[0] | source[1] << 8 : source[0];
    switch (format)
    {
    case WW3D_FORMAT_R8G8B8:
        pixel = Make_Pixel(255, source[2], source[1], source[0]);
        return true;
    case WW3D_FORMAT_A8R8G8B8:
        pixel = Make_Pixel(source[3], source[2], source[1], source[0]);
        return true;
    case WW3D_FORMAT_X8R8G8B8:
        pixel = Make_Pixel(255, source[2], source[1], source[0]);
        return true;
    case WW3D_FORMAT_R5G6B5:
        pixel = Make_Pixel(255, Widen(value >> 11, 5), Widen(value >> 5, 6), Widen(value, 5));
        return true;
    case WW3D_FORMAT_X1R5G5B5:
        pixel = Make_Pixel(255, Widen(value >> 10, 5), Widen(value >> 5, 5), Widen(value, 5));
        return true;
    case WW3D_FORMAT_A1R5G5B5:
        pixel = Make_Pixel(Widen(value >> 15, 1), Widen(value >> 10, 5), Widen(value >> 5, 5), Widen(value, 5));
        return true;
    case WW3D_FORMAT_A4R4G4B4:
        pixel = Make_Pixel(Widen(value >> 12, 4), Widen(value >> 8, 4), Widen(value >> 4, 4), Widen(value, 4));
        return true;
    case WW3D_FORMAT_X4R4G4B4:
        pixel = Make_Pixel(255, Widen(value >> 8, 4), Widen(value >> 4, 4), Widen(value, 4));
        return true;
    case WW3D_FORMAT_A8:
        pixel = Make_Pixel(value, 0, 0, 0);
        return true;
    case WW3D_FORMAT_L8:
        pixel = Make_Pixel(255, value, value, value);
        return true;
    case WW3D_FORMAT_A8L8:
        pixel = Make_Pixel(source[1], source[0], source[0], source[0]);
        return true;
    case WW3D_FORMAT_A4L4:
        pixel = Make_Pixel(Widen(value >> 4, 4), Widen(value, 4), Widen(value, 4), Widen(value, 4));
        return true;
    default:
        return false;
    }
}

GPUTextureFormat Get_GPU_Format(WW3DFormat format)
{
    switch (format)
    {
    case WW3D_FORMAT_DXT1:
        return GPUTextureFormat_BC1;
    case WW3D_FORMAT_DXT2:
    case WW3D_FORMAT_DXT3:
        return GPUTextureFormat_BC2;
    case WW3D_FORMAT_DXT4:
    case WW3D_FORMAT_DXT5:
        return GPUTextureFormat_BC3;
    default:
        return GPUTextureFormat_BGRA8;
    }
}

} // namespace

bool ImageConversion::Is_Supported(const GPUDevice & device, WW3DFormat format)
{
    const GPUTextureFormat gpu_format = Get_GPU_Format(format);
    if (gpu_format != GPUTextureFormat_BGRA8)
    {
        return device.Supports_Format(gpu_format);
    }
    const unsigned char source[4] = {};
    std::uint32_t pixel;
    return format != WW3D_FORMAT_UNKNOWN && Decode_Pixel(format, source, pixel);
}

bool ImageConversion::Is_Supported_Render_Target(WW3DFormat format)
{
    return format == WW3D_FORMAT_A8R8G8B8 || format == WW3D_FORMAT_X8R8G8B8;
}

std::shared_ptr<GPUTexture> ImageConversion::Create_GPU_Texture(GPUDevice & device, IDirect3DBaseTexture8 & texture)
{
    const WW3DFormat format = texture.images[0]->format;
    if (!Is_Supported(device, format))
    {
        return nullptr;
    }

    const GPUTextureFormat gpu_format = Get_GPU_Format(format);
    std::vector<std::vector<std::uint32_t>> decoded(texture.images.size());
    std::vector<GPUImage> levels;
    for (std::size_t level = texture.first_level; level < texture.images.size(); ++level)
    {
        Image & image = *texture.images[level];
        const unsigned char * source = image.Pixels_At(0, 0);
        if (gpu_format != GPUTextureFormat_BGRA8)
        {
            levels.push_back({source, image.Size(), image.width, image.height});
            continue;
        }

        std::vector<std::uint32_t> & pixels = decoded[level];
        pixels.resize(std::size_t(image.width) * image.height);
        for (std::uint32_t & pixel : pixels)
        {
            Decode_Pixel(format, source, pixel);
            source += image.Block_Size();
        }
        levels.push_back({pixels.data(), pixels.size() * sizeof(std::uint32_t), image.width, image.height});
    }
    if (texture.is_render_target && Is_Supported_Render_Target(format) && levels.size() == 1)
    {
        return device.Create_Target_Texture(levels[0]);
    }
    return device.Create_Texture(gpu_format, levels);
}
