#ifndef __FULL_OBSERVER_H_INCLUDED__
#define __FULL_OBSERVER_H_INCLUDED__

#include "IRegFileObserver.hpp"
#include "pool_def.hpp"

namespace reg_parser
{

template<class charT>
class CRegFullObserver:public IRegFileObserver<charT>
{
    typedef QString<charT> StringT;
    
	struct ValueNode
    {
        StringT name_;
        StringT data_;
    };

    typedef QVect<ValueNode> ValuesVect;
	typedef std::pair<StringT,ValuesVect> Key;
    typedef QList<Key> KeysList;
    KeysList keysList_;

	KeysList::iterator curKey_;
public:

    // Overrides
    void OnKeyFound(const charT* begin, const charT* end)
    {
		StringT kname(begin,end);

		keysList_.push_back( std::make_pair(kname,ValuesVect()) );	
		
		curKey_ = keysList_.end();
		--curKey_;
    }
    void OnValueFound(const charT* nameBegin, 
                      const charT* nameEnd,
                      const charT* dataBegin,
                      const charT* dataEnd)
    {
		if( keysList_.empty() )
			throw std::exception("Keys list is empty");
        
		curKey_->second.push_back( ValueNode() );
		ValuesVect::iterator last = curKey_->second.end();
		--last;

		last->name_ = StringT(nameBegin,nameEnd);
		last->data_ = StringT(dataBegin,dataEnd);
	}
};

}//namespace reg_parser

#endif // __FULL_OBSERVER_H_INCLUDED__