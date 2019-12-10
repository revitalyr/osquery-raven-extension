//Notifier.cpp
#include <thrift/protocol/TBinaryProtocol.h>
#include <thrift/server/TSimpleServer.h>
#include <thrift/transport/TServerSocket.h>
#include <thrift/transport/TBufferTransports.h>

#include "Notifier.h"
#include "gen-cpp/NotifierAPI.h"

using namespace ::apache::thrift;
using namespace ::apache::thrift::protocol;
using namespace ::apache::thrift::transport;
using namespace ::apache::thrift::server;

namespace raven_ipc_ns {
  class NotifierAPIHandler : virtual public NotifierAPIIf {
   public:
    NotifierAPIHandler() {
      // Your initialization goes here
    }

    void notify(const Message& message) {
      // Your implementation goes here
      printf("notify\n");
    }
  };


Notifier::
Notifier (AnsiString const & end_point)
	: _end_point{ end_point }
{ }

Notifier::
Notifier (AnsiString const & end_point, Sink listener)
	: _end_point{ end_point }
	, _listener{ listener }
{ }

Notifier::
~Notifier () {
}

void Notifier::
start () {
	if( _listener )
		throw ListenerCantBeServer(_end_point);
}

void Notifier::
notify (AnsiString const & msg) {
}

} //namespace raven_ipc_ns
