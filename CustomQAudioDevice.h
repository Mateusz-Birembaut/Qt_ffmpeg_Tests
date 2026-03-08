#pragma once

#include <QIODevice>

class CustomQAudioDevice : public QIODevice
{
Q_OBJECT

public:
	explicit CustomQAudioDevice(QObject* parent);

private:

};
