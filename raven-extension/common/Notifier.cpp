//Notifier.cpp
#include <thread>

#include "Notifier.h"
#include "gen-cpp/NotifierAPI.h"

#include <thrift/protocol/TBinaryProtocol.h>
#include <thrift/server/TSimpleServer.h>
#include <thrift/transport/TServerSocket.h>
#include <thrift/transport/TSocket.h>
#include <thrift/transport/TBufferTransports.h>

#define GLOG_NO_ABBREVIATED_SEVERITIES
#include <glog/logging.h>

using namespace ::apache::thrift;
using namespace ::apache::thrift::protocol;
using namespace ::apache::thrift::transport;
using namespace ::apache::thrift::server;

namespace {
    using   TServerTransportImpl    = TServerSocket;
    using   TClientTransportImpl    = TSocket;
    using   TTransportImpl          = TBufferedTransport;
    using   TProtocolImpl           = TBinaryProtocol;

    using   TransportPtr            = std::shared_ptr<TTransport>;
    using   ProtocolPtr             = std::shared_ptr<TProtocol>;

    struct TTransportFactoryImpl : public TTransportFactory {
        TransportPtr    getTransport(TransportPtr trans) override {
            return std::make_shared<TTransportImpl>(trans);
        }
    };
    struct TProtocolFactoryImpl : public TProtocolFactory {
        ProtocolPtr getProtocol(TransportPtr trans) override {
            return std::make_shared<TProtocolImpl>(trans);
        }
    };


    int     THRIFT_PORT             { 9090 };
}

namespace raven_ipc_ns {

struct NotifierAPIHandler 
    : virtual public NotifierAPIIf 
{
    Notifier::Sink      _listener;
    Notifier::ServerPtr _server;
    std::thread         _thread;

    NotifierAPIHandler(Notifier::Sink listener)
        : _listener{ listener }
    { }

    ~NotifierAPIHandler() {
        stop();
    }

    void serve(Notifier::ServerPtr server) {
        _server = server;
        _thread = std::thread([this](){ _server->serve(); });
    }

    void stop() {
        if(_server)
            _server->stop();
        if(_thread.joinable())
            _thread.join();
    }

    void notify(const Message& message) {
        _listener(message.Text);
    }
};

//---------------------------------------------------------------------
Notifier::
Notifier (Conduct conduct)
    : _conduct(conduct)
{
    TransportPtr    socket      { std::make_shared<TClientTransportImpl>("localhost", THRIFT_PORT) };
    TransportPtr    transport   { std::make_shared<TTransportImpl>(socket) };
    ProtocolPtr     protocol    { std::make_shared<TProtocolImpl>(transport) };

    _client = std::make_shared<ClientPtr::element_type>(protocol);
}

Notifier::
Notifier (Sink listener) { 
    ::std::shared_ptr<NotifierAPIHandler>   handler         { std::make_shared<NotifierAPIHandler>(listener) };
    ::std::shared_ptr<TProcessor>           processor       { std::make_shared<NotifierAPIProcessor>(handler) };
    ::std::shared_ptr<TServerTransport>     serverTransport { std::make_shared<TServerTransportImpl>(THRIFT_PORT) };
    ::std::shared_ptr<TTransportFactory>    transportFactory{ std::make_shared<TTransportFactoryImpl>() };
    ::std::shared_ptr<TProtocolFactory>     protocolFactory { std::make_shared<TProtocolFactoryImpl>() };

    _server = std::make_shared<TSimpleServer>(processor, serverTransport, transportFactory, protocolFactory);
    handler->serve(_server);
}

Notifier::
~Notifier () {
    if (_server) {
        _server->stop();
        _server.reset();
    }
}

void Notifier::
notify (AnsiString const & text) {
    //LOG(INFO) << "Notifier: " << text;

    if (_client) {
        try {
            Message         msg;
            TransportPtr    transport{ _client->getOutputProtocol()->getTransport() };
        
            if(!transport->isOpen())
                transport->open();

            if (!transport->isOpen() && (_conduct == Conduct::StopOnFailure)) {
                _client.reset();
                return;
            }

            msg.Text = text;
            _client->notify(msg);
        }
        catch (std::exception const& ex) {
            //LOG(ERROR) << typeid(ex).name() << ": " << ex.what();
            if (_conduct == Conduct::StopOnFailure) {
                _client.reset();
            }
        }
    }
}

void Notifier::
stop() {
    if (_server) {
        _server->stop();
        _server.reset();
    }
}

} //namespace raven_ipc_ns
