#ifndef __OBSERVERS_POOL_H_INCLUDED__
#define __OBSERVERS_POOL_H_INCLUDED__

#include "IRegFileObserver.hpp"
#include "pool_def.hpp"

namespace reg_parser
{

template<class charT>
class CRegObserversPool:public IRegFileObserver<charT>
{
	typedef IRegFileObserver<charT> ObserverT;
    typedef QList<ObserverT*> ObserversList;
    ObserversList observersList_;

public:
    void PushBack(ObserverT* pObserver)
	{
		observersList_.push_back(pObserver);
	}

	// Overrides
    void OnKeyFound(const charT* begin, const charT* end)
    {
		std::for_each(observersList_.begin(),
					  observersList_.end(),
					  boost::bind(&ObserverT::OnKeyFound,_1,begin,end));
    }
    void OnValueFound(const charT* nameBegin, const charT* nameEnd,
                      const charT* dataBegin, const charT* dataEnd)
    {
		std::for_each(observersList_.begin(),
					  observersList_.end(),
					  boost::bind(&ObserverT::OnValueFound,_1,
								  nameBegin,nameEnd,dataBegin,dataEnd));
    }
};

}

#endif // __OBSERVERS_POOL_H_INCLUDED__