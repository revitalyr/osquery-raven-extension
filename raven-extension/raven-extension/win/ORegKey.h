//ORegKey.h
#pragma once

#include <stack>
#include <boost/iterator/iterator_facade.hpp>

#include "offreg.h"
#include "base_types.h"

struct NamedValue {
    using           Buffer = std::vector<BYTE>;

    WideString      _name;
    Buffer          _value;
    DWORD	        _type;
    DWORD	        _size{ 0 };

    WideString      str_value() const;
    WideString      decode_16LE() const;
};

class   oregkey_iterator;

struct  ORegKey {
    struct Info {
        DWORD       n_subkeys       { 0 };
        DWORD       max_sub_key_len { 0 };
        DWORD       n_values        { 0 };
        DWORD       max_val_name_len{ 0 };
        DWORD       max_value_len   { 0 };
        FILETIME    last_write_time { 0 };
    };
    ORHKEY          _orhkey;

                    ORegKey(FilePath const & path);
                    ORegKey(ORegKey const & parent, WideString const & sub_key);
                    ~ORegKey();

    Info            query_info() const;
    WideString      get_sub_name(DWORD sub_no) const;
    NamedValue      get_value(DWORD val_no) const;

    using           const_iterator = oregkey_iterator;
    const_iterator  begin() const;
    const_iterator  end() const;
    bool            operator==(ORegKey const& other) const;
};

class oregkey_iterator
    : public boost::iterator_facade<oregkey_iterator, NamedValue, boost::forward_traversal_tag>
{
private:
    struct Node {
        ORegKey         _orkey;
        WideString      _name;
        ORegKey::Info   _info;
        DWORD           _subkey_no{ 0 };
        DWORD           _value_no{ 0 };
    };

    using           Stack = std::stack<Node>;
    friend          class boost::iterator_core_access;
    Stack           _path;
    NamedValue      _current;

    Node          & node();
    void            update_node();

    //boost::iterator_*
    void            increment();
    bool            equal(oregkey_iterator const& other) const;
    NamedValue    & dereference() const;
public:
                    oregkey_iterator();
    explicit        oregkey_iterator(ORegKey const& orkey);
    ORegKey       & oregkey() const;
    ORegKey       & oregkey();
};