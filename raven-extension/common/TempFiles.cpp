//TempFiles.cpp

#define BOOST_NO_ANSI_APIS

#include <algorithm>
#include <iostream>

#include <boost/numeric/conversion/converter.hpp>
#include <boost/thread/once.hpp>

#include <fcntl.h>

#include "TempFiles.h"
#include "RavenUtils.h"

using namespace raven_utils_ns;

TempFile::TempFile(FilePath const & full_path) 
    : _full_path(full_path)
{ }

TempFile::~TempFile() {
    if (_should_delete) {
        boost::system::error_code ec;
        fs::permissions(_full_path, fs::perms::add_perms | fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write, ec);
        fs::remove(_full_path, ec);
    }
}

FilePath const& TempFile::path() const {
    return _full_path;
}

FilePath TempFile::release() {
    _should_delete = false;
    return path();
}

TempFile::Ptr TempFile::create(FilePath const & dir, FilePath const & filename, AnsiString const & extension) {
    FilePath    result = dir / filename;

    result.replace_extension(extension);

    return Ptr(new TempFile(result));
}

TempDir::Ptr TempDir::create(FilePath const& suffix, Clean do_clean, Create do_create) {
    static boost::once_flag     once;
    static fs::path             tmp_path;
    Ptr                         result;
    boost::system::error_code   ec;

    boost::call_once(once, [&]() {
        tmp_path = fs::temp_directory_path(ec);

        if (ec)
            std::cerr << "fs::temp_directory_path: " << to_string(ec) << std::endl;

        if (!fs::exists(tmp_path, ec) || !fs::is_directory(tmp_path, ec))
            std::cerr << tmp_path.string() << ": can't get temporary directory!" << std::endl;
    });

    if (tmp_path.empty()) {
        std::cerr << "temporary directory is not defined!" << std::endl;
    }
    else {
        FilePath    path = tmp_path / normalize_filename(suffix);
        bool        clean = (do_clean == Clean::Do);
        bool        permanent = (do_create == Create::Permanent);
        bool        create = ((do_create == Create::Do) || permanent) && (!fs::exists(path) || clean);

        result.reset(new TempDir());        

        if (clean) {
            fs::remove_all(path, ec);

            if (ec)
                std::cerr << "clean of '" << path.string() << "' failed: " << to_string(ec) << std::endl;
        }

        if (create && !fs::create_directory(path, ec) && ec && (clean || ec.value() != EEXIST)) {
            std::cerr << "create_directory('" << path.string() << "') failed: " << to_string(ec) << std::endl;
        }

        if (permanent)
            result->release();

        result->_path = path;
    }

    return result;
}

TempDir::~TempDir() {
    if (_should_delete) {
        boost::system::error_code   ec;
        fs::remove_all(_path, ec);
    }
}

TempFile::Ptr TempDir::get_file(FilePath const & filename, AnsiString const & extension, Create do_create) const {
    FilePath        result_fn = _path / filename;
    TempFile::Ptr   result;

    result_fn.replace_extension(extension);
    result = TempFile::Ptr(new TempFile(result_fn));

    if (do_create == Create::Permanent) {
        result->release();
        const_cast<TempDir *>(this)->_should_delete = false;
    }

    return result;
}

FilePath const& TempDir::path() const {
    return _path;
}

FilePath TempDir::release() {
    _should_delete = false;
    return path();
}

TempStream::TempStream(TempFile::Ptr temp_file)
    : fs::ofstream(temp_file->path())
    , _temp_file(std::move(temp_file))
{ }

TempStream::Ptr TempStream::create(TempFile::Ptr temp_file) {
    Ptr     result(new TempStream(std::move(temp_file)));

    return result;
}
