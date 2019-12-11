//message_queue.h
#pragma once
#include <boost/thread.hpp>
#include <queue>
#include "base_types.h"

namespace raven_ipc_ns {

template<class message_data>
class message_queue
{
protected:
	boost::mutex                 _lock;
	boost::condition_variable    _event;
    std::queue<message_data>     _queue;
    bool                         _stopped;

public:
    message_queue()
		: _stopped(false)
    { }

    ~message_queue() {
    }

	size_t size() {
		boost::lock_guard<boost::mutex> l(_lock);
		return _queue.size();
	}

	void reset() {
		std::queue<message_data> empty_queue;
		std::swap(_queue, empty_queue);
		_stopped = false;
	}

    void push_back(message_data const & data_) {
		boost::lock_guard<boost::mutex> l(_lock);
        _queue.push(data_);
		_event.notify_one();
    }

    bool pop_front(message_data & data_, bool wait_ = true) {
        do {
			boost::unique_lock<boost::mutex> l(_lock);

			if (!_stopped) {
				if (_queue.size() != 0) {
					data_ = _queue.front();
					_queue.pop();
					return true;
				}

				if (!wait_)
					break;

				_event.wait(l);
			}
        } while (!_stopped);

        return false;
    }

	bool wait(TimeSpan duration) {
		using namespace boost;
		unique_lock<mutex>		l(_lock);
		cv_status				st = cv_status::no_timeout;
		TimePoint				tp = TimePoint::clock::now() + duration;

		while (st == boost::cv_status::no_timeout && _queue.size() == 0 && !_stopped) {
			st = _event.wait_until(l, tp);
		}
		return (st == boost::cv_status::timeout);
	}

    void stop() {
		boost::lock_guard<boost::mutex> l(_lock);
        _stopped = true;
		_event.notify_one();
    }
};

} //namespace raven_ipc_ns