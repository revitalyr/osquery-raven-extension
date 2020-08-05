//ORegKey.h
#pragma once

#include "offreg.h"
#include "TypedValue.h"

struct  ORegKey {
    using           Ptr = std::shared_ptr<ORegKey>;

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

