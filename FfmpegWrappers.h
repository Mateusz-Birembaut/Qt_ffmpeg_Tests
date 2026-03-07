#pragma once


extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
}

#include <memory> 


// https://www.cppstories.com/2016/04/custom-deleters-for-c-smart-pointers/

struct AVFormatContextDeleterFunctor{
	void operator()(AVFormatContext* format_context) const{
		if (format_context) {
            avformat_close_input(&format_context);
        }
	}
};

struct AVCodecContextDeleterFunctor{
	void operator()(AVCodecContext* codec_context) const{
		if (codec_context) {
            avcodec_free_context(&codec_context);
        }
	}
};

struct AVFrameDeleterFunctor{
	void operator()(AVFrame* frame) const {
		av_frame_free(&frame);
	}
};

struct AVPacketDeleterFunctor{
	void operator()(AVPacket* packet) const {
		av_packet_free(&packet);
	}
};


using UniqueAVPacket = std::unique_ptr<AVPacket, AVPacketDeleterFunctor>;