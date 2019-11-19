
#include <list>
#include <boost/thread.hpp>
#include <memory>
#include "sqlite3.h"

class BEResults {
	struct Offset {
		INT64 pos;
		size_t matchedIndex;
		std::string posFull;
		std::vector<char> data;
		std::vector<char> context;
	};

	boost::thread thread;
	bool fStop;
	boost::condition_variable cond;

	std::list<std::unique_ptr<Offset>> results;
	sqlite3* handle;

	static const char xor_password[5];

	void xor_data(std::vector<char>& data);
	std::vector<char> xor_data(const void* p, uint32_t len);

	void inserter();

	bool db_insert(INT64 pos, std::string const& posFull, size_t matchedIndex, std::vector<char>& data, std::vector<char>& context);
	bool db_sub_insert(std::string const& posFull, size_t matchedIndex, std::vector<char>& data, std::vector<char>& context);
	void prepare_resolving(INT64 const& nOffset);
	void for_each_row_sub_results(std::function<void(std::string const& posFull, size_t matchedIndex, std::vector<char> const& data, std::vector<char> const& context)> f);
	std::string get_result_pos_full(INT64 pos);

public:
	boost::mutex mtx;
	INT64 numberOfRecords;
	INT64 bytesProcessed;

	volatile bool bSearchDone;

	BEResults()
		: bSearchDone(false)
		, bytesProcessed(0)
		, numberOfRecords(0)
		, handle(NULL)
		, fStop(false)
	{
		thread = boost::thread(&BEResults::inserter, this);
	}

	~BEResults() {
		fStop = true;
		thread.join();
		if (handle) {
			sqlite3_close(handle);
			handle = NULL;
			sqlite3_shutdown();
		}
	}

	void begin_transaction();
	void end_transaction();

	bool open(std::string const& fname);
	void for_each_row(std::function<void(std::string const& posFull, size_t matchedIndex, std::vector<char> const& data, std::vector<char> const& context)> f);
	std::list<INT64> match(LONGLONG const& off, LONGLONG const& size);
	void enum_offsets(std::function <bool(INT64, ULONG)> f);
	void set_data(INT64 const& nOffset, const void* blob, size_t blob_size);
	std::vector<char> get_data(INT64 const& nOffset);
	void set_path(INT64 const& nOffset, std::u16string const& path);
	std::u16string get_path(INT64 const& nOffset);
	void insert(INT64 pos, std::string const& posFull, size_t matchedIndex, std::vector<char>& data, std::vector<char>& context);
	void wait_all_processed();
};

