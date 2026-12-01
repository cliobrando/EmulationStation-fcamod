#pragma once
#ifndef ES_CORE_COMPONENTS_MPP_VIDEO_PLAYER_H
#define ES_CORE_COMPONENTS_MPP_VIDEO_PLAYER_H

#ifdef HAVE_MPP

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <memory>
#include <cstdint>

struct VideoContext;
struct AVFormatContext;
struct AVCodecContext;
struct AVBSFContext;
struct AVPacket;
struct AVFrame;
struct SwsContext;
struct SwrContext;

// Hardware H.264 playback for VideoVlcComponent on Rockchip SoCs: libavformat
// demuxes, MPP decodes on the VPU, libswscale converts NV12 to RGBA into the
// same double-buffered VideoContext surfaces VLC writes to. Audio (if asked
// for) is decoded with libavcodec and played on its own SDL audio device.
struct MixStream;

class MppVideoPlayer
{
public:
	// Zero-copy output: the RGA converts each frame into one of these dma-bufs,
	// which the renderer imports as textures, so frames are not uploaded.
	static const int ZC_BUFFERS = 4;
	bool zeroCopy() const { return mZeroCopy; }
	int  takeFrame();				// newest converted frame to show, -1: none yet
	void disableZeroCopy();			// the renderer cannot import the buffers: copy frames, for the rest of the run
	int  frameFd(int index) const { return mZcFd[index]; }

	// Returns nullptr when the file can't be played this way (no VPU access,
	// not H.264, open error); the caller then falls back to VLC.
	static MppVideoPlayer* open(const std::string& path);
	static bool isAvailable();

	~MppVideoPlayer();

	int width() const { return mWidth; }
	int height() const { return mHeight; }
	bool hasAudio() const { return mAudioStream >= 0; }

	// Starts the decoder thread. Frames are converted to outWidth x outHeight
	// RGBA into ctx->surfaces. startTime is in seconds.
	void start(VideoContext* ctx, int outWidth, int outHeight, bool withAudio, double startTime);

	// True once the last frame has been shown; restart() plays it again.
	bool ended() const { return mEnded; }
	void restart();

private:
	MppVideoPlayer();

	bool openFile(const std::string& path);
	bool initDecoder();
	bool initAudio();
	void threadProc();
	bool playOnce();
	bool sendVideoPacket(AVPacket* pkt, bool eos);
	bool drainFrames(bool waitForEos);
	void presentFrame(void* frame);
	void decodeAudio(AVPacket* pkt);
	void rewind();
	void closeAudio();

	AVFormatContext*	mFormat;
	AVBSFContext*		mBsf;
	AVCodecContext*		mAudioCodec;
	AVPacket*			mPacket;
	AVFrame*			mAudioFrame;
	SwsContext*			mSws;
	bool				mUseRga;
	SwrContext*			mSwr;
	int					mVideoStream;
	int					mAudioStream;
	int					mWidth;
	int					mHeight;

	void*				mMpp;		// MppCtx
	void*				mMpi;		// MppApi*
	void*				mFrameGroup;	// MppBufferGroup
	bool				mFrameEos;

	unsigned int		mAudioDevice;	// SDL_AudioDeviceID, only when ES's mixer is not open
	std::shared_ptr<MixStream>	mMix;	// sound mixed into ES's own SDL_mixer output
	void				closeMix();
	std::vector<int16_t>	mAudioTail;		// the sound queued last, for the fade-out
	int					mFadeIn;		// frames of the fade-in done
	int					mAudioRate;		// output rate of the sound device
	bool				mWithAudio;

	VideoContext*		mContext;
	int					mOutWidth;
	int					mOutHeight;
	double				mStartTime;

	// wall clock (ms, SDL ticks) at which pts 0 is shown; < 0 until the first frame
	long long			mClockStart;
	long long			mFirstPts;

	std::thread			mThread;
	std::mutex			mLock;
	std::condition_variable mWake;
	std::atomic<bool>	mStop;

	bool				initZeroCopy();
	void*				mZcGroup;		// MppBufferGroup
	void*				mZcBuf[ZC_BUFFERS];
	int					mZcFd[ZC_BUFFERS];
	std::atomic<bool>	mZeroCopy;
	bool				mZcTried;
	int					mZcReady, mZcShown, mZcPrev;
	std::mutex			mZcLock;
	std::atomic<bool>	mEnded;
	bool				mRestart;
};

#endif // HAVE_MPP
#endif // ES_CORE_COMPONENTS_MPP_VIDEO_PLAYER_H
