#include "DemuxThread.h"

#include "FfmpegWrappers.h"

#include <QDebug>

DemuxThread::DemuxThread(QObject *parent, DemuxContext ctx) : QThread(parent), m_ctx{ctx}
{
}


void DemuxThread::run()
{
	// check si on a demandé au thread de s'arreter
	while ( !isInterruptionRequested() ){ // paquet init mais contient aucune données
		
		auto mediaPacket = UniqueAVPacket(av_packet_alloc());

		if (av_read_frame(m_ctx.formatContext, mediaPacket.get()) < 0) {
            break; 
        }

		if (mediaPacket->stream_index == m_ctx.streamsID.audioStreamId) {

			if ( ! m_ctx.audioPacketQueue->waitPush(std::move(mediaPacket)) ) {
				break; // stop demandé on quitte la boucle
			}

		} else if (mediaPacket->stream_index == m_ctx.streamsID.videoStreamId) {

			if ( ! m_ctx.videoPacketQueue->waitPush(std::move(mediaPacket)) ) {
				break; // stop demandé on quitte la boucle
			}
			
		}
	}
}
