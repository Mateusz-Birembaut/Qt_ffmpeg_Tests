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
		if( ! mediaPacket ){
			qDebug() << "Impossible de créer le packet brute";
            continue; 
		}

		if (av_read_frame(m_ctx.formatContext, mediaPacket.get()) < 0) {
			qDebug() << "Impossible de récuperer le packet brute";
            continue; 
        }

		if (mediaPacket->stream_index == m_ctx.streamsID.audioStreamId) {

			//m_ctx.audioPacketQueue->push(std::move(mediaPacket));

		}
		if (mediaPacket->stream_index == m_ctx.streamsID.videoStreamId) {

			m_ctx.videoPacketQueue->push(std::move(mediaPacket));
			
		}
	}
}
