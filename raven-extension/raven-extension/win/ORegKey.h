//ORegKey.h
#pragma once

#include <stack>
#include <boost/iterator/iterator_facade.hpp>

#include "offreg.h"
#include "base_types.h"

struct TypedValue {
    using           Buffer = std::vector<BYTE>;

    Buffer          _value;
    DWORD	          _type{ 0 };

    WideString      str_value() const;
    WideString      decode_16LE() const;
};

class   oregkey_iterator;

struct  ORegKey {
    struct Info {
        DWORD       n_subkeys       { 0 };
        DWORD       max_sub_key_len { 0 };
        DWORD       n_values        { 0 };
        DWORD       max_val_name_len{ 0 };
        DWORD       max_value_len   { 0 };
        FILETIME    last_write_time { 0 };
    }               _info;
    ORHKEY          _orhkey;

                    ORegKey(FilePath const & path);
                    ORegKey(ORegKey const & parent, WideString const & sub_key);
                    ~ORegKey();

    void            load_query_info();
    WideString      get_sub_name(DWORD sub_no) const;
    TypedValue      get_value(WideString const & val_name) const;
};

