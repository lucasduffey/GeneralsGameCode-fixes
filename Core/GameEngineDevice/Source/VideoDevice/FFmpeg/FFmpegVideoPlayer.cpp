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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

//////// FFmpegVideoPlayer.cpp ///////////////////////////
// Stephan Vedder, April 2025
/////////////////////////////////////////////////

//----------------------------------------------------------------------------
//         Includes
//----------------------------------------------------------------------------

#include "Lib/BaseType.h"
#include "VideoDevice/FFmpeg/FFmpegVideoPlayer.h"
#include "Common/AudioAffect.h"
#include "Common/AudioQueue.h"
#include "Common/GameAudio.h"
#include "Common/GameMemory.h"
#include "Common/GlobalData.h"
#include "Common/Registry.h"
#include "Common/FileSystem.h"

#include "VideoDevice/FFmpeg/FFmpegFile.h"

extern "C" {
	#include <libavcodec/avcodec.h>
	#include <libavutil/imgutils.h>
	#include <libswresample/swresample.h>
	#include <libswscale/swscale.h>
}

//----------------------------------------------------------------------------
//         Externals
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Defines
//----------------------------------------------------------------------------
#define VIDEO_LANG_PATH_FORMAT "Data/%s/Movies/%s.%s"
#define VIDEO_PATH	"Data\\Movies"
#define VIDEO_EXT		"bik"



//----------------------------------------------------------------------------
//         Private Types
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Private Data
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Public Data
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Private Prototypes
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Private Functions
//----------------------------------------------------------------------------



//----------------------------------------------------------------------------
//         Public Functions
//----------------------------------------------------------------------------


//============================================================================
// FFmpegVideoPlayer::FFmpegVideoPlayer
//============================================================================

FFmpegVideoPlayer::FFmpegVideoPlayer()
{

}

//============================================================================
// FFmpegVideoPlayer::~FFmpegVideoPlayer
//============================================================================

FFmpegVideoPlayer::~FFmpegVideoPlayer()
{
	deinit();
}

//============================================================================
// FFmpegVideoPlayer::init
//============================================================================

void	FFmpegVideoPlayer::init()
{
	// Need to load the stuff from the ini file.
	VideoPlayer::init();
}

//============================================================================
// FFmpegVideoPlayer::deinit
//============================================================================

void FFmpegVideoPlayer::deinit()
{
	VideoPlayer::deinit();
}

//============================================================================
// FFmpegVideoPlayer::reset
//============================================================================

void	FFmpegVideoPlayer::reset()
{
	VideoPlayer::reset();
}

//============================================================================
// FFmpegVideoPlayer::update
//============================================================================

void	FFmpegVideoPlayer::update()
{
	VideoPlayer::update();

}

//============================================================================
// FFmpegVideoPlayer::loseFocus
//============================================================================

void	FFmpegVideoPlayer::loseFocus()
{
	VideoPlayer::loseFocus();
}

//============================================================================
// FFmpegVideoPlayer::regainFocus
//============================================================================

void	FFmpegVideoPlayer::regainFocus()
{
	VideoPlayer::regainFocus();
}

//============================================================================
// FFmpegVideoPlayer::createStream
//============================================================================

VideoStreamInterface* FFmpegVideoPlayer::createStream( File* file )
{

	if ( file == nullptr )
	{
		return nullptr;
	}

	FFmpegFile* ffmpegHandle = NEW FFmpegFile();
	if(!ffmpegHandle->open(file))
	{
		delete ffmpegHandle;
		return nullptr;
	}

	FFmpegVideoStream *stream = NEW FFmpegVideoStream(ffmpegHandle);
	if (stream->m_frame == nullptr)
	{
		DEBUG_LOG(("FFmpegVideoPlayer::createStream() - The file has no picture"));
		stream->close();
		return nullptr;
	}

	stream->m_next = m_firstStream;
	stream->m_player = this;
	m_firstStream = stream;

	stream->setVolume(TheAudio->getVolume(AudioAffect_Speech));

	return stream;
}

//============================================================================
// FFmpegVideoPlayer::open
//============================================================================

VideoStreamInterface*	FFmpegVideoPlayer::open( AsciiString movieTitle )
{
	VideoStreamInterface*	stream = nullptr;

	const Video* pVideo = getVideo(movieTitle);
	if (pVideo) {
		DEBUG_LOG(("FFmpegVideoPlayer::createStream() - About to open bink file"));

		if (TheGlobalData->m_modDir.isNotEmpty())
		{
			char filePath[ _MAX_PATH ];
			snprintf( filePath, ARRAY_SIZE(filePath), "%s%s\\%s.%s", TheGlobalData->m_modDir.str(), VIDEO_PATH, pVideo->m_filename.str(), VIDEO_EXT );
			File* file =  TheFileSystem->openFile(filePath);
			DEBUG_ASSERTLOG(!file, ("opened bink file %s", filePath));
			if (file)
			{
				return createStream( file );
			}
		}

		char localizedFilePath[ _MAX_PATH ];
		snprintf( localizedFilePath, ARRAY_SIZE(localizedFilePath), VIDEO_LANG_PATH_FORMAT, GetRegistryLanguage().str(), pVideo->m_filename.str(), VIDEO_EXT );
		File* file =  TheFileSystem->openFile(localizedFilePath);
		DEBUG_ASSERTLOG(!file, ("opened localized bink file %s", localizedFilePath));
		if (!file)
		{
			char filePath[ _MAX_PATH ];
			snprintf( filePath, ARRAY_SIZE(filePath), "%s\\%s.%s", VIDEO_PATH, pVideo->m_filename.str(), VIDEO_EXT );
			file = TheFileSystem->openFile(filePath);
			DEBUG_ASSERTLOG(!file, ("opened bink file %s", filePath));
		}

		DEBUG_LOG(("FFmpegVideoPlayer::createStream() - About to create stream"));
		stream = createStream( file );
	}

	return stream;
}

//============================================================================
// FFmpegVideoPlayer::load
//============================================================================

VideoStreamInterface*	FFmpegVideoPlayer::load( AsciiString movieTitle )
{
	return open(movieTitle); // load() used to have the same body as open(), so I'm combining them.  Munkee.
}

//============================================================================
// FFmpegVideoPlayer::setVolume
//============================================================================

void FFmpegVideoPlayer::setVolume( Real volume )
{
	for ( VideoStreamInterface* stream = firstStream(); stream != nullptr; stream = stream->next() )
		static_cast<FFmpegVideoStream*>( stream )->setVolume( volume );
}

//============================================================================
// FFmpegVideoStream::FFmpegVideoStream
//============================================================================

FFmpegVideoStream::FFmpegVideoStream(FFmpegFile* file)
: m_ffmpegFile(file)
{
	m_ffmpegFile->setFrameCallback(onFrame);
	m_ffmpegFile->setUserData(this);
	m_frameCount = std::max(m_ffmpegFile->getNumFrames(), 1);

	openAudio();
	decodeNextFrame();

	m_startTime = Clock::now();
	if (m_audioQueue)
		m_audioQueue->start();
}

//============================================================================
// FFmpegVideoStream::~FFmpegVideoStream
//============================================================================

FFmpegVideoStream::~FFmpegVideoStream()
{
	delete m_audioQueue;
	swr_free(&m_swrContext);
	av_frame_free(&m_frame);
	sws_freeContext(m_swsContext);
	delete m_ffmpegFile;
}

//============================================================================
// FFmpegVideoStream::openAudio
//============================================================================

void FFmpegVideoStream::openAudio()
{
	if (!m_ffmpegFile->hasAudio())
		return;

	m_audioQueue = TheAudio->createQueue(m_ffmpegFile->getNumChannels(), m_ffmpegFile->getSampleRate());
	if (m_audioQueue == nullptr)
		DEBUG_LOG(("FFmpegVideoStream::openAudio() - The movie plays without sound"));
}

//============================================================================
// FFmpegVideoStream::playAudio
//============================================================================

void FFmpegVideoStream::playAudio(const AVFrame *frame)
{
	const int channelCount = frame->ch_layout.nb_channels;
	if (channelCount != m_ffmpegFile->getNumChannels() || frame->sample_rate != m_ffmpegFile->getSampleRate())
		return;

	if (m_swrContext == nullptr)
	{
		// Only the type of the samples and their order change.
		swr_alloc_set_opts2(&m_swrContext, &frame->ch_layout, AV_SAMPLE_FMT_FLT, frame->sample_rate,
			&frame->ch_layout, static_cast<AVSampleFormat>(frame->format), frame->sample_rate, 0, nullptr);
		if (m_swrContext == nullptr || swr_init(m_swrContext) < 0)
		{
			DEBUG_LOG(("FFmpegVideoStream::playAudio() - Cannot convert the sound"));
			swr_free(&m_swrContext);
			delete m_audioQueue;
			m_audioQueue = nullptr;
			return;
		}
	}

	m_audioBuffer.resize(static_cast<size_t>(frame->nb_samples) * channelCount);
	uint8_t *output = reinterpret_cast<uint8_t *>(m_audioBuffer.data());
	const int count = swr_convert(m_swrContext, &output, frame->nb_samples,
		const_cast<const uint8_t **>(frame->extended_data), frame->nb_samples);
	if (count > 0)
		m_audioQueue->add(m_audioBuffer.data(), count);
}

//============================================================================
// FFmpegVideoStream::setVolume
//============================================================================

void FFmpegVideoStream::setVolume( Real volume )
{
	// Movies are a little quieter than speech, as with Bink.
	if (m_audioQueue)
		m_audioQueue->setVolume(volume * 0.8f);
}

//============================================================================
// FFmpegVideoStream::onFrame
//============================================================================

void FFmpegVideoStream::onFrame(AVFrame *frame, int stream_idx, int stream_type, void *user_data)
{
	FFmpegVideoStream *videoStream = static_cast<FFmpegVideoStream *>(user_data);
	if (stream_type == AVMEDIA_TYPE_VIDEO) {
		av_frame_free(&videoStream->m_frame);
		videoStream->m_frame = av_frame_clone(frame);
		videoStream->m_gotFrame = true;
	}
	else if (videoStream->m_audioQueue != nullptr && !videoStream->m_isSkipping
		&& stream_idx == videoStream->m_ffmpegFile->getAudioStreamIndex()) {
		videoStream->playAudio(frame);
	}
}

//============================================================================
// FFmpegVideoStream::decodeNextFrame
//============================================================================

Bool FFmpegVideoStream::decodeNextFrame()
{
	m_gotFrame = false;
	while (!m_gotFrame)
	{
		if (!m_ffmpegFile->decodePacket())
			return false;
	}
	return true;
}

//============================================================================
// FFmpegVideoStream::getFrameOffset
//============================================================================

FFmpegVideoStream::Clock::duration FFmpegVideoStream::getFrameOffset( Int index ) const
{
	const double frameRate = m_ffmpegFile->getFrameRate();
	const std::chrono::duration<double> offset(frameRate > 0.0 ? index / frameRate : 0.0);
	return std::chrono::duration_cast<Clock::duration>(offset);
}

//============================================================================
// FFmpegVideoStream::update
//============================================================================

void FFmpegVideoStream::update()
{
}

//============================================================================
// FFmpegVideoStream::isFrameReady
//============================================================================

Bool FFmpegVideoStream::isFrameReady()
{
	return Clock::now() - m_startTime >= getFrameOffset(m_frameIndex);
}

//============================================================================
// FFmpegVideoStream::frameDecompress
//============================================================================

void FFmpegVideoStream::frameDecompress()
{
	// The frame is already decoded.
}

//============================================================================
// FFmpegVideoStream::frameRender
//============================================================================

void FFmpegVideoStream::frameRender( VideoBuffer *buffer )
{
	if (buffer == nullptr) {
		return;
	}

	if (m_frame == nullptr) {
		return;
	}

	AVPixelFormat dst_pix_fmt;

	switch (buffer->format()) {
		case VideoBuffer::TYPE_R8G8B8:
			dst_pix_fmt = AV_PIX_FMT_RGB24;
			break;
		case VideoBuffer::TYPE_X8R8G8B8:
			dst_pix_fmt = AV_PIX_FMT_BGR0;
			break;
		case VideoBuffer::TYPE_R5G6B5:
			dst_pix_fmt = AV_PIX_FMT_RGB565;
			break;
		case VideoBuffer::TYPE_X1R5G5B5:
			dst_pix_fmt = AV_PIX_FMT_RGB555;
			break;
		default:
			return;
	}

	m_swsContext = sws_getCachedContext(m_swsContext,
		m_frame->width,
		m_frame->height,
		static_cast<AVPixelFormat>(m_frame->format),
		buffer->width(),
		buffer->height(),
		dst_pix_fmt,
		SWS_BICUBIC,
		nullptr,
		nullptr,
		nullptr);

	if (m_swsContext == nullptr) {
		DEBUG_LOG(("Failed to convert the format of the frame"));
		return;
	}

	// The converter writes whole blocks and so a little beyond the end of a line. It gets memory of its own for that.
	const int lineSize = av_image_get_linesize(dst_pix_fmt, buffer->width(), 0);
	const int stride = FFALIGN(lineSize + 64, 64);
	m_picture.resize(static_cast<size_t>(stride) * buffer->height() + 64);
	uint8_t *picture = reinterpret_cast<uint8_t *>(FFALIGN(reinterpret_cast<uintptr_t>(m_picture.data()), 64));
	uint8_t *dst_data[] = { picture, nullptr, nullptr, nullptr };
	const int dst_strides[] = { stride, 0, 0, 0 };
	if (sws_scale(m_swsContext, m_frame->data, m_frame->linesize, 0, m_frame->height, dst_data, dst_strides) < 0) {
		DEBUG_LOG(("Failed to scale frame"));
		return;
	}

	uint8_t *buffer_data = static_cast<uint8_t *>(buffer->lock());
	if (buffer_data == nullptr) {
		DEBUG_LOG(("Failed to lock videobuffer"));
		return;
	}

	for (UnsignedInt y = 0; y < buffer->height(); ++y)
		memcpy(buffer_data + y * buffer->pitch(), picture + y * static_cast<size_t>(stride), lineSize);

	buffer->unlock();
}

//============================================================================
// FFmpegVideoStream::frameNext
//============================================================================

void FFmpegVideoStream::frameNext()
{
	if (m_frameIndex + 1 < m_frameCount)
	{
		if (decodeNextFrame())
			++m_frameIndex;
		else
			m_frameCount = m_frameIndex + 1; // The file is shorter than it claims. Who waits for the last frame must not wait forever.
		return;
	}

	// After the last frame comes the first one again.
	m_startTime += getFrameOffset(m_frameCount);
	returnToStart();
}

//============================================================================
// FFmpegVideoStream::returnToStart
//============================================================================

void FFmpegVideoStream::returnToStart()
{
	if (m_audioQueue)
		m_audioQueue->clear();

	m_frameIndex = 0;
	if (!m_ffmpegFile->rewind() || !decodeNextFrame())
		m_frameCount = 1; // The picture stays as it is
}

//============================================================================
// FFmpegVideoStream::frameIndex
//============================================================================

Int FFmpegVideoStream::frameIndex()
{
	return m_frameIndex;
}

//============================================================================
// FFmpegVideoStream::totalFrames
//============================================================================

Int	FFmpegVideoStream::frameCount()
{
	return m_frameCount;
}

//============================================================================
// FFmpegVideoStream::frameGoto
//============================================================================

void FFmpegVideoStream::frameGoto( Int index )
{
	index = std::max(0, std::min(index, m_frameCount - 1));

	// Only the first frame can be found directly.
	m_isSkipping = true;
	if (index < m_frameIndex)
		returnToStart();
	while (m_frameIndex < index && m_frameIndex + 1 < m_frameCount)
		frameNext();
	m_isSkipping = false;

	m_startTime = Clock::now() - getFrameOffset(m_frameIndex);
	if (m_audioQueue)
		m_audioQueue->clear();
}

//============================================================================
// VideoStream::height
//============================================================================

Int		FFmpegVideoStream::height()
{
	return m_ffmpegFile->getHeight();
}

//============================================================================
// VideoStream::width
//============================================================================

Int		FFmpegVideoStream::width()
{
	return m_ffmpegFile->getWidth();
}


