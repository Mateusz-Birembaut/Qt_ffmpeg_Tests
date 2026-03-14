#pragma once

#include <QObject>

#include <mutex>

class MasterClock : public QObject
{
Q_OBJECT

public:

	MasterClock(QObject* parent = nullptr);

	bool tryClaimAudioMaster();

	void startSystemTimer();

	void setTime(double seconds);
	
	double getTime();

private:

	double m_time{};
	std::mutex m_mutex;
	bool m_hasAudioMaster = false;
	bool m_isAudioDriven = false;
	std::chrono::time_point<std::chrono::steady_clock> m_startTime;
};


