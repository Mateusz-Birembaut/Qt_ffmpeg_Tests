#include "CustomQAudioDevice.h"

#include <mutex>
#include <condition_variable>
#include <iostream>
#include <algorithm>

#include <QDebug>


CustomQAudioDevice::CustomQAudioDevice(QObject *parent) : QIODevice(parent)
{
	m_buffer.resize(MAX_AUDIO_BUFFER_SIZE);
}

void CustomQAudioDevice::push(const char *data, qint64 size)
{
	writeData(data, size);
}


qint64 CustomQAudioDevice::readData(char *data, qint64 maxReadSize)
{
	std::lock_guard<std::mutex> lock(m_mutex);

	int readSize = std::min( usedSpace(), static_cast<int>(maxReadSize) );

	int read = 0;
	for(read ; read < readSize; ++read){
		int idRead = (m_readIndex + read) % m_buffer.size();
		data[read] = m_buffer[idRead];
	}

	m_readIndex = (m_readIndex + read) % m_buffer.size();

	m_writeWaitCond.notify_one();

	//std::cout << "space available : "<<  maxReadSize << ", actually Read : " << read << '\n';


	return readSize;
}


qint64 CustomQAudioDevice::writeData(const char *data, qint64 writeSize)
{
	std::unique_lock<std::mutex>lock(m_mutex);

	if(writeSize >= m_buffer.size()){
		qDebug() << "Buffer audio trop petit";
		return 0;
	}

	while (freeSpace() < writeSize && !m_stop){
		m_writeWaitCond.wait(lock);
	}

	if(m_stop){
		return 0;
	}

	int written = 0;
	for(written=0 ; written < writeSize; ++written){
		int idWrite = (m_writeIndex + written) % m_buffer.size();
		m_buffer[idWrite] = data[written];
	}

	m_writeIndex = (m_writeIndex + written) % m_buffer.size();

	//std::cout << "Wrote : " << written << " bytes"  << ", initial size to write : "  << writeSize << '\n';

	lock.unlock();
	emit readyRead();

	return written;
}

int CustomQAudioDevice::usedSpace(){
	return (m_writeIndex - m_readIndex + m_buffer.size()) % m_buffer.size();
}

int CustomQAudioDevice::freeSpace(){
	return (m_readIndex - m_writeIndex - 1 + m_buffer.size()) % m_buffer.size();
}

qint64 CustomQAudioDevice::bytesAvailable() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
    return (m_writeIndex - m_readIndex + m_buffer.size()) % m_buffer.size() + QIODevice::bytesAvailable();
}


bool CustomQAudioDevice::isSequential() const
{
    return true;
}


void CustomQAudioDevice::stop()
{
	std::lock_guard<std::mutex> lock(m_mutex);

	m_stop = true;

	m_writeWaitCond.notify_all();

}

