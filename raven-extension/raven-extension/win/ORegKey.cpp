//ORegKey.cpp

#include "stdafx.h"

#include "ORegKey.h"
#include "win_utils.h"

#define MAX_KEY_NAME 255		// Maximum length for Registry key name
#define MAX_VALUE_NAME 16383	// Maximum length for Registry value name
#define MAX_DATA 1024000		// Maximum length for Registry value data

using   raven_ns::error_2_string;
using   raven_ns::wide_2_ansi;

ORegKey::ORegKey(FilePath const& path) {
    if (DWORD status = OROpenHive(path.c_str(), &_orhkey) != ERROR_SUCCESS) {
        throw std::runtime_error(error_2_string("OROpenHive", status));
    }
    load_query_info();
}

ORegKey::ORegKey(ORegKey const& parent, WideString const& sub_key) {
    if (auto status = OROpenKey(parent._orhkey, sub_key.c_str(), &_orhkey) != ERROR_SUCCESS) {
        throw std::runtime_error(error_2_string("OROpenKey", status));
    }
    load_query_info();
}

ORegKey::~ORegKey() {
    ORCloseKey(_orhkey);
}


void ORegKey::load_query_info() {
    if (auto status = ORQueryInfoKey(_orhkey, NULL, NULL, &_info.n_subkeys, &_info.max_sub_key_len, 
                                     NULL, &_info.n_values, &_info.max_val_name_len,
                                     &_info.max_value_len, NULL, &_info.last_write_time) != ERROR_SUCCESS)
    {
        throw std::runtime_error(error_2_string("ORQueryInfoKey", status));
    }
}

WideString  ORegKey::get_sub_name(DWORD sub_no) const {
    WCHAR       buf[MAX_KEY_NAME];
    DWORD       buf_len = raven_ns::array_size(buf) - 1;

    if (auto status = OREnumKey(_orhkey, sub_no, buf, &buf_len, NULL, NULL, NULL) != ERROR_SUCCESS) {
        throw std::runtime_error(error_2_string("OREnumKey", status));
    }

    return buf;
}


TypedValue  ORegKey::get_value(WideString const& val_name) const {
    DWORD	      val_size{ 0 };
    TypedValue  result;

    if (auto status = ORGetValue(_orhkey, NULL, PCWSTR(val_name.c_str()), NULL, NULL, &val_size) == ERROR_SUCCESS) {
        result._value.resize(val_size);

        if (auto status = ORGetValue(_orhkey, NULL, PCWSTR(val_name.c_str()),
                                     &result._type, result._value.data(), &val_size) != ERROR_SUCCESS) {
            throw std::runtime_error(error_2_string("ORGetValue " + wide_2_ansi(val_name), status));
        }
    }

    return result;
}

