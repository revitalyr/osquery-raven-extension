#include <boost/algorithm/string.hpp>

#include "FunctionBE.h"
#include "Utils.h"

#if INTPTR_MAX == INT32_MAX
    #define ENVIRONMENT_32_BIT
#elif INTPTR_MAX == INT64_MAX
    #define ENVIRONMENT_64_BIT
#else
    #error "Environment not 32 or 64-bit."
#endif

#ifdef _WIN32_DISABLED
LOAD_DLL_INFO CFunctionBE::m_mMod;
#endif
bulk_extractor_open_t        CFunctionBE::be_open = NULL;
bulk_extractor_config_t      CFunctionBE::be_config = NULL;
bulk_extractor_analyze_dev_t CFunctionBE::be_analyze_dev = NULL;
bulk_extractor_analyze_buf_t CFunctionBE::be_analyze_buf = NULL;
bulk_extractor_close_t       CFunctionBE::be_close = NULL;
FindOptsAddPattern_t         CFunctionBE::be_FindOptsAddPattern = NULL;
GetHitPattern_t              CFunctionBE::be_GetHitPattern = NULL;
BEFILE* CFunctionBE::m_bef = NULL;
std::list<CFunctionBE::CBEResult> CFunctionBE::s_listResults;
boost::recursive_mutex CFunctionBE::s_pcritSec;
std::map<boost::thread::id, INT64> CFunctionBE::s_mapThreadIdToOffset;
std::vector<std::string> CFunctionBE::s_vecPatterns;
std::map<void*, size_t> CFunctionBE::s_mapPatternsIndexes;

CFunctionBE::CFunctionBE(INT64 llGlobalPos, const BYTE* pbInputData, DWORD dwTotalSize, DWORD dwOverlapSize, DWORD dwThreadCount) :
		CFunctionBlock(pbInputData, dwTotalSize, dwOverlapSize, dwThreadCount)
{
	m_llGlobalPosition = llGlobalPos;
}

CFunctionBE::~CFunctionBE(void)
{
}

bool CFunctionBE::LoadBulkExtractor(const std::vector<std::string>& vecPatterns, const SSearchParams& sp)
{
#ifdef _WIN32_DISABLED
	if (!m_mMod.size) {
		extern bool res_to_file(AnsiString const& res_name, std::function<bool(void* buf, size_t size)> store_func);

		bool fRes = res_to_file("libbulkextractor64", [](void* buf, size_t size) -> bool {
			auto res = LoadDLLFromMemory(buf, size, 0, &m_mMod);
			return (res == ELoadDLLResult_OK);

		});
		if (!fRes) {
			return false;
		}

		be_open        = (bulk_extractor_open_t)myGetProcAddress_LoadDLLInfo(&m_mMod, BULK_EXTRACTOR_OPEN);
		be_config      = (bulk_extractor_config_t)myGetProcAddress_LoadDLLInfo(&m_mMod, BULK_EXTRACTOR_CONFIG);
		be_analyze_dev = (bulk_extractor_analyze_dev_t)myGetProcAddress_LoadDLLInfo(&m_mMod, BULK_EXTRACTOR_ANALYZE_DEV);
		be_analyze_buf = (bulk_extractor_analyze_buf_t)myGetProcAddress_LoadDLLInfo(&m_mMod, BULK_EXTRACTOR_ANALYZE_BUF);
		be_close       = (bulk_extractor_close_t)myGetProcAddress_LoadDLLInfo(&m_mMod, BULK_EXTRACTOR_CLOSE);
		be_FindOptsAddPattern = (FindOptsAddPattern_t)myGetProcAddress_LoadDLLInfo(&m_mMod, "FindOptsAddPattern");
		be_GetHitPattern = (GetHitPattern_t)myGetProcAddress_LoadDLLInfo(&m_mMod, "GetHitPattern");

		if(	!be_open || !be_config || !be_analyze_dev ||
			!be_analyze_buf || !be_close || !be_FindOptsAddPattern ||
			!be_GetHitPattern)
		{
			UnloadDLL(&m_mMod);
			return false;
		}
	}
#else
	be_open = &bulk_extractor_open;
	be_config = &bulk_extractor_config;
	be_analyze_dev = &bulk_extractor_analyze_dev;
	be_analyze_buf = &bulk_extractor_analyze_buf;
	be_close = &bulk_extractor_close;
	be_FindOptsAddPattern = &FindOptsAddPattern;
	be_GetHitPattern = &GetHitPattern;
#endif

	if (m_bef) {
		return true;
	}

	for(size_t i = 0; i < vecPatterns.size(); ++i) {
		be_FindOptsAddPattern(vecPatterns[i].c_str());
	}
	s_vecPatterns = vecPatterns;

	m_bef = (*be_open)(NULL, CFunctionBE::BECallbackS);

	/* Now configure the scanners */
	(*be_config)(m_bef,BEAPI_DISABLE_ALL,     "bulk",0); // turn off all scanners

	if (sp.iSearchModulesBitmask & SM_ZIP)
		(*be_config)(m_bef,BEAPI_SCANNER_ENABLE,  "zip",0);
	if (sp.iSearchModulesBitmask & SM_GZIP)
		(*be_config)(m_bef,BEAPI_SCANNER_ENABLE,  "gzip",0);
	if (sp.iSearchModulesBitmask & SM_RAR)
		(*be_config)(m_bef,BEAPI_SCANNER_ENABLE,  "rar",0);
	if (sp.iSearchModulesBitmask & SM_PDF)
		(*be_config)(m_bef, BEAPI_SCANNER_ENABLE, "pdf", 0);
	if (sp.iSearchModulesBitmask & SM_NTFSRESID)
		(*be_config)(m_bef, BEAPI_SCANNER_ENABLE, "NTFSRESID", 0);

	//(*be_config)(m_bef,BEAPI_SCANNER_ENABLE,  "find",0);
	(*be_config)(m_bef,BEAPI_SCANNER_ENABLE,  "lightgrep",0);

	(*be_config)(m_bef,BEAPI_PROCESS_COMMANDS,"",0);          // process the enable/disable commands

	/* Let's get a list of all the feature files in use and tell them that they are all using memory histograms */
	(*be_config)(m_bef,BEAPI_FEATURE_LIST,   "", 0);  

	(*be_config)(m_bef, BEAPI_FEATURE_SET_CONTEXT_WINDOW_BEFORE, "lightgrep", sp.iSizeContextBefore);
	(*be_config)(m_bef, BEAPI_FEATURE_SET_CONTEXT_WINDOW_AFTER, "lightgrep", sp.iSizeContextAfter);


	//(*be_config)(m_bef,BEAPI_MEMHIST_ENABLE, "", 0);   // enable in-memory histograms

	/* Now enable memory histograms for each */
	/*for(std::vector<std::string>::const_iterator it=feature_files.begin();
	it!=feature_files.end();++it){
		const char *name = (*it).c_str();
		(*be_config)(m_bef,BEAPI_FEATURE_DISABLE,  name, 0);   // don't give me features
		(*be_config)(m_bef,BEAPI_MEMHIST_LIMIT,    name, 10);   // don't give me features
	}*/

	return true;
}

void CFunctionBE::UnloadBulkExtractor()
{
	if(be_close)
	{
		(*be_close)(m_bef);
		m_bef = NULL;
	}

#ifdef _WIN32_DISABLED
	if(m_mMod.size)
	{
		// DO NOT UNLOAD LIBRARY
		// or access violation
		//UnloadDLL(&m_mMod);
		//m_mMod = NULL;
		//ZeroMemory(&m_mMod, sizeof(m_mMod));
	}

// 	be_open = NULL;
// 	be_config = NULL;
// 	be_analyze_dev = NULL;
// 	be_analyze_buf = NULL;
// 	be_close = NULL;
// 	be_FindOptsAddPattern = NULL;
// 	be_GetHitPattern = NULL;
#endif

	s_listResults.clear();
	s_mapThreadIdToOffset.clear();
	s_mapPatternsIndexes.clear();
	s_vecPatterns.clear();
	s_mapPatternsIndexes.clear();
}

void CFunctionBE::Process(ULONG ulThreadIndex)
{
	bool fTotalDataLessOverlap = (m_dwTotalDataSize <= m_dwOverlapSize);
	DWORD dwDataToProcess = fTotalDataLessOverlap ? m_dwTotalDataSize : (m_dwTotalDataSize - m_dwOverlapSize);
	DWORD dwOffsetStep = dwDataToProcess / m_ulThreadCount;
	if (dwDataToProcess % m_ulThreadCount)
		return ;
	if(ulThreadIndex >= m_ulThreadCount)
		return ;

	DWORD dwOffset = dwOffsetStep * ulThreadIndex;
	BYTE* pbDataWithOffset = (BYTE*)m_pbInputData + dwOffset;
	UpdateThreadIDOffset(boost::this_thread::get_id(), m_llGlobalPosition + dwOffset);
	
    (*be_analyze_buf)(m_bef, pbDataWithOffset, dwOffsetStep + (fTotalDataLessOverlap ? 0 : m_dwOverlapSize), dwOffsetStep + (fTotalDataLessOverlap ? 0 : m_dwOverlapSize), "");  // analyze the buffer
}

int CFunctionBE::BECallbackS(void *user, uint32_t flag, uint64_t arg,
            const char *name, const char *pos,
            const char *feature,size_t feature_len,
            const char *context,size_t context_len)
{
	boost::lock_guard<boost::recursive_mutex> lock(s_pcritSec);
	switch(flag)
	{
    case BULK_EXTRACTOR_API_CODE_FEATURE:
		{
			if(boost::iequals<std::string, std::string>(name, "lightgrep"))
			{
                //convert the position from the buffer offset to total file offset
                INT64 llGlobalPos = GetOffsetByThreadID(boost::this_thread::get_id());
                std::string strGlobalPos = UpdatePositionToGlobal(pos, llGlobalPos);

				size_t indx = -1;
				const char *hitPattern = be_GetHitPattern();
				auto it = s_mapPatternsIndexes.find((void*) hitPattern);
				if (it == s_mapPatternsIndexes.end()) {
					auto it = std::find(s_vecPatterns.begin(), s_vecPatterns.end(), hitPattern);
					if (it != s_vecPatterns.end()) {
						indx = it - s_vecPatterns.begin();
					}
					s_mapPatternsIndexes[(void*) hitPattern] = indx;
				} else {
					indx = it->second;
				}

				//save results
				CBEResult res(arg, name, strGlobalPos.c_str(), indx, feature, feature_len, context, context_len);
				s_listResults.push_back(res);
			}
			else if(boost::iequals(name, "find"))
			{
                //convert the position from the buffer offset to total file offset
                INT64 llGlobalPos = GetOffsetByThreadID(boost::this_thread::get_id());
                std::string strGlobalPos = UpdatePositionToGlobal(pos, llGlobalPos);

				//save results
				CBEResult res(arg, name, strGlobalPos.c_str(), -1, feature, feature_len, context, context_len);
				s_listResults.push_back(res);
			}
		}
        return 0;
        
    case BULK_EXTRACTOR_API_CODE_HISTOGRAM:
        if(feature_len == 0 && arg == 0)
		{
        } 
		else 
		{
        }
        return 0;

    case BULK_EXTRACTOR_API_CODE_FEATURELIST:
        //feature_files.push_back(name);
        return 0;

    default:
        return 0;
    } 
}

std::list<CFunctionBE::CBEResult> CFunctionBE::GetResults()
{
	boost::lock_guard<boost::recursive_mutex> lock(s_pcritSec);
	std::list<CFunctionBE::CBEResult> temp;
	s_listResults.swap(temp);
	return temp;
}

void CFunctionBE::UpdateThreadIDOffset(boost::thread::id threadID, INT64 llOffset)
{
	boost::lock_guard<boost::recursive_mutex> lock(s_pcritSec);
	s_mapThreadIdToOffset[threadID] = llOffset;
}

INT64 CFunctionBE::GetOffsetByThreadID(boost::thread::id threadID)
{
	boost::lock_guard<boost::recursive_mutex> lock(s_pcritSec);
	return s_mapThreadIdToOffset[threadID];
}

std::string CFunctionBE::UpdatePositionToGlobal(const char* szPos, INT64 llGlobalPos)
{
	//here we receive the position plus the scanner name
	//it can be "123456" or "123456-ZIP"
	//we need to add llGlobalPos to the number keeping the scanner name
	//find all numbers until '-'
	std::string strNum = szPos;
	std::string strScanner;
	size_t offsetDash = strNum.find_first_not_of("0123456789");
	if(std::string::npos != offsetDash)
	{
		strScanner = strNum.substr(offsetDash);
		strNum.erase(offsetDash, std::string::npos);
	}

	INT64 llPos = 0;
    try {
        llPos = std::stoll(strNum.c_str());
    }
    catch(std::exception &) {
        assert(0);
    }
	llPos += llGlobalPos;
	std::string strOut = std::to_string(llPos);
	strOut += strScanner;
	return strOut;
}

