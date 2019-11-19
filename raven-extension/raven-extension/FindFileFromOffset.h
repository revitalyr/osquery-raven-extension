#pragma once

#include <memory>
#include <string>
#include <functional>
#include <list>
#include <vector>

#include "base_types.h"

typedef std::function<std::list<INT64>(LONGLONG const& off, LONGLONG const& size)> MatchFunc;
// true - continue, false - stop
typedef std::function<void(std::function<bool(INT64 nOffset, ULONG nTotalNumberOfRecords)> f)> EnumFunc;

typedef std::function<void(INT64 const& nOffset, const void* blob, size_t blob_size)> SetDataFunc;
typedef std::function<std::vector<char>(INT64 const& nOffset)> GetDataFunc;

typedef std::function<void(INT64 const& nOffset, std::u16string const& path)> SetPathFunc;
typedef std::function<std::u16string(INT64 const& nOffset)> GetPathFunc;

typedef std::function<void(ULONG i, ULONG Non)> UpdateFunc;
typedef std::function<bool()> CancelFunc;

class IFindFileFromOffset
{
protected:
	MatchFunc _matchFunc;
	EnumFunc _enumFunc;
	GetDataFunc _getDataFunc;
	SetDataFunc _setDataFunc;
	GetPathFunc _getPathFunc;
	SetPathFunc _setPathFunc;

public:
	virtual ~IFindFileFromOffset() {};
	virtual operator bool()=0;

	virtual void Search(UpdateFunc updateFunc, CancelFunc cancelFunc)=0;

	void SetCallbacks(MatchFunc matchFunc, EnumFunc enumFunc,
		SetDataFunc setDataFunc, GetDataFunc getDataFunc,
		SetPathFunc setPathFunc, GetPathFunc getPathFunc )
	{
		_matchFunc = matchFunc;
		_enumFunc = enumFunc;
		_setDataFunc = setDataFunc;
		_getDataFunc = getDataFunc;
		_setPathFunc = setPathFunc;
		_getPathFunc = getPathFunc;
	}
};

using IFindFileFromOffsetPtr = std::shared_ptr<IFindFileFromOffset>;

class FindFileFromOffset
{
	IFindFileFromOffsetPtr _impl;

public:
	FindFileFromOffset(FindFileFromOffset const&) = delete;
	FindFileFromOffset& operator =(FindFileFromOffset const&) = delete;

	FindFileFromOffset(std::string const& fs, std::string const& drive);
	~FindFileFromOffset();

	explicit operator bool();

	void Search(UpdateFunc updateFunc, CancelFunc cancelFunc);

	void SetCallbacks(MatchFunc matchFunc, EnumFunc enumFunc,
		SetDataFunc setDataFunc, GetDataFunc getDataFunc,
		SetPathFunc setPathFunc, GetPathFunc getPathFunc)
	{
		_impl->SetCallbacks(matchFunc, enumFunc, setDataFunc, getDataFunc, setPathFunc, getPathFunc);
	}

	// empty: not supported
	static std::string GetFSType(std::string const& drive);
};

using FindFileFromOffsetPtr = std::shared_ptr<FindFileFromOffset>;
