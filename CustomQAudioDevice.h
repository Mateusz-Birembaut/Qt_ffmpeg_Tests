#pragma once

#include <QIODevice>

#include <mutex>
#include <condition_variable>


constexpr int MAX_AUDIO_BUFFER_SIZE = 10000;


class CustomQAudioDevice : public QIODevice
{
Q_OBJECT

public:
	explicit CustomQAudioDevice(QObject* parent);
	void push(const char *data, qint64 size);
	int freeSpace();
	int usedSpace();

protected:
	qint64 readData(char *data, qint64 readSize) override;
	qint64 writeData(const char *data, qint64 writeSize) override;
	bool isSequential() const override;
	qint64 bytesAvailable() const override;

private:

	std::vector<char> m_buffer;
	int m_readIndex{};
	int m_writeIndex{};

	qint64 m_availableBytes{};

	bool m_stop{false};
	mutable std::mutex m_mutex;
	std::condition_variable m_writeWaitCond;
	std::condition_variable m_readWaitCond;
};
