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

Pipe::Pipe(AnsiString const & name, size_t size_buf, size_t max_msg)
	: _name{ name }
	, _pipe{ ipc::create_only, name.c_str(), max_msg, size_buf }
	, _size_buf{ size_buf }
{ }

Pipe::Pipe(AnsiString const & name, size_t size_buf, size_t max_msg, bool open_or_create)
	: _name{ name }
	, _pipe{ ipc::open_or_create, name.c_str(), max_msg, size_buf }
	, _size_buf{ size_buf }
{ }


Pipe::Pipe(AnsiString const & name, size_t size_buf)
	: _name{ name }
	, _pipe{ ipc::open_only, name.c_str() }
	, _size_buf{ size_buf }
{ }

Pipe::~Pipe(){
}

bool Pipe::send(AnsiString const & msg, TimeSpan time_out) {
	char const	*data{ msg.data() };

	for(size_t offs = 0; offs < msg.length(); offs += _size_buf)
		if(!_pipe.timed_send(data, std::min(msg.length() - offs, _size_buf), 0, deadline(time_out)))
			return false;

	return true;
}

bool Pipe::receive(AnsiString & msg, TimeSpan time_out) {
	std::vector<char>				buffer(_size_buf);
	unsigned int					priority;
	ipc::message_queue::size_type	recvd_size;

	if (_pipe.timed_receive(&buffer[0], buffer.size(), recvd_size, priority, deadline(time_out))) {
		msg.assign(buffer.data(), recvd_size);
		return true;
	}

	return false;
}

void Pipe::remove(AnsiString const & name) {
	ipc::message_queue::remove(name.c_str());
}

} //namespace raven_ipc_ns
