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

#include "fontfinder.h"

#include <CoreText/CoreText.h>

#include <climits>
#include <memory>
#include <type_traits>

namespace
{

struct Release
{
    void operator()(CFTypeRef object) const { CFRelease(object); }
};

template<typename Ref>
using Holder = std::unique_ptr<std::remove_pointer_t<Ref>, Release>;

// Core Text does not tell which font of the file it uses, so this compares the unique names of the fonts.
int Find_Face_Index(CFURLRef url, CTFontRef font)
{
    const Holder<CFArrayRef> descriptors(CTFontManagerCreateFontDescriptorsFromURL(url));
    const Holder<CFStringRef> wanted(CTFontCopyPostScriptName(font));
    const CFIndex count = descriptors != nullptr ? CFArrayGetCount(descriptors.get()) : 0;
    for (CFIndex i = 0; i < count; ++i)
    {
        const CTFontDescriptorRef descriptor = static_cast<CTFontDescriptorRef>(CFArrayGetValueAtIndex(descriptors.get(), i));
        const Holder<CFStringRef> name(static_cast<CFStringRef>(CTFontDescriptorCopyAttribute(descriptor, kCTFontNameAttribute)));
        if (name != nullptr && wanted != nullptr && CFEqual(name.get(), wanted.get()))
        {
            return int(i);
        }
    }
    return 0;
}

} // namespace

bool Find_Font_File(const char * font_name, bool is_bold, FontFile & file)
{
    const Holder<CFStringRef> name(CFStringCreateWithCString(nullptr, font_name, kCFStringEncodingUTF8));
    if (name == nullptr)
    {
        return false;
    }
    Holder<CTFontRef> font(CTFontCreateWithName(name.get(), 0.0, nullptr));
    if (font != nullptr && is_bold)
    {
        // Null when the font has no bold version.
        if (const CTFontRef bold = CTFontCreateCopyWithSymbolicTraits(font.get(), 0.0, nullptr, kCTFontTraitBold, kCTFontTraitBold))
        {
            font.reset(bold);
        }
    }
    if (font == nullptr)
    {
        return false;
    }

    const Holder<CFURLRef> url(static_cast<CFURLRef>(CTFontCopyAttribute(font.get(), kCTFontURLAttribute)));
    char path[PATH_MAX];
    if (url == nullptr || !CFURLGetFileSystemRepresentation(url.get(), true, reinterpret_cast<UInt8 *>(path), sizeof(path)))
    {
        return false;
    }
    file.path = path;
    file.face_index = Find_Face_Index(url.get(), font.get());
    return true;
}
