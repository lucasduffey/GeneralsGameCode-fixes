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

#include "StdDevice/Common/AudioFileReader.h"

#include "Common/file.h"
#include "Common/FileSystem.h"

#include <miniaudio.h>

#include <limits.h>

namespace
{
// Lets miniaudio open, read and close files of the game.
ma_result openFile(ma_vfs *, const char *path, ma_uint32 mode, ma_vfs_file *file)
{
	if (mode != MA_OPEN_MODE_READ)
		return MA_NOT_IMPLEMENTED;

	*file = TheFileSystem->openFile(path, File::READ | File::BINARY | File::STREAMING);
	return *file != nullptr ? MA_SUCCESS : MA_DOES_NOT_EXIST;
}

ma_result closeFile(ma_vfs *, ma_vfs_file file)
{
	static_cast<File *>(file)->close();
	return MA_SUCCESS;
}

ma_result readFile(ma_vfs *, ma_vfs_file file, void *buffer, size_t bytesToRead, size_t *bytesRead)
{
	*bytesRead = 0;

	if (bytesToRead > INT_MAX)
		return MA_INVALID_ARGS;

	const Int count = static_cast<File *>(file)->read(buffer, static_cast<Int>(bytesToRead));
	if (count < 0)
		return MA_IO_ERROR;

	*bytesRead = static_cast<size_t>(count);
	return count == 0 && bytesToRead != 0 ? MA_AT_END : MA_SUCCESS;
}

ma_result seekFile(ma_vfs *, ma_vfs_file handle, ma_int64 offset, ma_seek_origin origin)
{
	File *file = static_cast<File *>(handle);

	ma_int64 position = offset;
	if (origin == ma_seek_origin_current)
		position += file->position();
	else if (origin == ma_seek_origin_end)
		position += file->size();

	// The files of the game move to the nearest valid position instead of failing.
	// A damaged file can ask for such a position, and the decoder must know that it did not get there.
	if (position < 0 || position > file->size())
		return MA_BAD_SEEK;

	return file->seek(static_cast<Int>(position), File::START) == position ? MA_SUCCESS : MA_BAD_SEEK;
}

ma_result tellFile(ma_vfs *, ma_vfs_file file, ma_int64 *position)
{
	*position = static_cast<File *>(file)->position();
	return MA_SUCCESS;
}

ma_result getFileInfo(ma_vfs *, ma_vfs_file file, ma_file_info *info)
{
	info->sizeInBytes = static_cast<ma_uint64>(static_cast<File *>(file)->size());
	return MA_SUCCESS;
}

ma_vfs_callbacks s_gameFiles = { openFile, nullptr, closeFile, readFile, nullptr, seekFile, tellFile, getFileInfo };
}

AudioFileReader::AudioFileReader()
	: m_decoder(nullptr)
	, m_channelCount(0)
	, m_sampleRate(0)
{
}

AudioFileReader::~AudioFileReader()
{
	close();
}

Bool AudioFileReader::open(const AsciiString& filename)
{
	close();

	if (filename.isEmpty())
		return FALSE;

	// 0 keeps the channels and the sample rate of the file.
	const ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 0, 0);
	ma_decoder *decoder = new ma_decoder;

	return finishOpening(decoder, ma_decoder_init_vfs(&s_gameFiles, filename.str(), &config, decoder) == MA_SUCCESS);
}

Bool AudioFileReader::open(const void *data, UnsignedInt size)
{
	close();

	const ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 0, 0);
	ma_decoder *decoder = new ma_decoder;

	return finishOpening(decoder, ma_decoder_init_memory(data, size, &config, decoder) == MA_SUCCESS);
}

Bool AudioFileReader::finishOpening(ma_decoder *decoder, Bool success)
{
	if (!success)
	{
		delete decoder;
		return FALSE;
	}

	m_decoder = decoder;
	m_channelCount = decoder->outputChannels;
	m_sampleRate = decoder->outputSampleRate;
	return TRUE;
}

void AudioFileReader::close()
{
	if (m_decoder != nullptr)
	{
		ma_decoder_uninit(m_decoder);
		delete m_decoder;
		m_decoder = nullptr;
	}

	m_channelCount = 0;
	m_sampleRate = 0;
}

UnsignedInt64 AudioFileReader::getFrameCount()
{
	ma_uint64 frameCount = 0;
	if (m_decoder == nullptr || ma_decoder_get_length_in_pcm_frames(m_decoder, &frameCount) != MA_SUCCESS)
		return 0;

	return frameCount;
}

UnsignedInt AudioFileReader::getLengthMS()
{
	if (m_sampleRate == 0)
		return 0;

	// Split the division, so a damaged file with a huge frame count does not overflow the multiplication.
	const UnsignedInt64 frameCount = getFrameCount();
	const UnsignedInt64 seconds = frameCount / m_sampleRate;
	if (seconds >= UINT_MAX / 1000)
		return 0;

	return static_cast<UnsignedInt>(seconds * 1000 + frameCount % m_sampleRate * 1000 / m_sampleRate);
}

UnsignedInt AudioFileReader::read(Short *samples, UnsignedInt frameCount)
{
	ma_uint64 framesRead = 0;
	if (m_decoder != nullptr)
		ma_decoder_read_pcm_frames(m_decoder, samples, frameCount, &framesRead);

	return static_cast<UnsignedInt>(framesRead);
}

Bool AudioFileReader::rewind()
{
	return m_decoder != nullptr && ma_decoder_seek_to_pcm_frame(m_decoder, 0) == MA_SUCCESS;
}
