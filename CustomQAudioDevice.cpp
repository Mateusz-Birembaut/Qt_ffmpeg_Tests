#include "CustomQAudioDevice.h"

#include <mutex>
#include <condition_variable>
#include <iostream>

CustomQAudioDevice::CustomQAudioDevice(QObject *parent) : QIODevice(parent)
{
}

qint64 CustomQAudioDevice::readData(char *data, qint64 maxSize)
{

	std::cout << "Read : " << maxSize << " bytes" << '\n';

	return 0;
}

qint64 CustomQAudioDevice::writeData(const char *data, qint64 maxSize)
{
	//std::unique_lock<std::mutex> lock (m_mutex);
	
	std::cout << "Wrote : " << maxSize << " bytes" << '\n';

	return 0;
}
