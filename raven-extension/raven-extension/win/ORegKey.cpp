//ORegKey.cpp

#include "stdafx.h"

#include <iomanip>

#include "ORegKey.h"
#include "win_utils.h"

#define MAX_KEY_NAME 255		// Maximum length for Registry key name
#define MAX_VALUE_NAME 16383	// Maximum length for Registry value name
#define MAX_DATA 1024000		// Maximum length for Registry value data

using   raven::error_2_string;

ORegKey::ORegKey(FilePath const& path) {
    if (DWORD status = OROpenHive(path.c_str(), &_orhkey) != ERROR_SUCCESS) {
        throw std::runtime_error(error_2_string("OROpenHive", status));
    }
}

ORegKey::ORegKey(ORegKey const& parent, WideString const& sub_key) {
    if (auto status = OROpenKey(parent._orhkey, sub_key.c_str(), &_orhkey) != ERROR_SUCCESS) {
        throw std::runtime_error(error_2_string("OROpenKey", status));
    }
}

ORegKey::~ORegKey() {
    ORCloseKey(_orhkey);
}

ORegKey::Info ORegKey::query_info() const {
    Info    info;

    if (auto status = ORQueryInfoKey(_orhkey, NULL, NULL, &info.n_subkeys, &info.max_sub_key_len, 
                                     NULL, &info.n_values, &info.max_val_name_len,
                                     &info.max_value_len, NULL, &info.last_write_time) != ERROR_SUCCESS)
    {
        throw std::runtime_error(error_2_string("ORQueryInfoKey", status));
    }

    return info;
}

WideString  ORegKey::get_sub_name(DWORD sub_no) const {
    WCHAR       buf[MAX_KEY_NAME];
    DWORD       buf_len = raven::array_size(buf) - 1;

    if (auto status = OREnumKey(_orhkey, sub_no, buf, &buf_len, NULL, NULL, NULL) != ERROR_SUCCESS) {
        throw std::runtime_error(error_2_string("OREnumKey", status));
    }

    return buf;
}

NamedValue  ORegKey::get_value(DWORD val_no) const {
    auto        info{ query_info() };
    CharBuffer  val_name(info.max_val_name_len + 2);
    DWORD       val_name_len{ DWORD(val_name.size()) };
    NamedValue  result;

    result._value.resize(static_cast<size_t>( (result._size = info.max_value_len) ));
    if (auto status = OREnumValue(_orhkey, val_no, PWSTR(val_name.data()), &val_name_len, 
                                   &result._type, result._value.data(), &result._size) != ERROR_SUCCESS) {
        throw std::runtime_error(error_2_string("OREnumValue 2", status));
    }
    result._name = WideString(reinterpret_cast<wchar_t*>(val_name.data()), val_name_len);
    result._value.resize(static_cast<size_t>(result._size));

    return result;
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
WideString NamedValue::str_value() const {
    std::wostringstream conv;

    switch (_type) {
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

WideString NamedValue::decode_16LE() const {
    if (_type != REG_BINARY)
        throw std::runtime_error("decode_16LE: only REG_BINARY accepted");
    return WideString(reinterpret_cast<wchar_t const*>(_value.data()), _value.size() / sizeof(wchar_t));
}
//---------------------------------------------------------------------
oregkey_iterator::oregkey_iterator() {
}

oregkey_iterator::oregkey_iterator(ORegKey const& orkey) {
    _path.push( { orkey, L"" } );

    Node  & n{ node() };
    n._info = oregkey().query_info();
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

    if (n._value_no < n._info.n_values) {
        _current = oregkey().get_value(n._value_no++);

        if (_path.size() == 1)
            return;

        _current._name = _path.top()._name + L"[" + _current._name + L"]";
    }

    if (n._subkey_no < n._info.n_subkeys) {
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
        else {
            _current._name = L"";
            _current._value.clear();
        }
    }
}

void oregkey_iterator::update_node() {
    Node& n{ node() };
    n._info = oregkey().query_info();
}

bool oregkey_iterator::equal(oregkey_iterator const& other) const {
    return (_path.size() == other._path.size()) && (oregkey() == other.oregkey());
}

NamedValue & oregkey_iterator::dereference() const {
    return const_cast<NamedValue&>(_current);
}

