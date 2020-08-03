//ORegKey.cpp

#include "stdafx.h"

#include <iomanip>

#include "ORegKey.h"
#include "win_utils.h"

#define MAX_KEY_NAME 255		// Maximum length for Registry key name
#define MAX_VALUE_NAME 16383	// Maximum length for Registry value name
#define MAX_DATA 1024000		// Maximum length for Registry value data

using   raven::error_2_string;
using   raven::wide_2_ansi;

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
    DWORD       buf_len = raven::array_size(buf) - 1;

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

//---------------------------------------------------------------------
WideString TypedValue::str_value() const {
    std::wostringstream conv;

    switch (_type) {
        case REG_NONE:
            break;
        case REG_SZ: {
            conv << reinterpret_cast<wchar_t const*>(_value.data());
            break;
        }
        case REG_EXPAND_SZ: {
            const auto  casted = reinterpret_cast<wchar_t const*>(_value.data());
            WCHAR       buffer[32000];
            ExpandEnvironmentStringsW(casted, buffer, raven::array_size(buffer) / sizeof(TCHAR));
            conv << buffer;
            break;
        }
        case REG_MULTI_SZ: {
            wchar_t const* str = reinterpret_cast<wchar_t const*>(_value.data());

            while (*str) {
                size_t  len = wcslen(str);
                conv << str;
                str += (len + 1);
            }
            break;
        }
        case REG_DWORD: {
            conv << *reinterpret_cast<unsigned long const*>(_value.data());
            break;
        }
        case REG_QWORD: {
            wchar_t buffer [100];

            swprintf(buffer, SizeOfArray(buffer), L"0x%I64x", *reinterpret_cast<unsigned long long const*>(_value.data()));

            return WideString(buffer);
            //conv << *reinterpret_cast<unsigned long long const*>(_value.data());
            //break;
        }
        case REG_BINARY: {
            for (auto i = 0; i < _value.size(); i++) {
                conv << L" " << std::uppercase << std::hex << \
                    std::setw(2) << std::setfill(L'0') << static_cast<uint16_t>(_value[i]);
            }
            break;
        }
        default:
            throw std::runtime_error("str_value: uknown type " + std::to_string(_type));
    }

    return conv.str();
}

WideString TypedValue::decode_16LE() const {
    if (_type != REG_BINARY)
        throw std::runtime_error("decode_16LE: only REG_BINARY accepted");
    return WideString(reinterpret_cast<wchar_t const*>(_value.data()), _value.size() / sizeof(wchar_t));
}
