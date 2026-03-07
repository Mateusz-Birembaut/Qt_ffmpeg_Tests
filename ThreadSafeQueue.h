
#pragma once

#include <queue>
#include <mutex>
#include <condition_variable>

template<typename T>
class ThreadSafeQueue {

public:
    void push(T item) {

        std::lock_guard<std::mutex> lock(m_mutex); // lock le mutex et à la fin du bloc le release

        m_queue.push(std::move(item));

		m_cond.notify_one(); // réveil un thread qui attend dans wait and pop
    }

	bool waitPop(T& item) {
        std::unique_lock<std::mutex> lock(m_mutex); // permet de reverrouiller le mutex plus tard avant la fin du bloc
        
		// ici dévérouille avant d'endormir le thread si la queue est vide, autres threads peuvent push ecT. 
        while (m_queue.empty() && !m_stop) {
			m_cond.wait(lock);  // quand on a recu un notify, re vérouille le mutex et test la condition
		}		
		// ajout de m_stop, quand on veut détruire un thread et qu'il dort => crash, ca va forcer le réveil
		 
		if (m_stop && m_queue.empty()) {
			return false; // on quitte sans pop car on reçu stop
		}

        item = std::move(m_queue.front());
        m_queue.pop();
        return true;
    }

    bool pop(T& item) {

        std::lock_guard<std::mutex> lock(m_mutex); 

        if (m_queue.empty()) return false;

        item = std::move(m_queue.front());
        m_queue.pop();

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

        m_cond.notify_all(); 
    }

private:
    std::queue<T> m_queue;
    std::mutex m_mutex;
	std::condition_variable m_cond;
    bool m_stop = false;

};