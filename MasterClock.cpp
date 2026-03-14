#include "MasterClock.h"

MasterClock::MasterClock(QObject *parent) : QObject(parent)
{
}

bool MasterClock::tryClaimAudioMaster()
{
	std::lock_guard<std::mutex>lock(m_mutex);
	if(m_hasAudioMaster){
		return false;
	}
	m_hasAudioMaster = true;
	m_isAudioDriven = true;
	return true;
}

void MasterClock::startSystemTimer()
{
	std::lock_guard<std::mutex>lock(m_mutex);
	m_startTime = std::chrono::steady_clock::now();
	m_isAudioDriven = false;
}

void MasterClock::setTime(double newTime)
{
	std::lock_guard<std::mutex>lock(m_mutex);
	m_time = newTime;
}

double MasterClock::getTime()
{
	std::lock_guard<std::mutex>lock(m_mutex);
	if(!m_isAudioDriven){
		auto now = std::chrono::steady_clock::now();
        return std::chrono::duration<double>(now - m_startTime).count();
	}
	return m_time;
	
}
