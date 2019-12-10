//Notifier.h
#pragma once

#include <functional>

#include "base_types.h"

namespace raven_ipc_ns {

	struct Notifier {
		using		Sink = std::function<void (AnsiString const &msg)>;
		using		ListenerCantBeServer = std::logic_error;

		AnsiString	_end_point;
		Sink		_listener;

					Notifier	(AnsiString const & end_point);	                        ///< Server
					Notifier	(AnsiString const & end_point, Sink listener);			///< Client
					~Notifier	();

		void		start		();
		void		notify		(AnsiString const & msg);
	};
} //namespace raven_ipc_ns
