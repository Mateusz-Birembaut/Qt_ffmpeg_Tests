#pragma once

#include <QIODevice>

#include <mutex>
#include <condition_variable>

class CustomQAudioDevice : public QIODevice
{
Q_OBJECT

public:
	explicit CustomQAudioDevice(QObject* parent);

protected:
	qint64 readData(char *data, qint64 maxSize) override;
	qint64 writeData(const char *data, qint64 maxSize) override;

private:
	std::vector<const char*> m_buffer;
	std::mutex m_mutex;
	std::condition_variable m_writeWaitCond;
	std::condition_variable m_readWaitCond;
};
