#pragma once
#include <vector>
#include <list>
#include <string>
#include <map>

#include <boost/thread.hpp>

#include "DataProcessor.h"
#include "bulk_extractor_api.h"
#include "be_api.h"
#include "library_loader.h"

#ifdef _WIN32_DISABLED
#include "LoadDll.h"
#endif

class CFunctionBE : public CFunctionBlock
{
public:

	class CBEResult
	{
	public:
		CBEResult(uint64_t arg, const char *name, const char *pos, size_t hit_index,
               const char *feature, size_t feature_len,
               const char *context, size_t context_len)
		{
			m_arg = arg;
			m_name = name;
			m_pos = pos;
			m_hit_index = hit_index;
			m_feature.assign(feature, feature + feature_len);
			m_context.assign(context, context + context_len);
		}

		uint64_t m_arg;
		std::string m_name;
		std::string m_pos;
		size_t m_hit_index;
		std::vector<char> m_feature;
		std::vector<char> m_context;
	};

	static bool LoadBulkExtractor(const std::vector<std::string>& vecPatterns, const SSearchParams& sp);
	static void UnloadBulkExtractor();
	static std::list<CBEResult> GetResults();

	CFunctionBE(INT64 llGlobalPosition, const BYTE* pbInputData, DWORD dwTotalSize, 
		DWORD dwOverlapSize, DWORD dwThreadCount);
	virtual ~CFunctionBE(void);
	
private:

	virtual void Process(ULONG ulThreadIndex);
	INT64 m_llGlobalPosition;
	
	static int BECallbackS(void *user, uint32_t flag, uint64_t arg,
               const char *name, const char *pos,
               const char *feature,size_t feature_len,
               const char *context,size_t context_len);
#ifdef _WIN32_DISABLED
	static LOAD_DLL_INFO m_mMod;
#endif
    static bulk_extractor_open_t        be_open;
    static bulk_extractor_config_t      be_config;
    static bulk_extractor_analyze_dev_t be_analyze_dev;
    static bulk_extractor_analyze_buf_t be_analyze_buf;
    static bulk_extractor_close_t       be_close;
    static FindOptsAddPattern_t         be_FindOptsAddPattern;
	static GetHitPattern_t              be_GetHitPattern;

	static BEFILE *m_bef;
	static std::list<CBEResult> s_listResults;
	static boost::recursive_mutex s_pcritSec;
	static std::map<boost::thread::id, INT64> s_mapThreadIdToOffset;
	static std::vector<std::string> s_vecPatterns;
	static std::map<void*, size_t> s_mapPatternsIndexes;

	static void UpdateThreadIDOffset(boost::thread::id threadID, INT64 llOffset);
	static INT64 GetOffsetByThreadID(boost::thread::id threadID);
	static std::string UpdatePositionToGlobal(const char* szPos, INT64 llGlobalPos);
};

