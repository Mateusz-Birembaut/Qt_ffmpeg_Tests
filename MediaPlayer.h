
#pragma once

#include "AudioThread.h"
#include "DecodeThread.h"
#include "FfmpegWrappers.h"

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

	void load(const QString &videoPath);
	void play();



private:

	bool setFormatContext(const QString &path);
	StreamsID setStreamsID();

	void displayImg(const QImage& image);

	QString m_mediaPath{};

	std::unique_ptr<AVFormatContext, AVFormatContextDeleterFunctor> m_formatContext = nullptr;
	std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> m_videoCodecContext = nullptr;
	std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> m_audioCodecContext = nullptr;

	StreamsID m_streamsID{};

	DecodeThread* m_decodeThread = nullptr;
	AudioThread* m_audioThread = nullptr;

	QLabel* m_label = nullptr;
	
};
