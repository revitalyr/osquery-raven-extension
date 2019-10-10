//Pipe_IPC.h
#pragma once

#include <boost/interprocess/ipc/message_queue.hpp>

#include "base_types.h"

namespace raven_ipc_ns {
	namespace ipc = boost::interprocess;

	struct Pipe {
		AnsiString			_name;
		ipc::message_queue	_pipe;
		size_t				_size_buf;

							Pipe	(AnsiString const & name, size_t size_buf, size_t max_msg);	                        ///< Server
                            Pipe    (AnsiString const & name, size_t size_buf, size_t max_msg, bool open_or_create);    ///< Client-Server
							Pipe	(AnsiString const & name, size_t size_buf);					                        ///< Client
							~Pipe	();
		bool				send	(AnsiString const & msg, TimeSpan time_out);
		bool				receive	(AnsiString       & msg, TimeSpan time_out);
		static void			remove	(AnsiString const & name);
	};

	template<typename T>
	inline Pipe& operator<<(Pipe& pipe, T const& x) {
		return pipe;
	}
} //namespace raven_ipc_ns
