
prebuilt_cxx_library(
    name = "chrono",
    static_lib = "lib/lin/x64/libboost_chrono.a"
)

prebuilt_cxx_library(
    name = "context",
    static_lib = "lib/lin/x64/libboost_context.a"
)

prebuilt_cxx_library(
    name = "coroutine",
    static_lib = "lib/lin/x64/libboost_coroutine.a"
)

prebuilt_cxx_library(
    name = "filesystem",
    static_lib = "lib/lin/x64/libboost_filesystem.a"
)

prebuilt_cxx_library(
    name = "locale",
    static_lib = "lib/lin/x64/libboost_locale.a"
)

prebuilt_cxx_library(
    name = "regex",
    static_lib = "lib/lin/x64/libboost_regex.a"
)

prebuilt_cxx_library(
    name = "system",
    static_lib = "lib/lin/x64/libboost_system.a"
)

prebuilt_cxx_library(
    name = "thread",
    static_lib = "lib/lin/x64/libboost_thread.a"
)

prebuilt_cxx_library(
    name = "boost_headers",
    header_namespace = "",
    header_only = True,
    exported_headers = [ "boost" ],

    visibility = [
        "PUBLIC",
    ],
)

cxx_library(
    name = "boost",

    exported_deps = [
        ":boost_headers",
        ":chrono",
        ":context",
        ":coroutine",
        ":filesystem",
        ":locale",
        ":regex",
        ":system",
        ":thread",
    ],

    visibility = [
        "PUBLIC",
    ],
)

