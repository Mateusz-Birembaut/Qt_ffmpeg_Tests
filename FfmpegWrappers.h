#pragma once


extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
}


// https://www.cppstories.com/2016/04/custom-deleters-for-c-smart-pointers/

struct AVFormatContextDeleterFunctor{
	void operator()(AVFormatContext* format_context) const{
		avformat_free_context(format_context);
	}
};

struct AVCodecContextDeleterFunctor{
	void operator()(AVCodecContext* codec_context) const{
		avcodec_free_context(&codec_context);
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
