//TypedValue.cpp
#include <iomanip>

#include "TypedValue.h"
#include "win_utils.h"

TypedValue::TypedValue(DWORD type, DWORD size)
    : _type{ type }
{
    _value.resize(size);
}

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
            ExpandEnvironmentStringsW(casted, buffer, raven_ns::array_size(buffer) / sizeof(TCHAR));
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
