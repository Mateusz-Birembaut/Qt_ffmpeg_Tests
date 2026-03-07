#pragma once

#include "ThreadSafeQueue.h"

#include "FfmpegWrappers.h"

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


struct DemuxContext {
    AVFormatContext* formatContext = nullptr;
	StreamsID streamsID{};
	ThreadSafeQueue<UniqueAVPacket>* videoPacketQueue;
	ThreadSafeQueue<UniqueAVPacket>* audioPacketQueue;
};


class DemuxThread : public QThread
{
Q_OBJECT


public:
	explicit DemuxThread(QObject* parent, DemuxContext ctx);
	SwrContext* initSwrContext();

signals:
    void imgRdy(QImage);
	void errorOccurred(const QString &message);

protected:
	void run() override;


private:
	DemuxContext m_ctx;
};

