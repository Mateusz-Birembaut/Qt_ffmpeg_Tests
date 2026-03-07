#pragma once

#include <QThread>
#include <QImage>

extern "C"
{
	#include <libavformat/avformat.h>
	#include <libavcodec/avcodec.h>
	#include <libswscale/swscale.h>
	#include <libavutil/imgutils.h>
	#include <libswresample/swresample.h>
	}

struct StreamsID
{
	int videoStreamId = -1;
	int audioStreamId = -1;
};


struct DecodeContext {
    AVFormatContext* formatContext = nullptr;
	StreamsID streamsID{};

    AVCodecContext* audioCodecContext = nullptr;
    //AudioThread* audioThread = nullptr;
	int audioTargetSampleRate = 44100;
	int audioTargetChannelCount = 2;
	AVSampleFormat audioTargetSampleFrmt = AV_SAMPLE_FMT_S16;

	AVCodecContext* videoCodecContext = nullptr;
	AVPixelFormat videoTargetFrmt = AV_PIX_FMT_RGB24;
};


class DecodeThread : public QThread
{
Q_OBJECT


public:
	explicit DecodeThread(QObject* parent, DecodeContext ctx);
	SwrContext* initSwrContext();

signals:
    void imgRdy(QImage);
	void errorOccurred(const QString &message);

protected:
	void run() override;


private:
	DecodeContext m_ctx;
};

