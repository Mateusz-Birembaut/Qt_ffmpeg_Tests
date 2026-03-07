#pragma once

#include <QThread>

class DecodeThread : public QThread
{
Q_OBJECT

private:
	/* data */
public:
	DecodeThread(/* args */);
	~DecodeThread();
};

DecodeThread::DecodeThread(/* args */)
{
}

DecodeThread::~DecodeThread()
{
}
