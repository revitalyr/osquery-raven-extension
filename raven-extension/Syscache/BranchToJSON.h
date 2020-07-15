//BranchToJSON.h
#pragma once

#include "ORegKey.h"

using StreamBuf = std::ostringstream;

struct BranchToJSON {
    struct Node {
        ORegKey         _orkey;
        ORegKey::Info   _info;
        DWORD           _subkey_no{ 0 };
    };

    using       Stack = std::stack<Node>;
    Stack       _path;

                BranchToJSON(ORegKey const& orkey);
    void        update_node();
    bool        process_values(StreamBuf& buf);
    bool        process_branch(StreamBuf& buf);
    StreamBuf & get_next(StreamBuf& buf);
};

struct Fringer {
    StreamBuf & _buf;
    AnsiString  _close;

                Fringer(StreamBuf& buf, AnsiString const& open, AnsiString const& close);
                ~Fringer();
};

StreamBuf& quote(StreamBuf& buf, AnsiString const& text);

