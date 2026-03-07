#include "DecodeThread.h"

#include "FfmpegWrappers.h"

#include <QDebug>

DecodeThread::DecodeThread(QObject *parent, DecodeContext ctx) : QThread(parent), m_ctx{ctx}
{
}

SwrContext* DecodeThread::initSwrContext(){
	// context pour convertir l'audio
	SwrContext* swrContext = nullptr;

	// format audio pour la sortie du convertisseur audio
	AVChannelLayout audioOutput;
	av_channel_layout_default(&audioOutput, m_ctx.audioTargetChannelCount);

	// Convertisseur, out format défini juste avant et celui en entrée dans audioContext 
	swr_alloc_set_opts2(&swrContext, 
		&audioOutput, 
		m_ctx.audioTargetSampleFrmt, 
		m_ctx.audioTargetSampleRate, 
		&(m_ctx.audioCodecContext->ch_layout),
		m_ctx.audioCodecContext->sample_fmt, 
		m_ctx.audioCodecContext->sample_rate, 
		0, nullptr);

	if (swr_init(swrContext) != 0) {
		return nullptr;
	}
	return swrContext;
}

void DecodeThread::run()
{
	auto mediaPacket = std::unique_ptr<AVPacket, AVPacketDeleterFunctor>(av_packet_alloc());

	auto videoFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // frame ffmpeg a convertir
	auto videoFrameRGB = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // va contenir la frame ffmpeg converti en RGB888 (RGB24)

	auto audioFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio frame ffmpeg
	auto audioFrame16B = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio converti en 44100hz stereo 16 bit entrelacé

	if (!mediaPacket || !videoFrame || !videoFrameRGB || !audioFrame || !audioFrame16B) {
		throw std::runtime_error("Echec d'allocation de la mémoire FFmpeg.");
	}

	videoFrameRGB->format = m_ctx.videoTargetFrmt;
	videoFrameRGB->width = m_ctx.videoCodecContext->width;
	videoFrameRGB->height = m_ctx.videoCodecContext->height;
	av_frame_get_buffer(videoFrameRGB.get(), 0);

	audioFrame16B->format = m_ctx.audioTargetSampleFrmt;
	audioFrame16B->sample_rate = m_ctx.audioTargetSampleRate;
	av_channel_layout_default(&audioFrame16B->ch_layout, m_ctx.audioTargetChannelCount);


	double avg_fps = av_q2d(m_ctx.formatContext->streams[m_ctx.streamsID.videoStreamId]->avg_frame_rate);
	qDebug() << "Fps moyen de la vidéo " << avg_fps;

	double timebase = av_q2d(m_ctx.formatContext->streams[m_ctx.streamsID.videoStreamId]->time_base);
	double time_prev_img{};

	SwrContext* swrContext = initSwrContext();
	if(swrContext){
		emit errorOccurred("Echec lors de l'initialisation de SwrContext");
	}
	SwsContext* swsContext = nullptr;


	// check si on a demandé au thread de s'arreter
	while ( !isInterruptionRequested() && av_read_frame(m_ctx.formatContext, mediaPacket.get()) >= 0){ // paquet init mais contient aucune données

		if (mediaPacket->stream_index == m_ctx.streamsID.audioStreamId) {

			if (avcodec_send_packet(m_ctx.audioCodecContext, mediaPacket.get()) != 0) { // paquet audio brut 
				qDebug() << "Erreur lors de la récupération des données brutes du paquet audio" << '\n';
				continue;
			}else {

				if( swr_convert_frame(swrContext, audioFrame16B.get(), audioFrame.get()) != 0){
					qDebug() << "Erreur lors de la conversion de la frame audio" << '\n';
					continue;
				}

				// envoyer a l'audio thread les donénes brute
			}
		}

		if (mediaPacket->stream_index == m_ctx.streamsID.videoStreamId) {

			if (avcodec_send_packet(m_ctx.videoCodecContext, mediaPacket.get()) != 0) { 

				qDebug() << "Erreur lors de la récupération des données brutes du paquet video" << '\n';
				continue;;
			};

			while (avcodec_receive_frame(m_ctx.videoCodecContext, videoFrame.get()) == 0) { // parcours toutes les images du paquet

				// si on a une vidéo qui mélange les fps, utiliser avg frame rate sera pas bon
				// la on attend le temps entre les deux frames
				double time_current_img = videoFrame->pts * timebase;
				double delay_s = time_current_img - time_prev_img;
				int delay_ms = delay_s < 0 ? 0.0 : int(1000.0 * delay_s);
				time_prev_img = time_current_img;

				qDebug() << "PTS time : " << time_current_img << '\n';

				if (videoFrame->width != videoFrameRGB->width || videoFrame->height != videoFrameRGB->height) {
					qDebug() << "Changement de résolution, réallocation de mémoire";
					
					av_frame_unref(videoFrameRGB.get());

					videoFrameRGB->format = m_ctx.videoTargetFrmt;
					videoFrameRGB->width = videoFrame->width;
					videoFrameRGB->height = videoFrame->height;

					if (av_frame_get_buffer(videoFrameRGB.get(), 0) < 0) {
						qCritical() << "Erreur : Impossible de réallouer de la mémoire vidéo.";
						continue; // Ou break/return selon ta gestion d'erreur
					}
				}

				swsContext = sws_getCachedContext(
					swsContext,
					videoFrame.get()->width,
					videoFrame.get()->height,
					static_cast<AVPixelFormat>(videoFrame.get()->format),
					videoFrame.get()->width,
					videoFrame.get()->height,
					m_ctx.videoTargetFrmt,
					SWS_BILINEAR,
					nullptr,
					nullptr,
					nullptr

				);

				if (!swsContext)
				{
					qCritical() << "Erreur critique : sws_getCachedContext a échoué !";
					continue;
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

				emit imgRdy(image.copy());

				//QThread::msleep(delay_ms);

			};
		}
	}
	swr_free(&swrContext);
	sws_freeContext(swsContext);

}
