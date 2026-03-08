#pragma once

#include <QIODevice>

class CustomQAudioDevice : public QIODevice
{
private:
	/* data */
public:
	CustomQAudioDevice(/* args */);
	~CustomQAudioDevice();
};

CustomQAudioDevice::CustomQAudioDevice(/* args */)
{
}

CustomQAudioDevice::~CustomQAudioDevice()
{
}
