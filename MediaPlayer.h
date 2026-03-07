
#pragma once

#include "DemuxThread.h"
#include "FfmpegWrappers.h"
#include "AudioDecodeThread.h"
#include "VideoDecodeThread.h"
#include "ThreadSafeQueue.h"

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

	MediaPlayer(QWidget* parent);
	~MediaPlayer();

	void load(const QString &videoPath);
	void play();



private:

	bool setFormatContext(const QString &path);
	StreamsID setStreamsID();

	void displayImg(const QImage& image);

	void stopThread(QThread **thread);

	void stopThread(QThread* thread);


	QLabel* m_label = nullptr;

	QString m_mediaPath{};
	
	std::unique_ptr<AVFormatContext, AVFormatContextDeleterFunctor> m_formatContext = nullptr;
	std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> m_videoCodecContext = nullptr;
	std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> m_audioCodecContext = nullptr;

	StreamsID m_streamsID{};

	ThreadSafeQueue<UniqueAVPacket> m_audioPacketQueue;
	ThreadSafeQueue<UniqueAVPacket> m_videoPacketQueue;

	DemuxThread* m_demuxThread = nullptr;
	AudioDecodeThread* m_audioDecodeThread = nullptr;
	VideoDecodeThread* m_videoDecodeThread = nullptr;



	
};
