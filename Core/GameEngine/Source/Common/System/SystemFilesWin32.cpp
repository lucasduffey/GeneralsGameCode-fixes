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

namespace SystemFiles
{

static void getLastErrorText(UnicodeString* errorText)
{
	if (errorText != nullptr)
	{
		WideChar buffer[1024] = { 0 };
		FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, GetLastError(), 0, buffer, ARRAY_SIZE(buffer), nullptr);
		errorText->set(buffer);
		errorText->trim();
	}
}

FILE* open(const Char* path, const Char* mode)
{
	return fopen(path, mode);
}

Bool exists(const Char* path)
{
	return _access(path, 0) == 0;
}

Bool isDirectory(const Char* path)
{
	const DWORD attributes = GetFileAttributes(path);
	return attributes != (DWORD)-1 && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

Bool createDirectory(const Char* path)
{
	return ::CreateDirectory(path, nullptr) != 0;
}

Bool deleteFile(const Char* path, UnicodeString* errorText)
{
	if (::DeleteFile(path) != 0)
		return TRUE;
	getLastErrorText(errorText);
	return FALSE;
}

Bool copyFile(const Char* fromPath, const Char* toPath, Bool failIfExists, UnicodeString* errorText)
{
	if (::CopyFile(fromPath, toPath, failIfExists) != 0)
		return TRUE;
	getLastErrorText(errorText);
	return FALSE;
}

Bool getFileNamesInDirectory(const Char* path, std::vector<AsciiString>& names)
{
	AsciiString search = path;
	if (search.isNotEmpty() && !search.endsWith("\\") && !search.endsWith("/"))
		search.concat('\\');
	search.concat('*');

	WIN32_FIND_DATA item;
	const HANDLE handle = FindFirstFile(search.str(), &item);
	if (handle == INVALID_HANDLE_VALUE)
		return FALSE;
	do
	{
		if (!(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			names.push_back(AsciiString(item.cFileName));
	}
	while (FindNextFile(handle, &item) != 0);
	FindClose(handle);
	return TRUE;
}

Bool getCurrentDirectory(Char* path, size_t pathSize)
{
	const DWORD length = ::GetCurrentDirectory((DWORD)pathSize, path);
	return length > 0 && length < pathSize;
}

Bool setCurrentDirectory(const Char* path)
{
	return ::SetCurrentDirectory(path) != 0;
}

AsciiString getUserDataParentDirectory()
{
#if defined(_MSC_VER) && (_MSC_VER < 1300)
	// VC6 lacks FOLDERID_Documents and KF_FLAG_DEFAULT
	const GUID FOLDERID_Documents = { 0xFDD39AD0, 0x238F, 0x46AF, 0xAD, 0xB4, 0x6C, 0x85, 0x48, 0x03, 0x69, 0xC7 };
	const DWORD KF_FLAG_DEFAULT = 0;
#endif

	typedef HRESULT(WINAPI* PFN_SHGetKnownFolderPath)(const GUID& rfid, DWORD dwFlags, HANDLE hToken, PWSTR* ppszPath);

	AsciiString myDocumentsDirectory;
	HMODULE shell32module = GetModuleHandleA("shell32.dll");
	PFN_SHGetKnownFolderPath pSHGetKnownFolderPath = nullptr;

	// TheSuperHackers @bugfix Mauller 20/03/2026 Fix the handling of folder redirection
	// OneDrive and Group Policy folder redirection is better supported by SHGetKnownFolderPath()
	// SHGetKnownFolderPath() is only supported in windows Vista onwards so we check for it being available
	if (shell32module) {
		pSHGetKnownFolderPath = (PFN_SHGetKnownFolderPath)GetProcAddress(shell32module, "SHGetKnownFolderPath");
	}

	if (pSHGetKnownFolderPath) {
		PWSTR pszPath = nullptr;
		HRESULT hr = pSHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_DEFAULT, nullptr, &pszPath);

		if (SUCCEEDED(hr) && pszPath) {
			myDocumentsDirectory.translate(pszPath);
			CoTaskMemFree(pszPath);
		}
	}
	else {
		char temp[_MAX_PATH + 1];
		if (SHGetSpecialFolderPath(nullptr, temp, CSIDL_PERSONAL, true)) {
			myDocumentsDirectory = temp;
		}
	}

	return myDocumentsDirectory;
}

AsciiString getDesktopDirectory()
{
	char path[MAX_PATH] = { 0 };
	LPITEMIDLIST pidl = nullptr;
	if (SUCCEEDED(SHGetSpecialFolderLocation(nullptr, CSIDL_DESKTOPDIRECTORY, &pidl)))
	{
		if (!SHGetPathFromIDList(pidl, path))
			path[0] = 0;
		CoTaskMemFree(pidl);
	}
	return AsciiString(path);
}

void makeNativePath(Char*)
{
	// Windows accepts both separators.
}

} // namespace SystemFiles
