#pragma once

#include <QIODevice>

class CustomQAudioDevice : public QIODevice
{
Q_OBJECT

public:
	explicit CustomQAudioDevice(QObject* parent);

protected:
	//int readData(char *data, qint64 maxSize) override;
	//int writeData(const char *data, qint64 maxSize) override;

private:

};
