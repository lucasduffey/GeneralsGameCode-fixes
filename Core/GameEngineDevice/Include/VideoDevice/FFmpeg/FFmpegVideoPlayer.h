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

//////// FFmpegVideoPlayer.h ///////////////////////////
// Stephan Vedder, April 2025
/////////////////////////////////////////////////

#pragma once

//----------------------------------------------------------------------------
//           Includes
//----------------------------------------------------------------------------

#include "GameClient/VideoPlayer.h"

#include <chrono>
#include <vector>

//----------------------------------------------------------------------------
//           Forward References
//----------------------------------------------------------------------------

class AudioQueue;
class FFmpegFile;
struct AVFrame;
struct SwrContext;
struct SwsContext;

//----------------------------------------------------------------------------
//           Type Defines
//----------------------------------------------------------------------------

//===============================
// FFmpegVideoStream
//===============================

class FFmpegVideoStream : public VideoStream
{
	friend class FFmpegVideoPlayer;

	protected:
		typedef std::chrono::steady_clock Clock;

		AVFrame 		*m_frame = nullptr;		///< Current frame
		SwsContext 		*m_swsContext = nullptr;///< SWSContext for scaling
		std::vector<UnsignedByte> m_picture;	///< Scaled frame
		FFmpegFile		*m_ffmpegFile;			///< Owned
		Bool 			m_gotFrame = false;		///< Has the decoder given the next frame
		Bool			m_isSkipping = false;	///< Go to a later frame without the sound of those before it
		Int				m_frameIndex = 0;		///< Zero based index of the current frame
		Int				m_frameCount = 0;
		Clock::time_point m_startTime;			///< When the frame with index 0 was or would have been due

		AudioQueue		*m_audioQueue = nullptr;///< Plays the sound, null if there is none
		SwrContext		*m_swrContext = nullptr;///< Converts the sound for the queue
		std::vector<float> m_audioBuffer;		///< Converted sound

		FFmpegVideoStream(FFmpegFile* file);																///< only FFmpegVideoPlayer can create these
		virtual ~FFmpegVideoStream() override;

		static void onFrame(AVFrame *frame, int stream_idx, int stream_type, void *user_data);
		void openAudio();
		void playAudio(const AVFrame *frame);
		Bool decodeNextFrame();
		void returnToStart();
		Clock::duration getFrameOffset( Int index ) const;	///< Time from the first frame to this one
		void setVolume( Real volume );
	public:

		virtual void update() override;											///< Update stream

		virtual Bool	isFrameReady() override;								///< Is the frame ready to be displayed
		virtual void	frameDecompress() override;						///< Render current frame in to buffer
		virtual void	frameRender( VideoBuffer *buffer ) override; ///< Render current frame in to buffer
		virtual void	frameNext() override;									///< Advance to next frame
		virtual Int		frameIndex() override;									///< Returns zero based index of current frame
		virtual Int		frameCount() override;									///< Returns the total number of frames in the stream
		virtual void	frameGoto( Int index ) override;							///< Go to the spcified frame index
		virtual Int		height() override;											///< Return the height of the video
		virtual Int		width() override;											///< Return the width of the video


};

//===============================
// FFmpegVideoPlayer
//===============================
/**
  *	FFmpeg video playback code.
	*/
//===============================

class FFmpegVideoPlayer : public VideoPlayer
{

	protected:

		VideoStreamInterface* createStream( File* file );

	public:

		// subsytem requirements
		virtual void	init() override;														///< Initialize video playback code
		virtual void	reset() override;													///< Reset video playback
		virtual void	update() override;													///< Services all audio tasks. Should be called frequently

		virtual void	deinit() override;													///< Close down player


		FFmpegVideoPlayer();
		virtual ~FFmpegVideoPlayer() override;

		// service
		virtual void	loseFocus() override;											///< Should be called when application loses focus
		virtual void	regainFocus() override;										///< Should be called when application regains focus

		virtual VideoStreamInterface*	open( AsciiString movieTitle ) override;	///< Open video file for playback
		virtual VideoStreamInterface*	load( AsciiString movieTitle ) override;	///< Load video file in to memory for playback

		virtual void notifyVideoPlayerOfNewProvider( Bool nowHasValid ) override {} // Bink only
		virtual void setVolume( Real volume ) override;
};


//----------------------------------------------------------------------------
//           Inlining
//----------------------------------------------------------------------------
