
#pragma once

#include "FfmpegWrappers.h"

#include <queue>
#include <mutex>
#include <condition_variable>


constexpr size_t MAX_SIZE = 1000000;

template<typename T>
struct DataSizeOf {
    static size_t get(const T& item) { return sizeof(T); }
};

template<>
struct DataSizeOf<UniqueAVPacket> {
    static size_t get(const UniqueAVPacket& item) { return item->size; }
};

template<typename T>
class ThreadSafeQueue {

public:

    ThreadSafeQueue(size_t maxSize = MAX_SIZE) : m_maxSize{maxSize}
    {
    }

    
    void push(T item) {

        std::lock_guard<std::mutex> lock(m_mutex); // lock le mutex et à la fin du bloc le release

        m_currentSize += DataSizeOf<T>::get(item);
        m_queue.push(std::move(item));

		m_popWaitCond.notify_one(); // réveil un thread qui attend dans wait and pop
    }

    /// @brief pushes item to the queue if the the new size is < max size else waits sleeps and waite for pop
    /// @param item 
    /// @return 
    bool waitPush(T item) {

        std::unique_lock<std::mutex> lock(m_mutex); 

        size_t itemSize = DataSizeOf<T>::get(item);

        while (m_currentSize + itemSize > m_maxSize && !m_stop ) {
			m_pushWaitCond.wait(lock);  // quand on a recu un notify, re vérouille le mutex et test la condition
		}	

        if(m_stop) return false;

        m_currentSize += itemSize;
        m_queue.push(std::move(item));

		m_popWaitCond.notify_one(); // réveil un thread qui attend dans wait and pop
        return true;
    }


	bool waitPop(T& item) {
        std::unique_lock<std::mutex> lock(m_mutex); // permet de reverrouiller le mutex plus tard avant la fin du bloc
        
		// ici dévérouille avant d'endormir le thread si la queue est vide, autres threads peuvent push ecT. 
        while (m_queue.empty() && !m_stop) {
			m_popWaitCond.wait(lock);  // quand on a recu un notify, re vérouille le mutex et test la condition
		}		
		// ajout de m_stop, quand on veut détruire un thread et qu'il dort => crash, ca va forcer le réveil
		 
		if (m_stop && m_queue.empty()) {
			return false; // on quitte sans pop car on reçu stop
		}

        item = std::move(m_queue.front());
        m_currentSize -= DataSizeOf<T>::get(item);
        m_queue.pop();

        m_pushWaitCond.notify_one();
        return true;
    }

    bool pop(T& item) {

        std::lock_guard<std::mutex> lock(m_mutex); 

        if (m_queue.empty()) return false;


        item = std::move(m_queue.front());
        m_currentSize -= DataSizeOf<T>::get(item);
        m_queue.pop();


        m_pushWaitCond.notify_one();
        return true;
    }

    bool empty() {

        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.empty();
    }

    size_t size() {

        std::lock_guard<std::mutex> lock(m_mutex);
        return m_queue.size();
    }

	/// @brief force tous les threads dormant à continuer, utile pour détruire les threads sinon ils dorment et ne sont pas détruit
	void stop() {

        std::lock_guard<std::mutex> lock(m_mutex);

        m_stop = true;

        m_popWaitCond.notify_all();
        m_pushWaitCond.notify_all(); 
    }

private:
    std::queue<T> m_queue;
    std::mutex m_mutex;
	std::condition_variable m_popWaitCond;
    std::condition_variable m_pushWaitCond;
    size_t m_maxSize = MAX_SIZE;
    size_t m_currentSize{};
    bool m_stop = false;

};