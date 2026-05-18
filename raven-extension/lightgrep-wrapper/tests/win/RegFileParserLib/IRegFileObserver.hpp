#ifndef _REG_FILE_OBSERVER_INTERFACES_H__
#define _REG_FILE_OBSERVER_INTERFACES_H__

namespace reg_parser
{

template<class charT>
struct IRegFileObserver
{
	virtual ~IRegFileObserver(){}

    virtual void OnKeyFound(const charT* begin, const charT* end)=0;
    virtual void OnValueFound(const charT* nameBegin, const charT* nameEnd,
                              const charT* dataBegin, const charT* dataEnd)=0;
};

}//namespace reg_parser

#endif //_REG_FILE_OBSERVER_INTERFACES_H__