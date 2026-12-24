/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

///////// StdLocalFileSystem.cpp /////////////////////////
// Stephan Vedder, April 2025
////////////////////////////////////////////////////////////

#include "Common/AsciiString.h"
#include "Common/GameMemory.h"
#include "Common/PerfTimer.h"
#include "StdDevice/Common/StdLocalFileSystem.h"
#include "StdDevice/Common/StdLocalFile.h"

#include <filesystem>

StdLocalFileSystem::StdLocalFileSystem() : LocalFileSystem()
{
}

StdLocalFileSystem::~StdLocalFileSystem() {
}

// Finds the file or folder on disk for a path of the game. The game writes paths as on Windows,
// with backslashes and in any case. The part of a path that does not exist is kept as it is when
// the file is opened for writing. Otherwise the result is empty.
static std::filesystem::path findNativePath(const Char *filename, Int access)
{
	std::string nativeName(filename);
	std::replace(nativeName.begin(), nativeName.end(), '\\', '/');

	// Without the separator at its end, a folder has the same path as a file.
	while (nativeName.size() > 1 && nativeName.back() == '/')
		nativeName.pop_back();

	const std::filesystem::path path(std::move(nativeName));

	std::error_code ec;
	if (path.empty() || std::filesystem::exists(path, ec))
		return path;

	// Walk along the path and match each part without regard to case.
	std::filesystem::path pathFixed = path.root_path();
	for (const auto& part : path.relative_path())
	{
		std::filesystem::path partFixed;
		if (std::filesystem::exists(pathFixed / part, ec))
		{
			partFixed = part;
		}
		else
		{
			// The first part of a relative path is searched in the working directory.
			const std::filesystem::path searchPath = pathFixed.empty() ? std::filesystem::path(".") : pathFixed;
			for (const auto& entry : std::filesystem::directory_iterator(searchPath, ec))
			{
				if (stricmp(entry.path().filename().string().c_str(), part.string().c_str()) == 0)
				{
					partFixed = entry.path().filename();
					break;
				}
			}
		}

		if (partFixed.empty())
		{
			if (!(access & File::WRITE))
			{
				DEBUG_LOG(("StdLocalFileSystem::findNativePath - Error finding file %s", filename));
				return std::filesystem::path();
			}

			partFixed = part;
		}

		pathFixed /= partFixed;
	}

	return pathFixed;
}

// Matches a file name against a pattern with * and ? without regard to case.
static bool matchesPattern(const char *name, const char *pattern)
{
	const char *star = nullptr;
	const char *starName = nullptr;

	while (*name != '\0')
	{
		if (*pattern == '*')
		{
			star = pattern++;
			starName = name;
		}
		else if (*pattern == '?' || tolower(static_cast<unsigned char>(*pattern)) == tolower(static_cast<unsigned char>(*name)))
		{
			++pattern;
			++name;
		}
		else if (star != nullptr)
		{
			// Let the last star take one more character and try again.
			pattern = star + 1;
			name = ++starName;
		}
		else
		{
			return false;
		}
	}

	while (*pattern == '*')
		++pattern;

	return *pattern == '\0';
}

File * StdLocalFileSystem::openFile(const Char *filename, Int access, size_t bufferSize)
{
	//USE_PERF_TIMER(StdLocalFileSystem_openFile)

	// sanity check
	if (*filename == '\0') {
		return nullptr;
	}

	std::filesystem::path path = findNativePath(filename, access);

	if (path.empty()) {
		return nullptr;
	}

	if (access & File::WRITE) {
		// if opening the file for writing, we need to make sure the directory is there
		// before we try to create the file.
		std::filesystem::path dir = path.parent_path();
		std::error_code ec;
		if (!std::filesystem::exists(dir, ec) || ec) {
			if(!std::filesystem::create_directories(dir, ec) || ec) {
				DEBUG_LOG(("StdLocalFileSystem::openFile - Error creating directory %s", dir.string().c_str()));
				return nullptr;
			}
		}
	}

	StdLocalFile *file = newInstance( StdLocalFile );

	if (file->open(path.string().c_str(), access, bufferSize) == FALSE) {
		deleteInstance(file);
		file = nullptr;
	} else {
		file->deleteOnClose();
	}

// this will also need to play nice with the STREAMING type that I added, if we ever enable this

// srj sez: this speeds up INI loading, but makes BIG files unusable.
// don't enable it without further tweaking.
//
// unless you like running really slowly.
//	if (!(access&File::WRITE)) {
//		// Return a ramfile.
//		RAMFile *ramFile = newInstance( RAMFile );
//		if (ramFile->open(file)) {
//			file->close(); // is deleteonclose, so should delete.
//			ramFile->deleteOnClose();
//			return ramFile;
//		}	else {
//			ramFile->close();
//			deleteInstance(ramFile);
//		}
//	}

	return file;
}

void StdLocalFileSystem::update()
{
}

void StdLocalFileSystem::init()
{
}

void StdLocalFileSystem::reset()
{
}

//DECLARE_PERF_TIMER(StdLocalFileSystem_doesFileExist)
Bool StdLocalFileSystem::doesFileExist(const Char *filename) const
{
	std::filesystem::path path = findNativePath(filename, 0);
	if(path.empty()) {
		return FALSE;
	}

	std::error_code ec;
	return std::filesystem::exists(path, ec);
}

void StdLocalFileSystem::getFileListInDirectory(const AsciiString& currentDirectory, const AsciiString& originalDirectory, const AsciiString& searchName, FilenameList & filenameList, Bool searchSubdirectories) const
{
	AsciiString directory = originalDirectory;
	directory.concat(currentDirectory);
	if (!directory.isEmpty() && !directory.endsWith("\\") && !directory.endsWith("/"))
		directory.concat('\\');

	const std::filesystem::path nativeDirectory = findNativePath(directory.isEmpty() ? "." : directory.str(), 0);
	if (nativeDirectory.empty())
		return;

	// As on Windows, this also finds files without an extension.
	const char *pattern = (searchName == "*.*") ? "*" : searchName.str();

	std::error_code ec;
	std::filesystem::directory_iterator iter(nativeDirectory, ec);
	while (!ec && iter != std::filesystem::directory_iterator())
	{
		const std::string name = iter->path().filename().string();
		std::error_code typeError;
		if (!iter->is_directory(typeError))
		{
			if (matchesPattern(name.c_str(), pattern))
			{
				// Callers cut the given directory off the front, so the name starts with it unchanged.
				AsciiString newFilename = directory;
				newFilename.concat(name.c_str());
				filenameList.insert(newFilename);
			}
		}
		else if (searchSubdirectories)
		{
			AsciiString subdirectory = currentDirectory;
			subdirectory.concat(name.c_str());
			subdirectory.concat('\\');
			getFileListInDirectory(subdirectory, originalDirectory, searchName, filenameList, searchSubdirectories);
		}
		iter.increment(ec);
	}

	if (ec)
	{
		DEBUG_LOG(("StdLocalFileSystem::getFileListInDirectory - Error reading directory %s", nativeDirectory.string().c_str()));
	}
}

Bool StdLocalFileSystem::getFileInfo(const AsciiString& filename, FileInfo *fileInfo) const
{
	std::filesystem::path path = findNativePath(filename.str(), 0);

	if (path.empty()) {
		return FALSE;
	}

	std::error_code ec;
	auto file_size = std::filesystem::file_size(path, ec);
	if (ec)
	{
		return FALSE;
	}

	auto write_time = std::filesystem::last_write_time(path, ec);
	if (ec)
	{
		return FALSE;
	}

	// TODO: fix this to be win compatible (time since 1601)
	auto time = write_time.time_since_epoch().count();
	fileInfo->sizeHigh = file_size >> 32;
	fileInfo->sizeLow = file_size & UINT32_MAX;
	fileInfo->timestampHigh = time >> 32;
	fileInfo->timestampLow = time & UINT32_MAX;

	return TRUE;
}

Bool StdLocalFileSystem::createDirectory(AsciiString directory)
{
	if (directory.isEmpty() || directory.getLength() >= _MAX_DIR)
		return FALSE;

	std::error_code ec;
	return std::filesystem::create_directory(findNativePath(directory.str(), File::WRITE), ec);
}

AsciiString StdLocalFileSystem::normalizePath(const AsciiString& filePath) const
{
	std::string nonNormalized(filePath.str());
	std::replace(nonNormalized.begin(), nonNormalized.end(), '\\', '/');
	std::filesystem::path pathNonNormalized(nonNormalized);
	return AsciiString(pathNonNormalized.lexically_normal().string().c_str());
}
