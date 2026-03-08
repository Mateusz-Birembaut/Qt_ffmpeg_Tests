#include "AudioDecodeThread.h"

#include "FfmpegWrappers.h"

#include <QDebug>
#include <QAudioSink>
#include <algorithm>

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

QAudioSink* AudioDecodeThread::initAudioSink(){

	QAudioFormat qtAudioFormat;
	qtAudioFormat.setSampleRate(m_ctx.audioTargetSampleRate); 
	qtAudioFormat.setChannelCount(m_ctx.audioTargetChannelCount);

	switch (m_ctx.audioTargetSampleFrmt) {

	case AV_SAMPLE_FMT_S16:
		qtAudioFormat.setSampleFormat(QAudioFormat::Int16);
		break;
	
	default:
		errorOccurred("Format audio non supporté");
		return nullptr;
	}

	return new QAudioSink(qtAudioFormat);
}

void AudioDecodeThread::run() {

	auto audioSink = std::unique_ptr<QAudioSink>(initAudioSink());
	if( !audioSink ){
		emit errorOccurred("Echec d'initialisation de l'audio sink");
		return;
	}

	auto audioFrame = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio frame ffmpeg
	auto audioFrame16B = std::unique_ptr<AVFrame, AVFrameDeleterFunctor>(av_frame_alloc()); // audio converti en 44100hz stereo 16 bit entrelacé

	if( !audioFrame || !audioFrame16B ){
		emit errorOccurred("Echec d'allocation de la mémoire FFmpeg.");
		return;
	}

	audioFrame16B->format = m_ctx.audioTargetSampleFrmt;
	audioFrame16B->sample_rate = m_ctx.audioTargetSampleRate;
	av_channel_layout_default(&audioFrame16B->ch_layout, m_ctx.audioTargetChannelCount);

	SwrContext* swrContext = initSwrContext();
	if( ! swrContext ){
		emit errorOccurred("Echec lors de l'initialisation de SwrContext");
		return;
	}

	auto audioDevice = audioSink->start();
	if( ! audioDevice ){
		emit errorOccurred("Erreur création de la QIODevice");
		return;
	}

	UniqueAVPacket audioPacket;

	while(!isInterruptionRequested()){

		if( ! m_ctx.audioPacketQueue->waitPop(audioPacket) ){
			break; // stop demandé on quitte la boucle
		}
		
		if (avcodec_send_packet(m_ctx.audioCodecContext, audioPacket.get()) != 0) { 

			qDebug() << "Erreur lors de la récupération des données brutes du paquet video" << '\n';
			continue;
		}

		while (avcodec_receive_frame(m_ctx.audioCodecContext, audioFrame.get()) == 0) { // parcours toutes les images du paquet

			if (isInterruptionRequested()) break;

			if( swr_convert_frame(swrContext, audioFrame16B.get(), audioFrame.get()) != 0){
				qDebug() << "Erreur lors de la conversion de la frame audio" << '\n';
				continue;
			}

			qsizetype bufferSize = static_cast<qsizetype>(av_samples_get_buffer_size(nullptr, audioFrame16B->ch_layout.nb_channels, audioFrame16B->nb_samples, m_ctx.audioTargetSampleFrmt, 1));
			const char* data = reinterpret_cast<const char*>(audioFrame16B->data[0]);
			
			// on va écrire dans l'audio device mais on attend si c'est plein
			qsizetype written = 0;
			while (written < bufferSize && !isInterruptionRequested())
			{
				auto free = audioSink->bytesFree();
				if (free <= 0) {
					QThread::msleep(5);
					continue;
				}
				auto toWrite = std::min( static_cast<qsizetype>(bufferSize - written), free );
				written += audioDevice->write(data + written, toWrite);
			}
			
		}

	}

	swr_free(&swrContext);

}