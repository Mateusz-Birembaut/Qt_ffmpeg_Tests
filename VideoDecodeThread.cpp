#include "VideoDecodeThread.h"

#include "FfmpegWrappers.h"

#include <QDebug>

#include <iostream>

VideoDecodeThread::VideoDecodeThread(QObject* parent, VideoDecodeContext ctx) : QThread(parent), m_ctx{ctx}
{
}

void VideoDecodeThread::stop(){
	requestInterruption();
	m_sleepCondition.notify_all();
}

void VideoDecodeThread::run() {

	double time_prev_img{};

	auto videoFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // frame ffmpeg a convertir
	auto videoFrameRGB = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // va contenir la frame ffmpeg converti en RGB888 (RGB24)

	if ( !videoFrame || !videoFrameRGB ) {
		emit errorOccurred("Echec d'allocation de la mémoire FFmpeg.");
		return;
	}

	videoFrameRGB->format = m_ctx.videoTargetFrmt;
	videoFrameRGB->width = m_ctx.videoCodecContext->width;
	videoFrameRGB->height = m_ctx.videoCodecContext->height;
	av_frame_get_buffer(videoFrameRGB.get(), 0);

	SwsContext* swsContext = nullptr;

	UniqueAVPacket videoPkt;

	while (!isInterruptionRequested()) {

		if ( ! m_ctx.videoPacketQueue->waitPop(videoPkt) ) {
			break; // stop demandé on quitte la boucle
		}

		if (avcodec_send_packet(m_ctx.videoCodecContext, videoPkt.get()) != 0) { 

			qDebug() << "Erreur lors de la récupération des données brutes du paquet video" << '\n';
			continue;
		}

		while (avcodec_receive_frame(m_ctx.videoCodecContext, videoFrame.get()) == 0) { // parcours toutes les images du paquet

			if (isInterruptionRequested()) break;

			// si on a une vidéo qui mélange les fps, utiliser avg frame rate sera pas bon
			// la on attend le temps entre les deux frames
			double time_current_img = videoFrame->pts * m_ctx.timebase;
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
					continue; 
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
				qCritical() << "Erreur d'initialisation du swsContext a échoué !";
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

			if(delay_ms > 0){
				std::unique_lock<std::mutex>lock (m_mutex);
				m_sleepCondition.wait_for(lock, std::chrono::milliseconds(delay_ms), [this] { return isInterruptionRequested(); });
			}
		};
	}
	
	if (swsContext) {
        sws_freeContext(swsContext);
    }
}