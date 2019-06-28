/**
 *  Copyright (c) 2014-present, Facebook, Inc.
 *  All rights reserved.
 *
 *  This source code is licensed in accordance with the terms specified in
 *  the LICENSE file found in the root directory of this source tree.
 */

// clang-format off
// Keep it on top of all other includes to fix double include WinSock.h header file
// which is windows specific boost build problem
#include <osquery/remote/utility.h>
// clang-format on

#include <boost/algorithm/string.hpp>
#include <boost/thread.hpp>
#include <boost/locale.hpp>

#include <osquery/carver/carver.h>
#include <osquery/database.h>
#include <osquery/distributed.h>
#include <osquery/filesystem/fileops.h>
#include <osquery/flags.h>
#include <osquery/hashing/hashing.h>
#include <osquery/logger.h>
#include <osquery/remote/serializers/json.h>
#include <osquery/system.h>
#include <osquery/utils/base64.h>
#include <osquery/utils/json/json.h>

#include <osquery/utils/system/system.h>
#include <osquery/utils/system/time.h>

namespace fs = boost::filesystem;

#if defined(__linux__) || defined(__APPLE__)
#include <langinfo.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>

#if defined(__linux__)
#include <mntent.h>
#else
#include <sys/param.h>
#include <sys/ucred.h>
#include <sys/mount.h>
#endif

#else

#define _CRT_NONSTDC_NO_WARNINGS
#define CODESET 0
#define nl_langinfo(x) " ## x ## "
#endif

namespace osquery {

DECLARE_string(tls_hostname);

/// Session creation endpoint for forensic file carve
CLI_FLAG(string,
         carver_start_endpoint,
         "",
         "TLS/HTTPS init endpoint for forensic carver");

/// Data aggregation endpoint for forensic file carve
CLI_FLAG(
    string,
    carver_continue_endpoint,
    "",
    "TLS/HTTPS endpoint that receives carved content after session creation");

/// Size of blocks used for POSTing data back to remote endpoints
CLI_FLAG(uint32,
         carver_block_size,
         8192,
         "Size of blocks used for POSTing data back to remote endpoints");

CLI_FLAG(bool,
         disable_carver,
         true,
         "Disable the osquery file carver (default true)");

CLI_FLAG(bool,
         carver_using_libtsk,
         false,
         "Use sleuthkit library libtsk to do a low-level files access (default "
         "false)");

CLI_FLAG(bool,
         carver_disable_function,
         FLAGS_disable_carver,
         "Disable the osquery file carver function (default true)");

CLI_FLAG(bool,
         carver_compression,
         false,
         "Compress archives using zstd prior to upload (default false)");

DECLARE_uint64(read_max);

DECLARE_bool(carver_using_libtsk);

/// Helper function to update values related to a carve
void updateCarveValue(const std::string& guid,
                      const std::string& key,
                      const std::string& value) {
  std::string carve;
  auto s = getDatabaseValue(kCarveDbDomain, kCarverDBPrefix + guid, carve);
  if (!s.ok()) {
    VLOG(1) << "Failed to update status of carve in database " << guid;
    return;
  }

  JSON tree;
  s = tree.fromString(carve);
  if (!s.ok()) {
    VLOG(1) << "Failed to parse carve entries: " << s.what();
    return;
  }

  tree.add(key, value);

  std::string out;
  s = tree.toString(out);
  if (!s.ok()) {
    VLOG(1) << "Failed to serialize carve entries: " << s.what();
  }

  s = setDatabaseValue(kCarveDbDomain, kCarverDBPrefix + guid, out);
  if (!s.ok()) {
    VLOG(1) << "Failed to update status of carve in database " << guid;
  }
}

Carver::Carver(const std::set<std::string>& paths,
               const std::string& guid,
               const std::string& requestId)
    : InternalRunnable("Carver"), tskImgInfo_(NULL), tskFsInfo_(NULL) {
  status_ = Status(0, "Ok");
  for (const auto& p : paths) {
    carvePaths_.insert(fs::path(p));
  }

  // Construct the uri we post our data back to:
  startUri_ = TLSRequestHelper::makeURI(FLAGS_carver_start_endpoint);
  contUri_ = TLSRequestHelper::makeURI(FLAGS_carver_continue_endpoint);

  // Generate a unique identifier for this carve
  carveGuid_ = guid;

  // Stash the work ID to be POSTed with the carve initial request
  requestId_ = requestId;

  // TODO: Adding in a manifest file of all carved files might be nice.
  carveDir_ =
      fs::temp_directory_path() / fs::path(kCarvePathPrefix + carveGuid_);
  auto ret = fs::create_directory(carveDir_);
  if (!ret) {
    status_ = Status(1, "Failed to create carve file store");
    return;
  }

  // Store the path to our archive for later exfiltration
  archivePath_ = carveDir_ / fs::path(kCarveNamePrefix + carveGuid_ + ".tar");
  compressPath_ =
      carveDir_ / fs::path(kCarveNamePrefix + carveGuid_ + ".tar.zst");

  // Update the DB to reflect that the carve is pending.
  updateCarveValue(carveGuid_, "status", "PENDING");
};

Carver::~Carver() {
  fs::remove_all(carveDir_);
  if (tskFsInfo_) {
    tsk_fs_close(tskFsInfo_);
    tskFsInfo_ = NULL;
  }
  if (tskImgInfo_) {
    tsk_img_close(tskImgInfo_);
    tskImgInfo_ = NULL;
  }
}

void Carver::start() {
  // If status_ is not Ok, the creation of our tmp FS failed
  if (!status_.ok()) {
    LOG(WARNING) << "Carver has not been properly constructed";
    return;
  }
  for (const auto& p : carvePaths_) {
    // Ensure the file is a flat file on disk before carving
    PlatformFile pFile(p, PF_OPEN_EXISTING | PF_READ);
    if (isDirectory(p)) {
      VLOG(1) << "Skipping subdirectory: " << p;
      continue;
    }
    if (!FLAGS_carver_using_libtsk) {
      // Ensure the file is a flat file on disk before carving
      PlatformFile pFile(p, PF_OPEN_EXISTING | PF_READ);
      if (!pFile.isValid()) {
        VLOG(1) << "File does not exist on disk: " << p;
        continue;
      }
      Status s = carve(p);
      if (!s.ok()) {
        VLOG(1) << "Failed to carve file " << p << " " << s.getMessage();
      }
    } else {
      Status s = tsk_carve(p);
      if (!s.ok()) {
        VLOG(1) << "Failed to carve file " << p << " " << s.getMessage();
      }
    }
  }

  std::set<fs::path> carvedFiles;
  for (const auto& p : platformGlob((carveDir_ / "*").string())) {
    carvedFiles.insert(fs::path(p));
  }

  auto s = archive(carvedFiles, archivePath_, FLAGS_carver_block_size);
  if (!s.ok()) {
    VLOG(1) << "Failed to create carve archive: " << s.getMessage();
    updateCarveValue(carveGuid_, "status", "ARCHIVE FAILED");
    return;
  }

  fs::path uploadPath;
  if (FLAGS_carver_compression) {
    uploadPath = compressPath_;
    s = compress(archivePath_, compressPath_);
    if (!s.ok()) {
      VLOG(1) << "Failed to compress carve archive: " << s.getMessage();
      updateCarveValue(carveGuid_, "status", "COMPRESS FAILED");
      return;
    }
  } else {
    uploadPath = archivePath_;
  }

  PlatformFile uploadFile(uploadPath, PF_OPEN_EXISTING | PF_READ);
  updateCarveValue(carveGuid_, "size", std::to_string(uploadFile.size()));

  std::string uploadHash =
      (uploadFile.size() > FLAGS_read_max)
          ? "-1"
          : hashFromFile(HashType::HASH_TYPE_SHA256, uploadPath.string());
  if (uploadHash == "-1") {
    VLOG(1)
        << "Archive file size exceeds read max, skipping integrity computation";
  }
  updateCarveValue(carveGuid_, "sha256", uploadHash);

  s = postCarve(uploadPath);
  if (!s.ok()) {
    VLOG(1) << "Failed to post carve: " << s.getMessage();
    updateCarveValue(carveGuid_, "status", "DATA POST FAILED");
    return;
  }
}

Status Carver::carve(const boost::filesystem::path& path) {
  PlatformFile src(path, PF_OPEN_EXISTING | PF_READ);
  if (!src.isValid()) {
    return Status(1, "Can not open file: " + path.string());
  }
  PlatformFile dst(carveDir_ / path.leaf(), PF_CREATE_NEW | PF_WRITE);
  if (!dst.isValid()) {
    return Status(1, "Destination tmp FS is not valid.");
  }

  auto blkCount = ceil(static_cast<double>(src.size()) /
                       static_cast<double>(FLAGS_carver_block_size));

  std::vector<char> inBuff(FLAGS_carver_block_size, 0);
  for (size_t i = 0; i < blkCount; i++) {
    auto bytesRead = src.read(inBuff.data(), FLAGS_carver_block_size);
    if (bytesRead > 0) {
      auto bytesWritten = dst.write(inBuff.data(), bytesRead);
      if (bytesWritten < 0) {
        return Status(1, "Error writing bytes to tmp fs");
      }
    }
  }

  return Status::success();
}

std::locale get_system_locale() {
  static boost::locale::generator g;
  static std::locale loc;
  static boost::once_flag once = BOOST_ONCE_INIT;
  boost::call_once(once, [&]() {
    g.locale_cache_enabled(true);

    if (!boost::iequals(nl_langinfo(CODESET),
                        "US-ASCII")) // ASCII-7 is subset of UTF-8
      loc = g(boost::locale::util::get_system_locale());
  });
  return loc;
}

std::string loc_to_utf8(const std::string& localeStr) {
  std::locale loc = get_system_locale();
  return (std::has_facet<boost::locale::info>(loc)
              ? boost::locale::conv::to_utf<char>(localeStr, loc)
              : localeStr);
}

inline std::string to_tsk_path(const boost::filesystem::path& path) {
  std::string p = path.string();
  std::replace(p.begin(), p.end(), '\\', '/');
  return p;
}

#if defined(__linux__)
std::string find_mntpnt(std::string const& dev) {
  std::string mnt_dir;
  FILE* mountTable = setmntent("/proc/mounts", "r");
  if (mountTable) {
    std::vector<char> getmntent_buf(4096);
    struct mntent ent;
    while (getmntent_r(
        mountTable, &ent, getmntent_buf.data(), getmntent_buf.size())) {
      if (dev == ent.mnt_fsname) {
        mnt_dir = std::string(ent.mnt_dir);
        break;
      }
    }
    endmntent(mountTable);
  }
  return mnt_dir;
}
#elif defined(__APPLE__)
std::string find_mntpnt(std::string const& dev) {
  int mntsize;
  struct statfs* mntbuf = NULL;
  if ((mntsize = getmntinfo(&mntbuf, MNT_NOWAIT)) == 0) {
    return "";
  }
  for (int i = 0; i < mntsize; i++) {
    if (dev == mntbuf[i].f_mntfromname) {
      return std::string(mntbuf[i].f_mntonname);
    }
  }
  return "";
}
#endif

#if defined(__linux__) || defined(__APPLE__)
std::string get_dev_from_file(const boost::filesystem::path& f,
                              std::string* fs_related_path) {
  std::string dev_f;

  struct stat st;
  if (stat(f.string().c_str(), &st) == -1) {
    VLOG(1) << "stat failed with error " << errno;
    return "";
  }

  DIR* dir = opendir("/dev");
  struct dirent* de = NULL;
  struct stat st_dev;
  while ((de = readdir(dir)) != NULL) {
    std::string d_name = de->d_name;
#ifdef __APPLE__
    // look only for device
    if (d_name.length() <= 4 || d_name.compare(0, 4, "disk"))
      continue;
#endif
    std::string d = "/dev/" + d_name;
    if (stat(d.c_str(), &st_dev) != -1 && st_dev.st_rdev == st.st_dev) {
      dev_f = d;
      // VLOG(1) << "Found. file " << f << " (" << st.st_ino << ") "
      //        << " located on device " << d << " (" << st_dev.st_rdev << ")";
      break;
    }
  }
  closedir(dir);

  if (dev_f.empty()) {
    VLOG(1) << "can't find device " << st.st_dev << " (in /dev) for file "
            << f.string();
    return "";
  }

  std::string mnt_pnt = find_mntpnt(dev_f);
  if (!mnt_pnt.length()) {
    VLOG(1) << "find_mntpnt() failed with " << errno;
    return "";
  }

  if (fs_related_path) {
    *fs_related_path = f.string().substr(mnt_pnt.length());
  }

#ifdef __APPLE__
  // open raw device
  dev_f.insert(5, "r");
#endif

  return dev_f;
}
#elif defined(WIN32)
std::string get_dev_from_file(const boost::filesystem::path& f,
                              std::string* fs_related_path) {
  if (fs_related_path) {
    *fs_related_path = f.string().substr(3, f.string().length());
  }
  return std::string(1, f.string()[0]);
}
#endif

Status Carver::tsk_carve(const boost::filesystem::path& path) {
  std::string p = to_tsk_path(path);
  std::string dev = loc_to_utf8(get_dev_from_file(p, &p));
#ifdef WIN32
  if (dev.length() == 1) {
    dev = std::string("\\\\.\\") + dev + ":";
  }
#endif
  if (dev != tskImgPath_) {
    if (tskFsInfo_) {
      tsk_fs_close(tskFsInfo_);
      tskFsInfo_ = NULL;
    }
    if (tskImgInfo_) {
      tsk_img_close(tskImgInfo_);
      tskImgInfo_ = NULL;
    }
    tskImgInfo_ = tsk_img_open_utf8_sing(dev.c_str(), TSK_IMG_TYPE_DETECT, 0);
    if (tskImgInfo_) {
      tskFsInfo_ = tsk_fs_open_img(tskImgInfo_, 0, TSK_FS_TYPE_DETECT);
    }
    if (tskFsInfo_) {
      tskImgPath_ = dev;
    } else if (tskImgInfo_) {
      tsk_img_close(tskImgInfo_);
      tskImgInfo_ = NULL;
    }
  }
  if (tskImgInfo_ && tskFsInfo_) {
    TSK_FS_FILE* f = tsk_fs_file_open(tskFsInfo_, NULL, p.c_str());
    if (!f) {
      return Status(1, "Can not open file: " + path.string());
    }

    PlatformFile dst(carveDir_ / path.leaf(), PF_CREATE_NEW | PF_WRITE);
    if (!dst.isValid()) {
      tsk_fs_file_close(f);
      return Status(1, "Destination tmp FS is not valid.");
    }

    auto blkCount = ceil(static_cast<double>(f->meta->size) /
                         static_cast<double>(FLAGS_carver_block_size));

    TSK_OFF_T offset = 0;
    std::vector<char> inBuff(FLAGS_carver_block_size, 0);
    for (size_t i = 0; i < blkCount; i++) {
      auto bytesRead = tsk_fs_file_read(f,
                                        offset,
                                        (char*)inBuff.data(),
                                        (size_t)FLAGS_carver_block_size,
                                        TSK_FS_FILE_READ_FLAG_NONE);
      if (bytesRead > 0) {
        offset += bytesRead;
        auto bytesWritten = dst.write(inBuff.data(), bytesRead);
        if (bytesWritten < 0) {
          tsk_fs_file_close(f);
          return Status(1, "Error writing bytes to tmp fs");
        }
      }
    }

    tsk_fs_file_close(f);
  }
  return Status(0, "Ok");
}

Status Carver::postCarve(const boost::filesystem::path& path) {
  Request<TLSTransport, JSONSerializer> startRequest(startUri_);
  startRequest.setOption("hostname", FLAGS_tls_hostname);

  // Perform the start request to get the session id
  PlatformFile pFile(path, PF_OPEN_EXISTING | PF_READ);
  auto blkCount =
      static_cast<size_t>(ceil(static_cast<double>(pFile.size()) /
                               static_cast<double>(FLAGS_carver_block_size)));
  JSON startParams;

  startParams.add("block_count", blkCount);
  startParams.add("block_size", size_t(FLAGS_carver_block_size));
  startParams.add("carve_size", pFile.size());
  startParams.add("carve_id", carveGuid_);
  startParams.add("request_id", requestId_);
  startParams.add("node_key", getNodeKey("tls"));

  auto status = startRequest.call(startParams);
  if (!status.ok()) {
    return status;
  }

  // The call succeeded, store the session id for future posts
  JSON startRecv;
  status = startRequest.getResponse(startRecv);
  if (!status.ok()) {
    return status;
  }

  auto it = startRecv.doc().FindMember("session_id");
  if (it == startRecv.doc().MemberEnd()) {
    return Status(1, "No session_id received from remote endpoint");
  }
  if (!it->value.IsString()) {
    return Status(1, "Invalid session_id received from remote endpoint");
  }

  std::string session_id = it->value.GetString();
  if (session_id.empty()) {
    return Status(1, "Empty session_id received from remote endpoint");
  }

  Request<TLSTransport, JSONSerializer> contRequest(contUri_);
  contRequest.setOption("hostname", FLAGS_tls_hostname);
  for (size_t i = 0; i < blkCount; i++) {
    std::vector<char> block(FLAGS_carver_block_size, 0);
    auto r = pFile.read(block.data(), FLAGS_carver_block_size);

    if (r != FLAGS_carver_block_size && r > 0) {
      // resize the buffer to size we read as last block is likely smaller
      block.resize(r);
    }

    JSON params;
    params.add("block_id", i);
    params.add("session_id", session_id);
    params.add("request_id", requestId_);
    params.add("data", base64::encode(std::string(block.begin(), block.end())));

    // TODO: Error sending files.
    status = contRequest.call(params);
    if (!status.ok()) {
      VLOG(1) << "Post of carved block " << i
              << " failed: " << status.getMessage();
      continue;
    }
  }

  updateCarveValue(carveGuid_, "status", "SUCCESS");
  return Status::success();
};

Status carvePaths(const std::set<std::string>& paths) {
  Status s;
  auto guid = generateNewUUID();

  JSON tree;
  tree.add("carve_guid", guid);
  tree.add("time", getUnixTime());
  tree.add("status", "STARTING");
  tree.add("sha256", "");
  tree.add("size", -1);

  if (paths.size() > 1) {
    tree.add("path", boost::algorithm::join(paths, ","));
  } else {
    tree.add("path", *(paths.begin()));
  }

  std::string out;
  s = tree.toString(out);
  if (!s.ok()) {
    VLOG(1) << "Failed to serialize carve paths: " << s.what();
    return s;
  }

  s = setDatabaseValue(kCarveDbDomain, kCarverDBPrefix + guid, out);
  if (!s.ok()) {
    return s;
  } else {
    auto requestId = Distributed::getCurrentRequestId();
    Dispatcher::addService(std::make_shared<Carver>(paths, guid, requestId));
  }
  return s;
}
} // namespace osquery
