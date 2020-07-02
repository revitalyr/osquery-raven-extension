//ORegKey.h
#pragma once

#include "offreg.h"
#include "base_types.h"

struct ORegKey {
    ORHKEY      _orhkey;

                ORegKey(FilePath const & path);
                ORegKey(ORegKey const & parent, WideString const & sub_key);
                ~ORegKey();
    void        query_info(DWORD * n_subkeys, DWORD * n_values, FILETIME * last_write_time) const;
    WideString  get_sub_name(DWORD sub_no) const;
};

