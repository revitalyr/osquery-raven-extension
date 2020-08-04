# raven-extension

This is extension to osquery service, that will add new tables:


| Table | Description |
| ----- | ----------- |
|lightgrep_mem|Dump physical memory (Linux implementation using [`avml`](https://github.com/microsoft/avml), Windows [`winpmem`](https://github.com/Velocidex/c-aff4/releases)) and lightgrep it for selected keyword(s) or file of keywords|
|lightgrep_virtual_mem|Same as `lightgrep_mem` but for process(es) virtual memory|
|lightgrep_host|Search for keywords using bulk-extractor in files or hard disk devices. Offsets resolved (if exists) to files|
|quick_hash|Calculate quick hash (MD5 of first 128-bytes) of files, directories|
|windows_events_history|same as [`windows_events`](https://osquery.io/schema/4.4.0/#windows_events) but non-evented. Same functionality is coming [here](https://github.com/osquery/osquery/pull/6563)|
|amcache tables|amcache_application, amcache_application_file, amcache_application_shortcut, amcache_device_container, amcache_device_pnp, amcache_driver_binary, amcache_driver_package|

# Source code structure

| Folder | Description |
| ------ | ------ |
|bin-utils|binary utils for scripts under Windows|
|osquery|build scripts to download and build osquery executable and libs required to build extension|
|osquery/docker|docker scripts to build (and run tests) under Linux|
|osquery/patches|different patches to enhance osquery build process and functionality|
|raven-extension/cmake | general cmake files required to generate Visual Studio project files (Windows only)|
|raven-extension/third-party|download and build third-party libraries, like `bulk-extractor`, `gtest`, `icu`, `lightgrep`|
|raven-extension/common|common source files used everywhere|
|raven-extension/lightgrep-wrapper|C++ wrapper around lightgrep C-api|
|raven-extension/memkeeper|utility for keeping in-memory data, used for tests only|
|raven-extension/mlgrep|standalone utility with same functionality as `lightgrep_mem` table|

[Sample of usage, table details.](https://confluence.strozfriedberg.com/display/RAVEN/osquery+lightgrep_mem_extension+sample+usage)
