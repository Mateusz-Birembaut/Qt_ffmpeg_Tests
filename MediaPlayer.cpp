#include "MediaPlayer.h"

extern "C"
{
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libswresample/swresample.h>
}

#include <QImage>
#include <QPixmap>
#include <QVBoxLayout>
#include <QLabel>
#include <QApplication>
#include <QThread>
#include <QAudioSink>

#include <iostream>
#include <optional>

MediaPlayer::MediaPlayer(MasterClock* clock, QWidget *parent) : QWidget(parent), m_clock{clock}
{
	QVBoxLayout *layout = new QVBoxLayout(this);
	m_label = new QLabel(this);
	m_label->setScaledContents(true);
	layout->addWidget(m_label);
}

MediaPlayer::~MediaPlayer()
{
	disconnect();
	m_videoDecodeThread->disconnect();

	stopThread(m_demuxThread);

    m_videoPacketQueue.stop();
    m_audioPacketQueue.stop();


	if(m_audioDevice){
		m_audioDevice->stop();
	}

	stopThread(m_audioDecodeThread);
	stopThread(m_videoDecodeThread);



}


QAudioSink* MediaPlayer::initAudioSink(const AudioDecodeContext&  ctx){

	QAudioFormat qtAudioFormat;

	qtAudioFormat.setSampleRate(ctx.audioTargetSampleRate); 
	qtAudioFormat.setChannelCount(ctx.audioTargetChannelCount);

	switch (ctx.audioTargetSampleFrmt) {

	case AV_SAMPLE_FMT_S16:
		qtAudioFormat.setSampleFormat(QAudioFormat::Int16);
		break;
	
	default:
		qDebug() << "format non supporté";
		return nullptr;
	}

	return new QAudioSink(qtAudioFormat, this);
}

CustomQAudioDevice* MediaPlayer::initAudioDevice(){

	CustomQAudioDevice* audioDevice = new CustomQAudioDevice(this);
	audioDevice->open(QIODeviceBase::ReadWrite);
	m_audioSink->start(audioDevice);
	return audioDevice;
}

bool MediaPlayer::setFormatContext(const QString &path)
{

	AVFormatContext *p_rawFormatContext = nullptr;

	// métadonnées comme le nom du format des containers, la durée,
	// open_input alloc la mémoire si on passe un ptr null, et free tout seul en cas d'erreur
	if (avformat_open_input(&p_rawFormatContext, path.toStdString().c_str(), NULL, NULL) != 0)
	{
		std::cout << "Impossible de lire les métadonnées du fichier : " << path.toStdString() << '\n';
		return false;
	}

	m_formatContext = std::unique_ptr<AVFormatContext, AVFormatContextDeleterFunctor>(p_rawFormatContext);
	std::cout << "Format : " << m_formatContext->iformat->long_name << '\n';
	std::cout << "Duration : " << m_formatContext->duration << '\n';

	// infos de chaques streams
	if (avformat_find_stream_info(m_formatContext.get(), NULL) < 0)
	{
		std::cout << "Impossible de lire les données des streams" << '\n';
		return false;
	}
	return true;
}

StreamsID MediaPlayer::setStreamsID()
{
	StreamsID streamsID;
	for (int IStream = 0; IStream < m_formatContext->nb_streams; ++IStream)
	{
		// données du codec de chaque stream
		AVCodecParameters *p_localCodecParameters = m_formatContext->streams[IStream]->codecpar;
		// contexte décodeur qui va être utilisé pour chaque paquets
		const AVCodec *p_localCodec = avcodec_find_decoder(p_localCodecParameters->codec_id);

		if (p_localCodecParameters->codec_type == AVMEDIA_TYPE_VIDEO)
		{
			streamsID.videoStreamId = IStream;

			std::cout << "Codec Vidéo: " << p_localCodec->long_name << '\n';

			//double avg_fps = av_q2d(m_formatContext->streams[IStream]->avg_frame_rate);
			//qDebug() << "Fps moyen de la vidéo : " << avg_fps; 

		}

		if (p_localCodecParameters->codec_type == AVMEDIA_TYPE_AUDIO)
		{
			streamsID.audioStreamId = IStream;

			std::cout << "Codec Audio: " << p_localCodec->long_name << '\n';
		}
	}

	std::cout << "Video id : " << streamsID.videoStreamId << '\n';
	std::cout << "Audio id : " << streamsID.audioStreamId << '\n';
	return streamsID;
}

void MediaPlayer::load(const QString &path)
{

	if (!setFormatContext(path))
	{
		return;
	}

	m_streamsID = setStreamsID();

	if (m_streamsID.videoStreamId == -1)
	{
		std::cout << "Pas de stream vidéo dans ce fichier, impossible de lire le média" << '\n';
		return;
	}

	m_mediaPath = path;

	// données du codec vidéo
	AVCodecParameters *p_localVideoCodecParameters = m_formatContext->streams[m_streamsID.videoStreamId]->codecpar;

	// contexte décodeur qui va être utilisé pour chaque paquets de la vidéo
	const AVCodec *p_localVideoCodec = avcodec_find_decoder(p_localVideoCodecParameters->codec_id);

	if (!p_localVideoCodec)
	{
		std::cout << "Aucun codec compatible pour la vidéo" << '\n';
		return;
	}

	m_videoCodecContext = std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor>(avcodec_alloc_context3(p_localVideoCodec));
	avcodec_parameters_to_context(m_videoCodecContext.get(), p_localVideoCodecParameters);

	if (avcodec_open2(m_videoCodecContext.get(), p_localVideoCodec, NULL) != 0)
	{
		std::cout << "Erreur dans l'initialisation du codec context" << '\n';
		return;
	}

	if (m_streamsID.audioStreamId != -1)
	{

		AVCodecParameters *p_localAudioCodecParameters = m_formatContext->streams[m_streamsID.audioStreamId]->codecpar;
		const AVCodec *p_localAudioCodec = avcodec_find_decoder(p_localAudioCodecParameters->codec_id);

		if (!p_localAudioCodec)
		{
			std::cout << "Aucun codec compatible pour l'audio" << '\n';
			return;
		}

		m_audioCodecContext = std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor>(avcodec_alloc_context3(p_localAudioCodec));

		avcodec_parameters_to_context(m_audioCodecContext.get(), p_localAudioCodecParameters);

		if (avcodec_open2(m_audioCodecContext.get(), p_localAudioCodec, NULL) != 0)
		{
			std::cout << "Erreur dans l'initialisation du codec context" << '\n';
			return;
		}

	}
}

void MediaPlayer::play()
{

	stopThread(m_demuxThread);
	stopThread(m_videoDecodeThread);
	stopThread(m_audioDecodeThread);
	
	if (m_audioSink) {
		m_audioSink->deleteLater();
		m_audioSink = nullptr;
	}
	if (m_audioDevice) {
		m_audioDevice->deleteLater();
		m_audioDevice = nullptr;
	}

	if( m_streamsID.videoStreamId >= 0){
		double timebase = av_q2d(m_formatContext->streams[m_streamsID.videoStreamId]->time_base);
		VideoDecodeContext videoCtx{};
		videoCtx.timebase = timebase;
		videoCtx.videoCodecContext = m_videoCodecContext.get();
		videoCtx.videoPacketQueue = &m_videoPacketQueue;
		videoCtx.clock = m_clock;
		videoCtx.avgFps = av_q2d(m_formatContext->streams[m_streamsID.videoStreamId]->avg_frame_rate);

		m_videoDecodeThread = new VideoDecodeThread(this, videoCtx);
		connect(m_videoDecodeThread, &VideoDecodeThread::imgRdy, this, &MediaPlayer::displayImg);
		m_videoDecodeThread->start();
	}

	if(m_streamsID.audioStreamId >= 0){

		double timebase = av_q2d(m_formatContext->streams[m_streamsID.audioStreamId]->time_base);
		AudioDecodeContext audioCtx{};
		audioCtx.timebase = timebase;
		audioCtx.audioCodecContext = m_audioCodecContext.get();
		audioCtx.audioPacketQueue = &m_audioPacketQueue;

		if(m_clock->tryClaimAudioMaster()){
			audioCtx.clock = m_clock;
		}else {
			audioCtx.clock = nullptr;
		}	

		m_audioSink = initAudioSink(audioCtx);
		m_audioDevice = initAudioDevice();

		audioCtx.audioDevice = m_audioDevice;

		m_audioDecodeThread = new AudioDecodeThread(this, audioCtx);
		m_audioDecodeThread->start();
	}else {
		m_clock->startSystemTimer();
	}


	DemuxContext ctx{};
	ctx.formatContext = m_formatContext.get();
	ctx.streamsID = m_streamsID;
	ctx.videoPacketQueue = &m_videoPacketQueue;
	ctx.audioPacketQueue = &m_audioPacketQueue;

	m_demuxThread = new DemuxThread(this, ctx);
	m_demuxThread->start();

}

void MediaPlayer::displayImg(const QImage& image){

	m_label->setPixmap(QPixmap::fromImage(image));

}

