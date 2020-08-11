//TypedValue.h
#pragma once

#include "base_types.h"

struct TypedValue {
    using           Buffer = std::vector<BYTE>;

    Buffer          _value;
    DWORD	          _type{ 0 };

                    TypedValue() = default;
                    TypedValue(DWORD type, DWORD size);
    WideString      str_value() const;
    WideString      decode_16LE() const;
};

