
#pragma once

#include "DemuxThread.h"
#include "FfmpegWrappers.h"
#include "AudioDecodeThread.h"
#include "VideoDecodeThread.h"
#include "ThreadSafeQueue.h"
#include "CustomQAudioDevice.h"
#include "MasterClock.h"

#include <QAudioSink>
#include <QWidget>
#include <QLabel>
#include <QAudioSink>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}




/// @brief Uses ffmpeg to play videos
class MediaPlayer : public QWidget
{
Q_OBJECT


public:

	MediaPlayer(MasterClock* clock, QWidget* parent);
	~MediaPlayer();

	void load(const QString &videoPath);
	void play();



private:

	template<typename T>
	void stopThread(T*& thread){
		if (thread) {
			thread->requestInterruption();
			thread->quit();
			thread->wait();
			thread = nullptr;
		}
	}

	void stopThread(VideoDecodeThread*& thread) {
		if (thread) {
			thread->stop(); 
			thread->quit();
			thread->wait();
			thread = nullptr;
		}
	}


	QAudioSink *initAudioSink(const AudioDecodeContext& ctx);
	CustomQAudioDevice* initAudioDevice();

	bool setFormatContext(const QString &path);
	StreamsID setStreamsID();

	void displayImg(const QImage& image);


	QString m_mediaPath{};
	StreamsID m_streamsID{};

	MasterClock* m_clock = nullptr;

	QAudioSink* m_audioSink = nullptr;
	CustomQAudioDevice* m_audioDevice = nullptr;

	QLabel* m_label = nullptr;

    std::unique_ptr<AVFormatContext, AVFormatContextDeleterFunctor> m_formatContext = nullptr;
    std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> m_videoCodecContext = nullptr;
    std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> m_audioCodecContext = nullptr;

    ThreadSafeQueue<UniqueAVPacket> m_audioPacketQueue;
    ThreadSafeQueue<UniqueAVPacket> m_videoPacketQueue;

    DemuxThread* m_demuxThread = nullptr;
    VideoDecodeThread* m_videoDecodeThread = nullptr;
    AudioDecodeThread* m_audioDecodeThread = nullptr;


	
};
