#include "stdafx.h"

#include <osquery/sdk/sdk.h>
#include <osquery/filesystem/filesystem.h>
#include <osquery/sql/dynamic_table_row.h>

#include <boost/function.hpp>
#include <boost/thread.hpp>

#include <openssl/md5.h>

#include "quick_hash.h"
#include "guards.h"

using namespace osquery;

TableColumns QuickHash::columns() const {
	return {
		std::make_tuple("path", TEXT_TYPE, ColumnOptions::INDEX | ColumnOptions::REQUIRED),
		std::make_tuple("directory", TEXT_TYPE, ColumnOptions::REQUIRED),
		std::make_tuple("qh", TEXT_TYPE, ColumnOptions::DEFAULT),
	};
}

std::string quick_hash(const std::string& path) {
	MD5_CTX ctx;
	MD5_Init(&ctx);

	boost::system::error_code ec;
	size_t file_size = (size_t) fs::file_size(path, ec);
	if (file_size > QH_DATA_LEN)
		file_size = QH_DATA_LEN;

	std::ifstream f(path, std::ios::in | std::ios::binary);
	if (!f.is_open()) {
		return "";
	}
	std::vector<char> buf(file_size, '\0');
	f.read(buf.data(), file_size);
	if (!f && !f.eof()) {
		return "";
	}
	if (file_size) {
		MD5_Update(&ctx, buf.data(), file_size);
	}

	std::vector<unsigned char> hash;
	hash.assign(MD5_DIGEST_LENGTH, '\0');

	MD5_Final(hash.data(), &ctx);

	// The hash value is only relevant as a hex digest.
	std::stringstream digest;
	for (size_t i = 0; i < hash.size(); i++) {
		digest << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
	}

	return digest.str();
}

void genHashForFile(const std::string& path,
	const std::string& dir,
	QueryContext& context,
	TableRows& results) {
	// Must provide the path, filename, directory separate from boost path->string
	// helpers to match any explicit (query-parsed) predicate constraints.

	auto r = make_table_row();
	r["path"] = path;
	r["directory"] = dir;
	r["qh"] = quick_hash(path);

	results.push_back(std::move(r));
}

void expandFSPathConstraints(QueryContext& context,
	const std::string& path_column_name,
	std::set<std::string>& paths) {
	context.expandConstraints(
		path_column_name,
		LIKE,
		paths,
		([&](const std::string& pattern, std::set<std::string>& out) {
		std::vector<std::string> patterns;
		auto status =
			resolveFilePattern(pattern, patterns, GLOB_ALL | GLOB_NO_CANON);
		if (status.ok()) {
			for (const auto& resolved : patterns) {
				out.insert(resolved);
			}
		}
		return status;
	}));
}

TableRows QuickHash::generate(QueryContext& request) {
	TableRows results;
	boost::system::error_code ec;

	// The query must provide a predicate with constraints including path or
	// directory. We search for the parsed predicate constraints with the equals
	// operator.
	auto paths = request.constraints["path"].getAll(EQUALS);
	expandFSPathConstraints(request, "path", paths);

	// Iterate through the file paths, adding the hash results
	for (const auto& path_string : paths) {
		boost::filesystem::path path = path_string;
		if (!boost::filesystem::is_regular_file(path, ec)) {
			continue;
		}

		genHashForFile(path_string, path.parent_path().string(), request, results);
	}

	// Now loop through constraints using the directory column constraint.
	auto directories = request.constraints["directory"].getAll(EQUALS);
	expandFSPathConstraints(request, "directory", directories);

	// Iterate over the directory paths
	for (const auto& directory_string : directories) {
		boost::filesystem::path directory = directory_string;
		if (!boost::filesystem::is_directory(directory, ec)) {
			continue;
		}

		// Iterate over the directory files and generate a hash for each regular
		// file.
		boost::filesystem::directory_iterator begin(directory), end;
		for (; begin != end; ++begin) {
			if (boost::filesystem::is_regular_file(begin->path(), ec)) {
				genHashForFile(
					begin->path().string(), directory_string, request, results);
			}
		}
	}

	return results;

}