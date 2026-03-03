#include "MediaPlayer.h"

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
}

#include <QImage>
#include <QPixmap>
#include <QVBoxLayout>
#include <QLabel>

#include <QApplication>
#include <QThread>

#include <iostream>
#include <optional>




MediaPlayer::MediaPlayer(QWidget *parent) : QWidget(parent)
{

	QVBoxLayout* layout = new QVBoxLayout(this);
	m_label = new QLabel(this);

	m_label->setScaledContents(true); 
	layout->addWidget(m_label);

}

int MediaPlayer::setFormatContext(const QString& path){


	AVFormatContext* p_rawFormatContext = nullptr;

	// métadonnées comme le nom du format des containers, la durée, 
	// open_input alloc la mémoire si on passe un ptr null, et free tout seul en cas d'erreur
	if (avformat_open_input(&p_rawFormatContext, path.toStdString().c_str(), NULL, NULL) != 0){
		std::cout << "Impossible de lire les métadonnées du fichier : " << path .toStdString() << '\n';
		return false;
	}

	m_formatContext = std::unique_ptr<AVFormatContext, AVFormatContextDeleterFunctor>(p_rawFormatContext);

	std::cout << "Format : " << m_formatContext->iformat->long_name <<'\n';
	std::cout << "Duration : " << m_formatContext->duration <<'\n';

	// infos de chaques streams
	if(avformat_find_stream_info(m_formatContext.get(), NULL) < 0){
		std::cout << "Impossible de lire les données des streams" << '\n';
		return false;
	}

	return true;
}

std::optional<int> MediaPlayer::getVideoStreamId(){

	for (int IStream = 0; IStream < m_formatContext->nb_streams; ++IStream)
	{
		// données du codec de chaque stream
		AVCodecParameters* p_localCodecParameters = m_formatContext->streams[IStream]->codecpar;

		// contexte décodeur qui va être utilisé pour chaque paquets
		const AVCodec* p_localCodec = avcodec_find_decoder(p_localCodecParameters->codec_id);

		if (!p_localCodec) {
			std::cout << "Aucun codec compatible" << '\n';
			return {};
		}

		if(p_localCodecParameters->codec_type == AVMEDIA_TYPE_VIDEO) {
			std::cout << "Codec Vidéo: " << p_localCodec->long_name << '\n';
			return IStream;
		}
	}

	return {};
}


void MediaPlayer::load(const QString& path){

	if( !setFormatContext(path) ){
		return;
	}

	auto videoStreamId = getVideoStreamId();

	if( !videoStreamId.has_value() ){
		std::cout << "Pas de stream vidéo dans ce fichier, impossible de lire le média" << '\n';
		return;
	}

	m_path = path;

	m_videoStreamIndex = videoStreamId.value();

	// données du codec vidéo
	AVCodecParameters* p_localCodecParameters = m_formatContext->streams[m_videoStreamIndex]->codecpar;
	
	// contexte décodeur qui va être utilisé pour chaque paquets de la vidéo
	const AVCodec* p_localCodec = avcodec_find_decoder(p_localCodecParameters->codec_id);

	if (!p_localCodec) {
		std::cout << "Aucun codec compatible" << '\n';
		return;
	}

	m_videoCodecContext = std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> (avcodec_alloc_context3(p_localCodec));
	avcodec_parameters_to_context(m_videoCodecContext.get(), p_localCodecParameters);

	if(avcodec_open2(m_videoCodecContext.get(), p_localCodec, NULL) != 0) {
		std::cout << "Erreur dans l'initialisation du codec context" << '\n';
		return;
	}


}

void MediaPlayer::play(){

	auto mediaPacket = std::unique_ptr<AVPacket, AVPacketDeleterFunctor>(av_packet_alloc());
	auto videoFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc());

	if(mediaPacket == nullptr) {
		std::cout << "Erreur lors de l'allocation de la mémoire pour le paquet" << '\n';
		return;
	}
	
	if (videoFrame == nullptr) {
		std::cout << "Erreur lors de l'allocation de la mémoire pour la frame" << '\n';
		return;
	}

	double avg_fps = av_q2d(m_formatContext->streams[m_videoStreamIndex]->avg_frame_rate);
	std::cout << "Avg FPS : " << avg_fps << '\n';

	double timebase = av_q2d(m_formatContext->streams[m_videoStreamIndex]->time_base);

	double time_prev_img {};


	// frame YUV converti en RGB888 (RGB24)
	auto videoFrameRGB = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc());

	videoFrameRGB->format = AV_PIX_FMT_RGB24;
	videoFrameRGB->width  = m_videoCodecContext->width;
	videoFrameRGB->height = m_videoCodecContext->height;

	av_frame_get_buffer(videoFrameRGB.get(), 0);

	SwsContext* swsContext = nullptr;

	// parcours le stream de paquet
	while( av_read_frame(m_formatContext.get(), mediaPacket.get()) >= 0){ // paquet init mais contient aucune données
		
		if (mediaPacket->stream_index == m_videoStreamIndex) {
				
			if (avcodec_send_packet(m_videoCodecContext.get(), mediaPacket.get()) != 0){ // image compressée
				std::cout << "Erreur lors de la récupération des données brutes du paquet" << '\n';
				return; 
			}; 

			while (avcodec_receive_frame(m_videoCodecContext.get(), videoFrame.get()) == 0 ) { // parcours toutes les images du paquet
				// si on a une vidéo qui mélange les fps, utiliser avg frame rate sera pas bon
				// la on attend le temps entre les deux frames 
				double time_current_img = videoFrame->pts * timebase;
				double delay_s = time_current_img - time_prev_img;
				int delay_ms = delay_s < 0 ?  0.0 : int(1000.0 * delay_s);

				time_prev_img = time_current_img;


				std::cout << "PTS time : " << time_current_img << '\n';

				const char* colorspace = av_color_space_name(videoFrame.get()->colorspace);
				std::cout << colorspace << '\n';

				const char* pixFormat = av_get_pix_fmt_name(static_cast<AVPixelFormat>(videoFrame.get()->format));
				std::cout << pixFormat << '\n';

				if( static_cast<AVPixelFormat>(videoFrame.get()->format) != AV_PIX_FMT_YUV420P){
					std::cout << "Format non supporté" << '\n';
					return;
				}

				if(videoFrame->colorspace != AVCOL_SPC_BT709){
					std::cout << "Color space non supporté" << '\n';
					return;
				}

	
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

				if(! swsContext ){
					std::cout << "Erreur création du context pour la conversion" << '\n';
					return;
				}
				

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
					QImage::Format_RGB888
				);

				m_label->setPixmap(QPixmap::fromImage(image));

				QApplication::processEvents(); 

				QThread::msleep(delay_ms);
			};
		}

		//av_packet_unref(mediaPacket.get());
	}

	sws_freeContext(swsContext);
}


	