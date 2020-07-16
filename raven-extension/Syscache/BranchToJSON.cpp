//BranchToJSON.cpp
#include "stdafx.h"

#include "BranchToJSON.h"
#include "win_utils.h"

using namespace std;
using namespace raven;

namespace {
    AnsiString  to_json(NamedValue const& nv) {
        StreamBuf   buf;
        {
            Fringer fringer{ buf, "{", "}" };

            quote(buf, wide_2_ansi(nv._name)) << ":";
            quote(buf, wide_2_ansi(nv.str_value()));
        }
        return buf.str();
    }
}

Fringer::Fringer(StreamBuf& buf, AnsiString const& open, AnsiString const& close)
    : _buf{ buf }
    , _close{ close }
{
    _buf << open;
}

Fringer::~Fringer() {
    _buf << _close;
}

StreamBuf& quote(StreamBuf& buf, AnsiString const& text) {
    Fringer fringer{ buf, "\"", "\"" };
    buf << text;
    return buf;
}


BranchToJSON::BranchToJSON(ORegKey const& orkey) {
    _path.push({ orkey });
    update_node();
}

void BranchToJSON::update_node() {
    Node& n{ _path.top() };
    n._info = n._orkey.query_info();
}


bool BranchToJSON::process_values(StreamBuf& buf) {
    Node& n{ _path.top() };
    bool        has_values{ n._info.n_values > 0 };

    if (has_values) {
        quote(buf, "Values") << ": ";

        Fringer fringer{ buf, "[", "]" };

        for (DWORD val_no{ 0 }; val_no < n._info.n_values; ++val_no) {
            buf << (val_no > 0 ? "," : "") << to_json(n._orkey.get_value(val_no));
        }
    }

    return has_values;
}

bool BranchToJSON::process_branch(StreamBuf& buf) {
    Node& n{ _path.top() };
    bool        result{ true };
    bool        need_comma{ process_values(buf) };

    if (n._info.n_subkeys > 0) {

        if (need_comma)
            buf << ",";

        for (DWORD sub_no{ 0 }; sub_no < n._info.n_subkeys; ++sub_no) {
            WideString  sub_name{ n._orkey.get_sub_name(sub_no) };

            quote(buf, wide_2_ansi(sub_name)) << ":";

            Fringer fringer{ buf, "{", "}" };
            _path.push({ ORegKey(n._orkey, sub_name) });
            update_node();

            if ((result = process_branch(buf)) == false)
                break;
        }
    }
    else
        result = false;

    return result;
}

StreamBuf& BranchToJSON::get_next(StreamBuf& buf) {
    Fringer fringer{ buf, "{", "}" };
    process_branch(buf);

    return buf;
}
