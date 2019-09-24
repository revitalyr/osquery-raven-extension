//Pipe_IPC.cpp
#include "Pipe_IPC.h"

#include <vector>
#include <boost/date_time/posix_time/ptime.hpp>
#include <boost/date_time/posix_time/conversion.hpp>

namespace raven_ipc_ns {

using namespace boost::posix_time;

inline ptime deadline(TimeSpan time_out) {
	return from_time_t(SystemClock::to_time_t(SystemClock::now() + time_out));
}

Pipe::Pipe(AnsiString const & name, size_t size, size_t max_msg) 
	: _pipe(ipc::create_only, name.c_str(), max_msg, size)
	, _size(size)
{ }

Pipe::Pipe(AnsiString const & name, size_t size)
	: _pipe(ipc::open_only, name.c_str())
	, _size(size)
{ }

Pipe::~Pipe(){
	*this << std::endl;
}

bool Pipe::send(AnsiString const & msg, TimeSpan time_out) {
	return _pipe.timed_send(msg.data(), msg.length(), 0, deadline(time_out));
}

bool Pipe::receive(AnsiString & msg, TimeSpan time_out) {
	std::vector<char>				buffer(_size);
	unsigned int					priority;
	ipc::message_queue::size_type	recvd_size;

	if (_pipe.timed_receive(&buffer[0], buffer.size(), recvd_size, priority, deadline(time_out))) {
		msg.assign(buffer.data(), recvd_size);
		return true;
	}

	return false;
}

void Pipe::remove(AnsiString const & name) {
}

} //namespace raven_ipc_ns
