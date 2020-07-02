//ORegKey.cpp

#include "stdafx.h"

#include "ORegKey.h"

#include "win_utils.h"

#define MAX_KEY_NAME 255		// Maximum length for Registry key name
#define MAX_VALUE_NAME 16383	// Maximum length for Registry value name
#define MAX_DATA 1024000		// Maximum length for Registry value data

using raven::status_2_string;

ORegKey::ORegKey(FilePath const& path) {
    if (auto status = OROpenHive(path.c_str(), &_orhkey)) {
        throw std::runtime_error(status_2_string("OROpenHive", status));
    }
}

ORegKey::ORegKey(ORegKey const& parent, WideString const& sub_key) {
    if (auto status = OROpenKey(parent._orhkey, sub_key.c_str(), &_orhkey) != ERROR_SUCCESS) {
        throw std::runtime_error(status_2_string("OROpenKey", status));
    }
}

ORegKey::~ORegKey() {
    ORCloseKey(_orhkey);
}

void ORegKey::query_info(DWORD* n_subkeys, DWORD* n_values, FILETIME* last_write_time) const {
    if (auto status = ORQueryInfoKey(_orhkey, NULL, NULL, n_subkeys,
        NULL, NULL, n_values, NULL,
        NULL, NULL, last_write_time); status != ERROR_SUCCESS)
    {
        throw std::runtime_error(status_2_string("ORQueryInfoKey", status));
    }
}

WideString  ORegKey::get_sub_name(DWORD sub_no) const {
    TCHAR       buf[MAX_KEY_NAME];
    DWORD       buf_len = raven::array_size(buf) - 1;

    if (auto status = OREnumKey(_orhkey, sub_no, buf, &buf_len,
        NULL, NULL, NULL); status != ERROR_SUCCESS) {
        throw std::runtime_error(status_2_string("OREnumKey", status));
    }

    return buf;
}

