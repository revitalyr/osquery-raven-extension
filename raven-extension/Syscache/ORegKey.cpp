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

ORegKey::const_iterator  ORegKey::begin() const {
    return const_iterator(*this);
}

ORegKey::const_iterator  ORegKey::end() const {
    return const_iterator();
}

bool ORegKey::operator==(ORegKey const& other) const {
    return this->_orhkey == other._orhkey;
}

//---------------------------------------------------------------------
oregkey_iterator::oregkey_iterator() {
}

oregkey_iterator::oregkey_iterator(ORegKey const& orkey) {
    _path.push( { orkey, L"" } );

    Node  & n{ node() };
    oregkey().query_info(&n._subkeys_cnt, &n._values_cnt, &n._last_write_time);
    increment();
}

ORegKey& oregkey_iterator::oregkey() {
    return const_cast<ORegKey&>(node()._orkey);
}

ORegKey& oregkey_iterator::oregkey() const {
    return const_cast<oregkey_iterator*>(this)->oregkey();
}

oregkey_iterator::Node& oregkey_iterator::node() {
    return _path.top();
}

void oregkey_iterator::increment() {
    Node  & n{ node() };

    if (n._value_no < n._values_cnt) {
        _current = oregkey().get_value(n._value_no++);

        if (_path.size() == 1)
            return;

        _current._name = _path.top()._name + L"[" + _current._name + L"]";
    }

    if (n._subkey_no < n._subkeys_cnt) {
        WideString  sub_name{ oregkey().get_sub_name(n._subkey_no++) };
        WideString  path_name{ _path.top()._name + L":" + sub_name };

        _path.push({ ORegKey(oregkey(), sub_name), path_name });
        update_node();
        increment();
    }
    else {
        _path.pop();
        update_node();
        if (!_path.empty())
            increment();
        else
            _current._name = _current._value = L"";
    }
}

void oregkey_iterator::update_node()
{
    Node& nn{ node() };
    oregkey().query_info(&nn._subkeys_cnt, &nn._values_cnt, &nn._last_write_time);
}

bool oregkey_iterator::equal(oregkey_iterator const& other) const {
    return (_path.size() == other._path.size()) && (oregkey() == other.oregkey());
}

NamedValue & oregkey_iterator::dereference() const {
    return const_cast<NamedValue&>(_current);
}

