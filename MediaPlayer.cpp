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

MediaPlayer::MediaPlayer(QWidget *parent) : QWidget(parent)
{

	QVBoxLayout *layout = new QVBoxLayout(this);
	m_label = new QLabel(this);
	m_label->setScaledContents(true);
	layout->addWidget(m_label);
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

StreamsID MediaPlayer::getStreamsID()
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
			std::cout << "Codec Vidéo: " << p_localCodec->long_name << '\n';
			streamsID.videoStreamId = IStream;
		}

		if (p_localCodecParameters->codec_type == AVMEDIA_TYPE_AUDIO)
		{
			std::cout << "Codec Audio: " << p_localCodec->long_name << '\n';
			streamsID.audioStreamId = IStream;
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

	m_streamsID = getStreamsID();

	if (m_streamsID.videoStreamId == -1)
	{
		std::cout << "Pas de stream vidéo dans ce fichier, impossible de lire le média" << '\n';
		return;
	}

	m_path = path;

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
	auto mediaPacket = std::unique_ptr<AVPacket, AVPacketDeleterFunctor>(av_packet_alloc());

	auto videoFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // frame ffmpeg a convertir
	auto videoFrameRGB = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // va contenir la frame ffmpeg converti en RGB888 (RGB24)
	videoFrameRGB->format = AV_PIX_FMT_RGB24;
	videoFrameRGB->width = m_videoCodecContext->width;
	videoFrameRGB->height = m_videoCodecContext->height;

	auto audioFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio frame ffmpeg
	auto audioFrame16B = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio converti en 44100hz stereo 16 bit entrelacé
	audioFrame16B->format = AV_SAMPLE_FMT_S16;
	audioFrame16B->sample_rate = m_audioSampleRate;
	av_channel_layout_default(&audioFrame16B->ch_layout, m_audioChannelsCount);

	if (mediaPacket == nullptr)
	{
		std::cout << "Erreur lors de l'allocation de la mémoire pour le paquet" << '\n';
		return;
	}

	if (videoFrame == nullptr)
	{
		std::cout << "Erreur lors de l'allocation de la mémoire pour la frame" << '\n';
		return;
	}

	if (audioFrame == nullptr)
	{
		std::cout << "Erreur lors de l'allocation de la mémoire pour la frame" << '\n';
		return;
	}

	double avg_fps = av_q2d(m_formatContext->streams[m_streamsID.videoStreamId]->avg_frame_rate);
	std::cout << "Avg FPS : " << avg_fps << '\n';

	double timebase = av_q2d(m_formatContext->streams[m_streamsID.videoStreamId]->time_base);
	double time_prev_img{};

	// creation de l'audio sink au format voulu 
	QIODevice* audioDevice;
	if(!m_audioSink){
		QAudioFormat qtAudioFormat;
		qtAudioFormat.setSampleRate(m_audioSampleRate); 
		qtAudioFormat.setChannelCount(m_audioChannelsCount);
		qtAudioFormat.setSampleFormat(QAudioFormat::Int16);
		m_audioSink = new QAudioSink( qtAudioFormat, this);
		m_audioSink->setBufferSize(327680);
	}
	audioDevice = m_audioSink->start();

	// context pour convertir l'audio
	SwrContext* swrContext = nullptr;

	// format audio pour la sortie du convertisseur audio
	AVChannelLayout audioOutput;
	av_channel_layout_default(&audioOutput, m_audioChannelsCount);
	AVSampleFormat outputSampleFormat = AV_SAMPLE_FMT_S16;

	// Convertisseur, out format défini juste avant et celui en entrée dans audioContext 
	swr_alloc_set_opts2(&swrContext, 
		&audioOutput, 
		outputSampleFormat, 
		m_audioSampleRate, 
		&m_audioCodecContext->ch_layout, 
		m_audioCodecContext->sample_fmt, 
		m_audioCodecContext->sample_rate, 
		0, nullptr);

	if (swr_init(swrContext) != 0) {
		std::cout << "Erreur lors de l'initialisation de SwrContext" << '\n';
		return;
	}

	av_frame_get_buffer(videoFrameRGB.get(), 0);

	SwsContext *swsContext = nullptr;

	// parcours le stream de paquet

	while (av_read_frame(m_formatContext.get(), mediaPacket.get()) >= 0)
	{ // paquet init mais contient aucune données

		if (mediaPacket->stream_index == m_streamsID.audioStreamId)
		{
			if (avcodec_send_packet(m_audioCodecContext.get(), mediaPacket.get()) != 0)
			{ // image compressée
				std::cout << "Erreur lors de la récupération des données brutes du paquet audio" << '\n';
				return;
			}else {
				while(avcodec_receive_frame(m_audioCodecContext.get(), audioFrame.get()) == 0){

					if( swr_convert_frame(swrContext, audioFrame16B.get(), audioFrame.get()) != 0){
						std::cout << "Erreur lors de la conversion de la frame audio" << '\n';
						return;
					}

					int dataSize = av_samples_get_buffer_size(nullptr, audioFrame16B->ch_layout.nb_channels, audioFrame16B->nb_samples, static_cast<AVSampleFormat>(audioFrame16B->format), 1);
					audioDevice->write(reinterpret_cast<const char*>(audioFrame16B->data[0]), dataSize);
					
					av_frame_unref(audioFrame16B.get());

                    audioFrame16B->format = AV_SAMPLE_FMT_S16;
                    audioFrame16B->sample_rate = m_audioSampleRate;
                    av_channel_layout_default(&audioFrame16B->ch_layout, m_audioChannelsCount);

				}
			}
		}

		if (mediaPacket->stream_index == m_streamsID.videoStreamId)
		{

			if (avcodec_send_packet(m_videoCodecContext.get(), mediaPacket.get()) != 0)
			{ // image compressée

				std::cout << "Erreur lors de la récupération des données brutes du paquet video" << '\n';
				return;
			};

			while (avcodec_receive_frame(m_videoCodecContext.get(), videoFrame.get()) == 0)
			{ // parcours toutes les images du paquet

				// si on a une vidéo qui mélange les fps, utiliser avg frame rate sera pas bon
				// la on attend le temps entre les deux frames

				double time_current_img = videoFrame->pts * timebase;
				double delay_s = time_current_img - time_prev_img;
				int delay_ms = delay_s < 0 ? 0.0 : int(1000.0 * delay_s);
				time_prev_img = time_current_img;

				std::cout << "PTS time : " << time_current_img << '\n';

				const char *colorspace = av_color_space_name(videoFrame.get()->colorspace);
				std::cout << colorspace << '\n';

				const char *pixFormat = av_get_pix_fmt_name(static_cast<AVPixelFormat>(videoFrame.get()->format));
				std::cout << pixFormat << '\n';

				// recréer un context seulement si les params ont changé

				swsContext = sws_getCachedContext(
					swsContext,
					videoFrame.get()->width,
					videoFrame.get()->height,
					static_cast<AVPixelFormat>(videoFrame.get()->format),
					videoFrame.get()->width,
					videoFrame.get()->height,
					AV_PIX_FMT_RGB24,
					SWS_BILINEAR,
					nullptr,
					nullptr,
					nullptr

				);

				if (!swsContext)
				{
					std::cout << "Erreur création du context pour la conversion" << '\n';
					return;
				}

				// converti l'image en rgb24
				sws_scale(swsContext,
						  videoFrame.get()->data,
						  videoFrame.get()->linesize,
						  0,
						  videoFrame.get()->height,
						  videoFrameRGB.get()->data,
						  videoFrameRGB.get()->linesize

				);

				QImage image(
					videoFrameRGB->data[0],
					videoFrame->width,
					videoFrame->height,
					videoFrameRGB->linesize[0],
					QImage::Format_RGB888);

				m_label->setPixmap(QPixmap::fromImage(image));

				QApplication::processEvents();
				QThread::msleep(delay_ms);
			};
		}
	}
	sws_freeContext(swsContext);
	swr_free(&swrContext);
}
