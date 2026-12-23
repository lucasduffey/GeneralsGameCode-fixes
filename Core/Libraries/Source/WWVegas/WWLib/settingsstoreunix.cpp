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

#include "settingsstore.h"

#include <charconv>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string.h>
#include <string>
#include <strings.h>
#include <sys/file.h>
#include <system_error>
#include <unistd.h>
#include <vector>

// The file has one line for each path, in square brackets, followed by one line for each setting, as name=value.
namespace
{

namespace fs = std::filesystem;

using Lines = std::vector<std::string>;

fs::path Get_File_Path()
{
	fs::path directory;
#ifdef __APPLE__
	if (const char *home = getenv("HOME"); home != nullptr && home[0] == '/') {
		directory = fs::path(home) / "Library" / "Application Support";
	}
#else
	if (const char *config = getenv("XDG_CONFIG_HOME"); config != nullptr && config[0] == '/') {
		directory = config;
	} else if (const char *home = getenv("HOME"); home != nullptr && home[0] == '/') {
		directory = fs::path(home) / ".config";
	}
#endif
	return directory.empty() ? directory : directory / "GeneralsGameCode" / "Settings.ini";
}

// Another instance of the game can write at the same time.
class FileLockClass
{
public:
	explicit FileLockClass(const fs::path &path) : Handle(open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600))
	{
		if (Handle != -1 && flock(Handle, LOCK_EX) != 0) {
			close(Handle);
			Handle = -1;
		}
	}
	~FileLockClass()
	{
		if (Handle != -1) {
			close(Handle);
		}
	}
	FileLockClass(const FileLockClass &) = delete;
	FileLockClass &operator=(const FileLockClass &) = delete;

	bool Is_Locked() const { return Handle != -1; }

private:
	int Handle;
};

// Returns false when the file exists but cannot be read.
bool Load(const fs::path &path, Lines &lines)
{
	std::ifstream file(path);
	if (!file) {
		std::error_code error;
		return !fs::exists(path, error) && !error;
	}
	for (std::string line; std::getline(file, line);) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		lines.push_back(line);
	}
	return !file.bad();
}

// Never leaves a half written file behind.
bool Save(const fs::path &path, const Lines &lines)
{
	fs::path new_path = path;
	new_path += ".new";
	std::ofstream file(new_path, std::ios::trunc);
	for (const std::string &line : lines) {
		file << line << '\n';
	}
	file.close();
	std::error_code error;
	if (file) {
		fs::rename(new_path, path, error);
		if (!error) {
			return true;
		}
	}
	fs::remove(new_path, error);
	return false;
}

bool Is_Path_Line(const std::string &line)
{
	return line.size() >= 2 && line.front() == '[' && line.back() == ']';
}

struct PositionStruct
{
	size_t Line; // Of the setting, or where to add it.
	bool HasPath;
	bool HasSetting;
};

PositionStruct Find(const Lines &lines, const std::string &path_line, const std::string &prefix)
{
	PositionStruct position = { lines.size(), false, false };
	for (size_t i = 0; i < lines.size(); ++i) {
		if (Is_Path_Line(lines[i])) {
			if (position.HasPath) {
				break;
			}
			if (strcasecmp(lines[i].c_str(), path_line.c_str()) == 0) {
				position.HasPath = true;
				position.Line = i + 1;
			}
		} else if (position.HasPath) {
			if (strncasecmp(lines[i].c_str(), prefix.c_str(), prefix.size()) == 0) {
				position.Line = i;
				position.HasSetting = true;
				break;
			}
			if (!lines[i].empty()) {
				position.Line = i + 1;
			}
		}
	}
	return position;
}

std::optional<std::string> Read(SettingsStoreClass::RootType root, const char *path, const char *name)
{
	const fs::path file_path = Get_File_Path();
	Lines lines;
	if (root != SettingsStoreClass::USER || file_path.empty() || !Load(file_path, lines)) {
		return std::nullopt;
	}
	const std::string prefix = std::string(name) + '=';
	const PositionStruct position = Find(lines, '[' + std::string(path) + ']', prefix);
	if (!position.HasSetting) {
		return std::nullopt;
	}
	return lines[position.Line].substr(prefix.size());
}

bool Write(const char *path, const char *name, const std::string &value)
{
	const std::string path_line = '[' + std::string(path) + ']';
	const std::string prefix = std::string(name) + '=';
	const std::string line = prefix + value;
	// The file cannot hold these.
	if ((path_line + line).find_first_of("\r\n") != std::string::npos || strchr(name, '=') != nullptr || Is_Path_Line(line)) {
		return false;
	}

	const fs::path file_path = Get_File_Path();
	if (file_path.empty()) {
		return false;
	}
	std::error_code error;
	fs::create_directories(file_path.parent_path(), error);
	fs::path lock_path = file_path;
	lock_path += ".lock";
	const FileLockClass lock(lock_path);
	Lines lines;
	if (!lock.Is_Locked() || !Load(file_path, lines)) {
		return false;
	}

	const PositionStruct position = Find(lines, path_line, prefix);
	if (position.HasSetting) {
		lines[position.Line] = line;
	} else {
		if (!position.HasPath) {
			lines.push_back(path_line);
		}
		lines.insert(position.HasPath ? lines.begin() + position.Line : lines.end(), line);
	}
	return Save(file_path, lines);
}

} // namespace

bool SettingsStoreClass::Read_String(RootType root, const char *path, const char *name, char *value, size_t value_size)
{
	const std::optional<std::string> text = Read(root, path, name);
	if (!text || text->size() >= value_size) {
		return false;
	}
	memcpy(value, text->c_str(), text->size() + 1);
	return true;
}

bool SettingsStoreClass::Read_Int(RootType root, const char *path, const char *name, unsigned int &value)
{
	const std::optional<std::string> text = Read(root, path, name);
	if (!text) {
		return false;
	}
	unsigned int number;
	const char *end = text->data() + text->size();
	const std::from_chars_result result = std::from_chars(text->data(), end, number);
	if (result.ec != std::errc() || result.ptr != end) {
		return false;
	}
	value = number;
	return true;
}

bool SettingsStoreClass::Write_String(const char *path, const char *name, const char *value)
{
	return Write(path, name, value);
}

bool SettingsStoreClass::Write_Int(const char *path, const char *name, unsigned int value)
{
	return Write(path, name, std::to_string(value));
}
