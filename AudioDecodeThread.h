#pragma once

#include "FfmpegWrappers.h"
#include "ThreadSafeQueue.h"
#include "CustomQAudioDevice.h"
#include "MasterClock.h"

#include <QThread>
#include <QImage>
#include <QAudioSink>

extern "C"
{
	#include <libavformat/avformat.h>
	#include <libavcodec/avcodec.h>
	#include <libswscale/swscale.h>
	#include <libavutil/imgutils.h>
	#include <libswresample/swresample.h>
}

struct AudioDecodeContext {
	AVCodecContext* audioCodecContext = nullptr;
	ThreadSafeQueue<UniqueAVPacket>* audioPacketQueue = nullptr;
	double timebase{};
	int audioTargetSampleRate = 44100;
	int audioTargetChannelCount = 2;
	AVSampleFormat audioTargetSampleFrmt = AV_SAMPLE_FMT_S16;
	CustomQAudioDevice* audioDevice = nullptr;
	MasterClock* clock = nullptr;
};

class AudioDecodeThread : public QThread
{
Q_OBJECT


public:
	explicit AudioDecodeThread(QObject* parent, AudioDecodeContext ctx);

signals:
    void soundRdy();
	void errorOccurred(const QString &message);

protected:

	void run() override;


private:

	SwrContext *initSwrContext();

	AudioDecodeContext m_ctx;



};

