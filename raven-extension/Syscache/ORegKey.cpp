//ORegKey.cpp

#include "stdafx.h"

#include <iomanip>

#include "ORegKey.h"
#include "win_utils.h"

#define MAX_KEY_NAME 255		// Maximum length for Registry key name
#define MAX_VALUE_NAME 16383	// Maximum length for Registry value name
#define MAX_DATA 1024000		// Maximum length for Registry value data

using   raven::status_2_string;
using   Buffer = std::vector<BYTE>;

ORegKey::ORegKey(FilePath const& path) {
    if (auto status = OROpenHive(path.c_str(), &_orhkey) != ERROR_SUCCESS) {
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
                                     NULL, NULL, last_write_time) != ERROR_SUCCESS)
    {
        throw std::runtime_error(status_2_string("ORQueryInfoKey", status));
    }
}

WideString  ORegKey::get_sub_name(DWORD sub_no) const {
    TCHAR       buf[MAX_KEY_NAME];
    DWORD       buf_len = raven::array_size(buf) - 1;

    if (auto status = OREnumKey(_orhkey, sub_no, buf, &buf_len, NULL, NULL, NULL) != ERROR_SUCCESS) {
        throw std::runtime_error(status_2_string("OREnumKey", status));
    }

    return buf;
}

NamedValue  ORegKey::get_value(DWORD val_no) const {
    WCHAR	    buf[MAX_VALUE_NAME];
    DWORD       buf_len = raven::array_size(buf) - 1;
    DWORD	    val_type;
    DWORD	    val_size{ 0 };
    Buffer      value;

    if (auto status = OREnumValue(_orhkey, val_no, buf, &buf_len, &val_type, NULL, &val_size) != ERROR_MORE_DATA) {
        throw std::runtime_error(status_2_string("OREnumValue 1", status));
    }

    value.resize(val_size + 2);
    if (auto status = OREnumValue(_orhkey, val_no, buf, &buf_len, &val_type, value.data(), &val_size) != ERROR_SUCCESS) {
        throw std::runtime_error(status_2_string("OREnumValue 2", status));
    }

    std::wostringstream conv;

    switch (val_type) {
        case REG_SZ: {
            conv << reinterpret_cast<wchar_t*>(value.data());
            break;
        }
        case REG_EXPAND_SZ: {
            const auto  casted = reinterpret_cast<wchar_t*>(value.data());
            TCHAR       buffer[32000];
            ExpandEnvironmentStrings(casted, buffer, raven::array_size(buffer) / sizeof(TCHAR));
            conv << buffer;
            break;
        }
        case REG_MULTI_SZ: {
            wchar_t const * str = reinterpret_cast<wchar_t*>(value.data());

            while (*str) {
                size_t  len = wcslen(str);
                conv << str;
                str += (len + 1);
            }
            break;
        }
        case REG_DWORD: {
            conv << *reinterpret_cast<unsigned long*>(value.data());
            break;
        }
        case REG_QWORD: {
            conv << *reinterpret_cast<unsigned long long*>(value.data());
            break;
        }
        case REG_BINARY: {
            for (auto i = 0; i < value.size(); i++) {
                conv << L" " << std::uppercase << std::hex << \
                    std::setw(2) << std::setfill(L'0') << static_cast<uint16_t>(value[i]);
            }
            break;
        }
        default:
            throw std::runtime_error("get_value: uknown type " + std::to_string(val_type));
    }

    return NamedValue { buf, conv.str() };
}