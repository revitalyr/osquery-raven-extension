//Notifier.h
#pragma once

#include <memory>
#include <functional>

#include "base_types.h"

namespace apache { namespace thrift { namespace server { class	TSimpleServer; } } }

namespace raven_ipc_ns {
	class			NotifierAPIClient;

	struct Notifier {
		using		Sink = std::function<void (AnsiString const &msg)>;
		using		ListenerCantBeServer = std::logic_error;
		using		ServerPtr = std::shared_ptr<::apache::thrift::server::TSimpleServer>;
		using		ClientPtr = std::shared_ptr<NotifierAPIClient>;

		enum		Conduct {None, StopOnFailure};
		ServerPtr	_server;
		ClientPtr	_client;
		Conduct		_conduct;

					Notifier	(Conduct conduct);
					Notifier	(Sink listener);
					~Notifier	();

		void		notify		(AnsiString const & text);
		void		stop		();
	};
} //namespace raven_ipc_ns
