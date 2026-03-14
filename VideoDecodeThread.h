#pragma once

#include <QThread>
#include <QImage>

#include "FfmpegWrappers.h"
#include "ThreadSafeQueue.h"
#include "MasterClock.h"

#include <mutex>
#include <condition_variable>

extern "C"
{
	#include <libavformat/avformat.h>
	#include <libavcodec/avcodec.h>
	#include <libswscale/swscale.h>
	#include <libavutil/imgutils.h>
	#include <libswresample/swresample.h>
}

struct VideoDecodeContext{
	AVCodecContext* videoCodecContext = nullptr;
	ThreadSafeQueue<UniqueAVPacket>* videoPacketQueue = nullptr;
	double timebase{};
	AVPixelFormat videoTargetFrmt = AV_PIX_FMT_RGB24;
	MasterClock* clock = nullptr;
	double avgFps{};
};

class VideoDecodeThread : public QThread
{
Q_OBJECT


public:
	explicit VideoDecodeThread(QObject *parent, VideoDecodeContext ctx);
	void stop();

signals:
    void imgRdy(const QImage& );
	void errorOccurred(const QString &message);

protected:

	void run() override;

private:
	VideoDecodeContext m_ctx;

	std::mutex m_mutex;
	std::condition_variable m_sleepCondition;
};

