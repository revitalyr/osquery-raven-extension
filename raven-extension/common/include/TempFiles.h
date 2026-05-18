//TempFiles.h

#pragma once

#include <boost/core/noncopyable.hpp>

#include "base_types.h"

struct TempFile : private boost::noncopyable {
    using                   Ptr = std::unique_ptr<TempFile>;
    FilePath                _full_path;
    bool                    _should_delete = true;

                            ~TempFile();

    FilePath const        & path() const;
    FilePath                release();

    static Ptr              create(FilePath const & dir, FilePath const & filename, AnsiString const & extension);

private:
    friend struct           TempDir;
                            TempFile(FilePath const & full_path);
};

struct TempDir : private boost::noncopyable {
    using                   Ptr = std::unique_ptr<TempDir>;
    enum class              Clean   { Do, No };
    enum class              Create  { Do, Permanent, No };
    FilePath                _path;
    bool                    _should_delete = true;

                            ~TempDir();

    static Ptr              create(FilePath const& suffix, Clean clean = Clean::Do, Create create = Create::Do);
    FilePath const        & path() const;
    TempFile::Ptr           get_file(FilePath const & filename, AnsiString const & extension, Create create = Create::Do) const;
    FilePath                release();
};

struct TempStream
    : public fs::ofstream
    , private boost::noncopyable 
{
    using                   Ptr = std::unique_ptr<TempStream>;
    TempFile::Ptr           _temp_file;

    static Ptr              create(TempFile::Ptr temp_file);
private:
                            TempStream(TempFile::Ptr temp_file);
};

