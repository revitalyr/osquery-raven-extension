#ifndef _POOL_DEF_H_INCLUDED_
#define _POOL_DEF_H_INCLUDED_

#include <boost/pool/pool_alloc.hpp>
#include <map>
#include <vector>
#include <list>
#include <string>

template<class _Kty, class _Ty>
class QMap : public std::map< _Kty, _Ty, std::less<_Kty>, 
							  boost::fast_pool_allocator< std::pair<_Kty,_Ty> > >
{};

template<class _Ty>
class QVect : public std::vector< _Ty, boost::pool_allocator<_Ty> >
{};

template<class _Ty>
class QList : public std::list< _Ty, boost::pool_allocator<_Ty> >
{};

template<class _Ty>
class QStringStream : public std::basic_stringstream< _Ty,std::char_traits<_Ty>, 
                                                      boost::pool_allocator<_Ty> >
{};

template<class _Ty>
class QString: public std::basic_string<_Ty,std::char_traits<_Ty>,
										boost::pool_allocator<_Ty> >
{
	typedef std::basic_string<_Ty,std::char_traits<_Ty>,
							  boost::pool_allocator<_Ty> >
	BaseClass;
public:
    QString(){}
	// construct from [_First, _Last), const pointers
	QString(const _Ty* first,const _Ty* last)
		: BaseClass(first,last)
	{}
};

#endif // _POOL_DEF_H_INCLUDED_