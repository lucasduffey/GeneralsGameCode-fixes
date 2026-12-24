/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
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

#include "PreRTS.h"

#include "Common/SystemFiles.h"
#include "WWLib/widestring.h"

#include <filesystem>
#include <unistd.h>

namespace fs = std::filesystem;

namespace SystemFiles
{

static fs::path toNative(const Char* path)
{
	std::string native(path);
	std::replace(native.begin(), native.end(), '\\', '/');
	return fs::path(native);
}

static Bool checkError(const std::error_code& error, UnicodeString* errorText)
{
	if (!error)
		return TRUE;
	if (errorText != nullptr)
	{
		WideStringClass text;
		text.Convert_From(error.message().c_str());
		errorText->set(text.Peek_Buffer());
	}
	return FALSE;
}

FILE* open(const Char* path, const Char* mode)
{
	return fopen(toNative(path).c_str(), mode);
}

Bool exists(const Char* path)
{
	std::error_code error;
	return fs::exists(toNative(path), error);
}

Bool isDirectory(const Char* path)
{
	std::error_code error;
	return fs::is_directory(toNative(path), error);
}

Bool createDirectory(const Char* path)
{
	fs::path nativePath = toNative(path);
	// With a separator at the end, some implementations report that nothing was created.
	if (!nativePath.has_filename())
		nativePath = nativePath.parent_path();
	std::error_code error;
	return fs::create_directory(nativePath, error);
}

Bool deleteFile(const Char* path, UnicodeString* errorText)
{
	// Unlike std::filesystem::remove, this fails when the file does not exist or is a folder, as on Windows.
	std::error_code error;
	const fs::path nativePath = toNative(path);
	if (fs::is_directory(nativePath, error))
		error = std::make_error_code(std::errc::is_a_directory);
	else if (unlink(nativePath.c_str()) == 0)
		error.clear();
	else
		error = std::error_code(errno, std::generic_category());
	return checkError(error, errorText);
}

Bool copyFile(const Char* fromPath, const Char* toPath, Bool failIfExists, UnicodeString* errorText)
{
	std::error_code error;
	fs::copy_file(toNative(fromPath), toNative(toPath),
		failIfExists ? fs::copy_options::none : fs::copy_options::overwrite_existing, error);
	return checkError(error, errorText);
}

Bool getFileNamesInDirectory(const Char* path, std::vector<AsciiString>& names)
{
	std::error_code error;
	fs::directory_iterator it(toNative(*path ? path : "."), error);
	if (error)
		return FALSE;

	const size_t firstName = names.size();
	while (it != fs::directory_iterator())
	{
		std::error_code typeError;
		if (!it->is_directory(typeError))
			names.push_back(AsciiString(it->path().filename().c_str()));
		it.increment(error);
		if (error)
			break;
	}

	// The order on the disk is random. Windows sorts by name, without regard to case.
	std::sort(names.begin() + firstName, names.end(), [](const AsciiString& a, const AsciiString& b)
	{
		return a.compareNoCase(b) < 0;
	});
	return TRUE;
}

Bool getCurrentDirectory(Char* path, size_t pathSize)
{
	return getcwd(path, pathSize) != nullptr;
}

Bool setCurrentDirectory(const Char* path)
{
	return chdir(toNative(path).c_str()) == 0;
}

// Unlike the documents folder on Windows, this folder does not exist for a new user until a program creates it.
static AsciiString createUserDataParent(const AsciiString& path)
{
	std::error_code error;
	fs::create_directories(path.str(), error);
	return path;
}

AsciiString getUserDataParentDirectory()
{
#ifndef __APPLE__
	const char* dataHome = getenv("XDG_DATA_HOME");
	if (dataHome != nullptr && dataHome[0] == '/')
		return createUserDataParent(dataHome);
#endif
	const char* home = getenv("HOME");
	if (home == nullptr || *home == '\0')
		return AsciiString::TheEmptyString;

	AsciiString path = home;
#ifdef __APPLE__
	path.concat("/Library/Application Support");
#else
	path.concat("/.local/share");
#endif
	return createUserDataParent(path);
}

AsciiString getDesktopDirectory()
{
	const char* home = getenv("HOME");
	if (home == nullptr || *home == '\0')
		return AsciiString::TheEmptyString;

	AsciiString path = home;
	path.concat("/Desktop");
	return path;
}

void makeNativePath(Char* path)
{
	std::replace(path, path + strlen(path), '\\', '/');
}

} // namespace SystemFiles
