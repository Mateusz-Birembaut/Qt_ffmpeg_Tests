
#pragma once

#include <QWidget>
#include <QLabel>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}


// https://www.cppstories.com/2016/04/custom-deleters-for-c-smart-pointers/

struct AVFormatContextDeleterFunctor{
	void operator()(AVFormatContext* format_context) const{
		avformat_free_context(format_context);
	}
};

struct AVCodecContextDeleterFunctor{
	void operator()(AVCodecContext* codec_context) const{
		avcodec_free_context(&codec_context);
	}
};

struct AVFrameDeleterFunctor{
	void operator()(AVFrame* frame) const {
		av_frame_free(&frame);
	}
};

struct AVPacketDeleterFunctor{
	void operator()(AVPacket* packet) const {
		av_packet_free(&packet);
	}
};



/// @brief Uses ffmpeg to play videos
class MediaPlayer : public QWidget
{
Q_OBJECT

public:

	MediaPlayer(QWidget* parent);


	void load(const QString &videoPath);
	void play();



private:

	int setFormatContext(const QString &path);
	std::optional<int> getVideoStreamId();

	QLabel* m_label = nullptr;

	std::unique_ptr<AVFormatContext, AVFormatContextDeleterFunctor> m_formatContext = nullptr;

	//Vidéo 
	QString m_path{};
	std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> m_videoCodecContext = nullptr;
	std::unique_ptr<AVPacket, AVPacketDeleterFunctor> m_mediaPacket = nullptr;
	std::unique_ptr<AVFrame, AVFrameDeleterFunctor> m_videoFrame = nullptr;
	int m_videoStreamIndex = -1;
	
};
