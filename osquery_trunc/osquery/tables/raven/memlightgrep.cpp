/**
 *  Copyright (c) 2014-present, Facebook, Inc.
 *  All rights reserved.
 *
 *  This source code is licensed in accordance with the terms specified in
 *  the LICENSE file found in the root directory of this source tree.
 */

#include <osquery/utils/system/system.h>

#include <osquery/core.h>
#include <osquery/logger.h>
#include <osquery/tables.h>

#include <boost/filesystem.hpp>
#include "raven.h"

namespace osquery {
namespace tables {

QueryData genMemlightgrep(QueryContext& context) {
  Row r;

  r["matched_index"] = sample();

  r["text"] = SQL_TEXT(boost::filesystem::temp_directory_path().string());

  return {r};
}
} // namespace tables
} // namespace osquery
