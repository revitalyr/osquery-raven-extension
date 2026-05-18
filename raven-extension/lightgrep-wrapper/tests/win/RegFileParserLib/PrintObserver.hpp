#ifndef __PRINT_OBSERVER_H_INCLUDED__
#define __PRINT_OBSERVER_H_INCLUDED__

#include "IRegFileObserver.hpp"
#include "pool_def.hpp"
#include <string>

namespace reg_parser
{
	
template<class charT,class streamT>
class CRegPrintObserver:public IRegFileObserver<charT>
{
	typedef QString<charT> StringT;

	streamT& out_;
public:
	CRegPrintObserver(streamT& out)
		: out_(out)
	{}

	void OnKeyFound(const charT* begin, const charT* end)
	{
		StringT kname(begin,end);

		out_ << "\n[" << kname.c_str() << "]\n";
	}
	
	void OnValueFound(const charT* nameBegin, const charT* nameEnd,
					  const charT* dataBegin, const charT* dataEnd)
	{
		StringT vname(nameBegin,nameEnd);
		StringT vdata(dataBegin,dataEnd);

		out_ << vname.c_str() 
			 << "="
			 << vdata.c_str()
			 << std::endl;
	}
};

}//namespace reg_parser

#endif // __PRINT_OBSERVER_H_INCLUDED__