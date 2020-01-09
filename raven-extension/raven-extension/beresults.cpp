#include "stdafx.h"
#include <vector>

#include "base_types.h"
#include "beresults.h"
#include "guards.h"

const char BEResults::xor_password[] = { 'r', 'a', 'v', 'e', 'n' };

void BEResults::xor_data(std::vector<char>& data) {

	for (size_t i = 0; i < data.size(); ++i) {
		data[i] ^= (xor_password[i % std::extent<decltype(xor_password)>::value]);
	}
}

std::vector<char> BEResults::xor_data(const void* p, uint32_t len) {
	size_t i = 0;
	std::vector<char> buf(len);
	while (i < len) {
		buf[i] = *(const char*)p ^ (xor_password[i % std::extent<decltype(xor_password)>::value]);
		p = (const char*)p + 1;
		i++;
	}
	return buf;
}

void BEResults::begin_transaction() {
	char query[] = "BEGIN TRANSACTION";
	int ret = sqlite3_exec(handle, query, 0, 0, NULL);
	if (ret) {
		//log_error("sqlite3_exec(%s) failed: %s", query, sqlite3_errstr(ret));
	}
}

void BEResults::end_transaction() {
	char query[] = "END TRANSACTION";
	int ret = sqlite3_exec(handle, query, 0, 0, NULL);
	if (ret) {
		//log_error("sqlite3_exec(%s) failed: %s", query, sqlite3_errstr(ret));
	}
}

bool BEResults::open(std::string const& fname) {
	char *errmsg = NULL;
	int ret = sqlite3_open(fname.c_str(), &handle);
	if (ret) {
		//log_error("sqlite3_open() failed with err %d", ret);
		return false;
	}
	char create_table[] =
		"CREATE TABLE Results (offset BIGINT PRIMARY KEY, posFull TEXT, matchedIndex INT, data BLOB, context BLOB);"
		"CREATE TABLE Resolving (offset BIGINT PRIMARY KEY, path BLOB, data BLOB);"
		"CREATE TABLE SubResults (pos TEXT, matchedIndex INT, data BLOB, context BLOB);"
		"PRAGMA synchronous = OFF;"
		"PRAGMA journal_mode = MEMORY;";
	ret = sqlite3_exec(handle, create_table, 0, 0, &errmsg);
	if (ret) {
		//log_error("sqlite3_exec(%s) failed: %s", create_table, errmsg);
		sqlite3_free(errmsg);
		sqlite3_close(handle);
		return false;
	}
	return true;
}

bool BEResults::db_sub_insert(std::string const& posFull, size_t matchedIndex, std::vector<char>& data, std::vector<char>& context) {
	int ret;
	std::string query("INSERT INTO SubResults (pos, matchedIndex, data, context) VALUES( '" + posFull + "', " + std::to_string(matchedIndex) + ", ?, ?);");

	sqlite3_stmt *stmt;
	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return false;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	sqlite3_bind_blob(stmt, 1, data.data(), (int)data.size(), SQLITE_TRANSIENT);
	sqlite3_bind_blob(stmt, 2, context.data(), (int)context.size(), SQLITE_TRANSIENT);

	ret = sqlite3_step(stmt);
	if (ret != SQLITE_DONE) {
		//log_error("sqlite3_step(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return false;
	}
	return true;
}

// return posFull
std::string BEResults::get_result_pos_full(INT64 pos)
{
	std::string posFull;
	int ret;
	std::string query("SELECT posFull FROM Results WHERE offset=" + std::to_string(pos) + ";");

	sqlite3_stmt *stmt;
	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return posFull;
	}

	destroy_guard query_cleanup([&stmt]() {
		sqlite3_finalize(stmt);
	});
	if (sqlite3_step(stmt) == SQLITE_ROW) {
		posFull = ((const char*)sqlite3_column_text(stmt, 0));
	}
	return posFull;
}

bool BEResults::db_insert(INT64 pos, std::string const& posFull, size_t matchedIndex, std::vector<char>& data, std::vector<char>& context) {
	int ret;
	std::string query("INSERT OR FAIL INTO Results (offset, posFull, matchedIndex, data, context) VALUES(" +
		std::to_string(pos) + ", '" +  posFull + "', " + std::to_string(matchedIndex) + ", ?, ?);");

	sqlite3_stmt *stmt;
	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return false;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	xor_data(data);
	sqlite3_bind_blob(stmt, 1, data.data(), (int)data.size(), SQLITE_TRANSIENT);

	xor_data(context);
	sqlite3_bind_blob(stmt, 2, context.data(), (int)context.size(), SQLITE_TRANSIENT);

	ret = sqlite3_step(stmt);
	if (ret != SQLITE_DONE) {

		if (ret == SQLITE_CONSTRAINT) {

			// offset already exist in db
			std::string posFullExist = get_result_pos_full(pos);
			if (posFullExist.compare(posFull)) {
				return db_sub_insert(posFull, matchedIndex, data, context);
			}
			return false;
		}

		//log_error("sqlite3_step(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return false;
	}
	return true;
}

void BEResults::for_each_row_sub_results(std::function<void(std::string const& posFull, size_t matchedIndex, std::vector<char> const& data, std::vector<char> const& context)> f)
{
	bool res = false;
	int ret;
	sqlite3_stmt *stmt;
	std::string query("SELECT pos, matchedIndex, data, context FROM SubResults;");

	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	while (sqlite3_step(stmt) == SQLITE_ROW) {
		std::string posFull((const char*)sqlite3_column_text(stmt, 0));

		size_t matchedIndex((size_t) sqlite3_column_int(stmt, 1));

		std::vector<char> data;
		std::vector<char> context;

		const char *p = (const char*)sqlite3_column_blob(stmt, 2);
		int plen = sqlite3_column_bytes(stmt, 2);
		if (p && plen) {
			data = std::move(xor_data(p, plen));
		}

		p = (const char*)sqlite3_column_blob(stmt, 3);
		plen = sqlite3_column_bytes(stmt, 3);
		if (p && plen) {
			context = std::move(xor_data(p, plen));
		}

		f(posFull, matchedIndex, data, context);
	}
}

void BEResults::for_each_row(std::function<void(std::string const& posFull, size_t matchedIndex, std::vector<char> const& data, std::vector<char> const& context)> f) {
	bool res = false;
	int ret;
	sqlite3_stmt *stmt;
	std::string query("SELECT posFull, matchedIndex, data, context FROM Results;");

	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}

	while (sqlite3_step(stmt) == SQLITE_ROW) {
		std::string posFull((const char*)sqlite3_column_text(stmt, 0));
		size_t matchedIndex(sqlite3_column_int(stmt, 1));

		std::vector<char> data;
		std::vector<char> context;

		const char *p = (const char*)sqlite3_column_blob(stmt, 2);
		int plen = sqlite3_column_bytes(stmt, 2);
		if (p && plen) {
			data = std::move(xor_data(p, plen));
		}

		p = (const char*)sqlite3_column_blob(stmt, 3);
		plen = sqlite3_column_bytes(stmt, 3);
		if (p && plen) {
			context = std::move(xor_data(p, plen));
		}

		f(posFull, matchedIndex, data, context);
	}
	sqlite3_finalize(stmt);

	for_each_row_sub_results(f);
}

void BEResults::prepare_resolving(INT64 const& nOffset) {
	int ret;
	char *errmsg = NULL;
	std::string query("INSERT OR REPLACE INTO Resolving (offset) VALUES(" + std::to_string(nOffset) + ");");

	ret = sqlite3_exec(handle, query.c_str(), NULL, NULL, &errmsg);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), errmsg);
		sqlite3_free(errmsg);
		return;
	}
}

std::list<INT64> BEResults::match(LONGLONG const& off, LONGLONG const& size) {
	std::list<INT64> offsets;
	int ret;
	sqlite3_stmt *stmt;
	std::string query("SELECT offset FROM Results WHERE offset >= " + std::to_string(off) + " AND offset < " + std::to_string(off + size) + ";");

	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return offsets;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	while (sqlite3_step(stmt) == SQLITE_ROW) {

		INT64 nOffset = sqlite3_column_int64(stmt, 0);
		offsets.push_back(nOffset);
	}

	for (auto i : offsets) {
		prepare_resolving(i);
	}

	return offsets;
}

void BEResults::enum_offsets(std::function <bool(INT64, ULONG)> f) {
	int ret;
	sqlite3_stmt *stmt;
	std::string query;
	ULONG records = 0;

	// rows in Results
	query = "SELECT COUNT(*) FROM Results;";
	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}
	if (sqlite3_step(stmt) == SQLITE_ROW) {
		records = sqlite3_column_int(stmt, 0);
	}
	sqlite3_finalize(stmt);

	query = "SELECT offset FROM Results;";
	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	while (sqlite3_step(stmt) == SQLITE_ROW) {

		INT64 nOffset = sqlite3_column_int64(stmt, 0);
		if (!f(nOffset, records))
		{
			break;
		}
	}
}

void BEResults::set_data(INT64 const& nOffset, const void* blob, size_t blob_size) {
	int ret;
	std::string query("UPDATE OR REPLACE Resolving SET data = ? where offset = " + std::to_string(nOffset) + ";");

	sqlite3_stmt *stmt;
	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	sqlite3_bind_blob(stmt, 1, blob, (int)blob_size, SQLITE_TRANSIENT);

	ret = sqlite3_step(stmt);
	if (ret != SQLITE_DONE) {
		//log_error("sqlite3_step(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}
}

std::vector<char> BEResults::get_data(INT64 const& nOffset) {
	std::vector<char> data;
	int ret;
	sqlite3_stmt *stmt;
	std::string query("SELECT data FROM Resolving WHERE offset = " + std::to_string(nOffset) + ";");

	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return data;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	if (sqlite3_step(stmt) == SQLITE_ROW) {

		const char *p = (const char*)sqlite3_column_blob(stmt, 0);
		int plen = sqlite3_column_bytes(stmt, 0);

		if (p && plen) {
			data.assign(p, p + plen);
		}
	}
	return data;
}

void BEResults::set_path(INT64 const& nOffset, std::u16string const& path) {
	int ret;
	std::string query("UPDATE OR REPLACE Resolving SET path = ? where offset = " + std::to_string(nOffset) + ";");

	sqlite3_stmt *stmt;
	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	sqlite3_bind_blob(stmt, 1, path.data(), (int)(path.length() + 1) * sizeof(char16_t), SQLITE_TRANSIENT);

	ret = sqlite3_step(stmt);
	if (ret != SQLITE_DONE) {
		//log_error("sqlite3_step(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return;
	}
}

std::u16string BEResults::get_path(INT64 const& nOffset) {
	std::u16string path;
	int ret;
	sqlite3_stmt *stmt;
	std::string query("SELECT path FROM Resolving WHERE offset = " + std::to_string(nOffset) + ";");

	ret = sqlite3_prepare_v2(handle, query.c_str(), -1, &stmt, NULL);
	if (ret) {
		//log_error("sqlite3_prepare_v2(%s) failed: %s", query.c_str(), sqlite3_errstr(ret));
		return path;
	}

	destroy_guard query_cleanup([&stmt](){
		sqlite3_finalize(stmt);
	});

	if (sqlite3_step(stmt) == SQLITE_ROW) {

		const char16_t *p = (const char16_t*)sqlite3_column_blob(stmt, 0);
		int plen = sqlite3_column_bytes(stmt, 0);

		if (p && plen) {
			path = p;
			assert(path.length() + 1 == plen / sizeof(char16_t));
		}
	}
	return path;
}

// should be called under (BEResults::mtx) lock
void BEResults::insert(INT64 pos, std::string const& posFull, size_t matchedIndex, std::vector<char>& data, std::vector<char>& context) {
	std::unique_ptr<Offset> offset(new Offset);
	offset->pos = pos;
	offset->posFull = posFull;
	offset->matchedIndex = matchedIndex;
	offset->data = data;
	offset->context = context;
	
	results.push_back(std::move(offset));
	cond.notify_one();
}

void BEResults::inserter() {
	bool fInserted = false;
	while (!fStop) {
		boost::unique_lock<boost::mutex> lock(mtx);
		if (fInserted) {
			++numberOfRecords;
		}
		while (results.size() == 0) {
			if (fStop) {
				return;
			}
			cond.wait_for(lock, boost::chrono::seconds(1));
		}
		std::unique_ptr<Offset> offset = std::move(results.front());
		results.pop_front();
		lock.unlock();

		fInserted = db_insert(offset->pos, offset->posFull, offset->matchedIndex, offset->data, offset->context);
	}
}

void BEResults::wait_all_processed() {
	while (results.size()) {
		boost::this_thread::sleep_for(boost::chrono::milliseconds(100));
	}
}
