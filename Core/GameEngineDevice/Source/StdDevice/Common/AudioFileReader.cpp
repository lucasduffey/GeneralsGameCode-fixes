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

static ma_result readFromFile(ma_decoder *decoder, void *buffer, size_t bytesToRead, size_t *bytesRead)
{
	*bytesRead = 0;

	if (bytesToRead > INT_MAX)
		return MA_INVALID_ARGS;

	const Int count = static_cast<File *>(decoder->pUserData)->read(buffer, static_cast<Int>(bytesToRead));
	if (count < 0)
		return MA_IO_ERROR;

	*bytesRead = static_cast<size_t>(count);
	return count == 0 && bytesToRead != 0 ? MA_AT_END : MA_SUCCESS;
}

static ma_result seekInFile(ma_decoder *decoder, ma_int64 offset, ma_seek_origin origin)
{
	File *file = static_cast<File *>(decoder->pUserData);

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

AudioFileReader::AudioFileReader()
	: m_file(nullptr)
	, m_decoder(nullptr)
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

	m_file = TheFileSystem->openFile(filename.str(), File::READ | File::BINARY | File::STREAMING);
	if (m_file == nullptr)
		return FALSE;

	// 0 keeps the channels and the sample rate of the file.
	const ma_decoder_config config = ma_decoder_config_init(ma_format_s16, 0, 0);
	ma_decoder *decoder = new ma_decoder;

	if (ma_decoder_init(readFromFile, seekInFile, m_file, &config, decoder) != MA_SUCCESS)
	{
		delete decoder;
		close();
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

	if (m_file != nullptr)
	{
		m_file->close();
		m_file = nullptr;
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
