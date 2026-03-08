#include "AudioDecodeThread.h"

#include "FfmpegWrappers.h"

AudioDecodeThread::AudioDecodeThread(QObject* parent, AudioDecodeContext ctx) : QThread(parent), m_ctx{ctx}
{
}



SwrContext* AudioDecodeThread::initSwrContext(){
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

void AudioDecodeThread::run() {
	auto audioFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio frame ffmpeg
	auto audioFrame16B = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio converti en 44100hz stereo 16 bit entrelacé

	if( !audioFrame || !audioFrame16B ){
		throw std::runtime_error("Echec d'allocation de la mémoire FFmpeg.");
	}

	audioFrame16B->format = m_ctx.audioTargetSampleFrmt;
	audioFrame16B->sample_rate = m_ctx.audioTargetSampleRate;
	av_channel_layout_default(&audioFrame16B->ch_layout, m_ctx.audioTargetChannelCount);

	SwrContext* swrContext = initSwrContext();
	if(swrContext){
		emit errorOccurred("Echec lors de l'initialisation de SwrContext");
	}


	/* 			if (avcodec_send_packet(m_ctx.audioCodecContext, mediaPacket.get()) != 0) { // paquet audio brut 
				qDebug() << "Erreur lors de la récupération des données brutes du paquet audio" << '\n';
				continue;
			}else {

				if( swr_convert_frame(swrContext, audioFrame16B.get(), audioFrame.get()) != 0){
					qDebug() << "Erreur lors de la conversion de la frame audio" << '\n';
					continue;
				}

				// envoyer a l'audio thread les donénes brute
			} */


}