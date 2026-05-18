//OsQueryClient.h
#pragma once

#include <thread>

#include <boost/process.hpp>

#include <osquery/extensions/interface.h>

#include "base_types.h"

namespace   bp = boost::process;
using       Rows = osquery::QueryData;

namespace raven_ns {
    class OsQueryClient {
        using           CmdStream = bp::opstream;
        using           OutStream = bp::ipstream;
        using           ClientOSQ = osquery::ExtensionManagerClient;
        using           ClientOSQPtr = std::unique_ptr<ClientOSQ>;
        enum class      CheckDiff { Yes, No };

        FilePath        _extension_binary;
        bp::child       _osqueryi;
        CmdStream       _osq_cmd;
        ClientOSQPtr    _osq_client;

    public:
                        OsQueryClient(FilePath const& extension_binary = "lightgrep_mem_extension");
        virtual         ~OsQueryClient();
        virtual void    SetUp();
        virtual void    TearDown();
        ClientOSQ     & osq_client();
    };
}

