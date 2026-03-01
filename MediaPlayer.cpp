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



MediaPlayer::MediaPlayer(QWidget *parent) : QWidget(parent)
{

	QVBoxLayout* layout = new QVBoxLayout(this);
	m_label = new QLabel(this);

	m_label->setScaledContents(true); 
	layout->addWidget(m_label);

}

void MediaPlayer::readMediaInfo(const QString& videoPath){
	
}

void MediaPlayer::readVideo(const QString& videoPath){

	AVFormatContext* p_rawFormatContext = nullptr;

	// métadonnées comme le nom du format des containers, la durée, 
	// open_input alloc la mémoire si on passe un ptr null, et free tout seul en cas d'erreur
	if (avformat_open_input(&p_rawFormatContext, videoPath.toStdString().c_str(), NULL, NULL) != 0){
		std::cout << "Impossible de lire les métadonnées du fichier : " << videoPath .toStdString() << '\n';
		return;
	}

	std::unique_ptr<AVFormatContext, AVFormatContextDeleterFunctor> p_formatContext(p_rawFormatContext);

	std::cout << "Format : " << p_formatContext->iformat->long_name <<'\n';
	std::cout << "Duration : " << p_formatContext->duration <<'\n';

	// infos de chaques streams
	if(avformat_find_stream_info(p_formatContext.get(), NULL) < 0){
		std::cout << "Impossible de lire les données des streams" << '\n';
		return;
	}

	int videoStreamIndex = -1;

	for (int IStream = 0; IStream < p_formatContext->nb_streams; ++IStream)
	{
		// données du codec de chaque stream
		AVCodecParameters* p_localCodecParameters = p_formatContext->streams[IStream]->codecpar;

		// contexte décodeur qui va être utilisé pour chaque paquets
		const AVCodec* p_localCodec = avcodec_find_decoder(p_localCodecParameters->codec_id);

		if (!p_localCodec) {
			std::cout << "Aucun codec compatible" << '\n';
			return;
		}

		if(p_localCodecParameters->codec_type == AVMEDIA_TYPE_VIDEO) {

			std::cout << "Video Codec : " << '\n';
			std::cout << "Résolution : " << p_localCodecParameters->width << "x" << p_localCodecParameters->height<<'\n';
			videoStreamIndex = IStream;

		}else if (p_localCodecParameters->codec_type == AVMEDIA_TYPE_AUDIO) {

			std::cout << "Audio Codec : " << '\n';
			std::cout << "Sample Rate : "  << p_localCodecParameters->sample_rate << '\n';

		}
		std::cout << "Codec : " << p_localCodec->long_name << '\n';

		std::unique_ptr<AVCodecContext, AVCodecContextDeleterFunctor> p_codecContext (avcodec_alloc_context3(p_localCodec));
		avcodec_parameters_to_context(p_codecContext.get(), p_localCodecParameters);

		if(avcodec_open2(p_codecContext.get(), p_localCodec, NULL) != 0) {
			std::cout << "Erreur dans l'initialisation du codec context" << '\n';
			return;
		}

		std::unique_ptr<AVPacket, AVPacketDeleterFunctor> p_packet(av_packet_alloc());
		std::unique_ptr<AVFrame, AVFrameDeleterFunctor> p_frame(av_frame_alloc());

		if(p_packet == nullptr) {
			std::cout << "Erreur lors de l'allocation de la mémoire pour le paquet" << '\n';
			return;
		}
		
		if (p_frame == nullptr) {
			std::cout << "Erreur lors de l'allocation de la mémoire pour la frame" << '\n';
			return;
		}

		double avg_fps = av_q2d(p_formatContext->streams[IStream]->avg_frame_rate);
		double timebase = av_q2d(p_formatContext->streams[IStream]->time_base);

		double time_prev_img {};


		// parcours le stream de paquet
		while( av_read_frame(p_formatContext.get(), p_packet.get()) >= 0){ // paquet init mais contient aucune données
			if (p_packet->stream_index == videoStreamIndex) {
					
				if (avcodec_send_packet(p_codecContext.get(), p_packet.get()) != 0){ // image compressée
					std::cout << "Erreur lors de la récupération des données brutes du paquet" << '\n';
					return; 
				}; 

				while (avcodec_receive_frame(p_codecContext.get(), p_frame.get()) == 0 ) { // parcours toutes les images du paquet
					// si on a une vidéo qui mélange les fps, utiliser avg frame rate sera pas bon
					// la on attend le temps entre les deux frames 
					double time_current_img = p_frame->pts * timebase;
					double delay_s = time_current_img - time_prev_img;
					int delay_ms = delay_s < 0 ?  0.0 : int(1000.0 * delay_s);

					time_prev_img = time_current_img;

					std::cout << "PTS : " << p_frame->pts << '\n';
					std::cout << "PTS time : " << time_current_img << '\n';
					std::cout << "DTS : " << p_frame->pkt_dts << '\n';
					bool isKeyFrame = (p_frame->flags & AV_FRAME_FLAG_KEY);
					std::cout << "Key frame : " << isKeyFrame << '\n';
					std::cout << "Avg FPS : " << avg_fps << '\n';

					QImage grayImage(
						p_frame->data[0],
						p_frame->width,
						p_frame->height,
						p_frame->linesize[0],
						QImage::Format_Grayscale8
					);

					m_label->setPixmap(QPixmap::fromImage(grayImage));
					av_frame_unref(p_frame.get());

					QApplication::processEvents(); 

					QThread::msleep(delay_ms);
				};
			}

			av_packet_unref(p_packet.get());
		}

	


	}
	

}