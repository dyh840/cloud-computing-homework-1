load("//trpc:trpc.bzl", "trpc_proto_library")

package(default_visibility = ["//visibility:public"])

trpc_proto_library(
    name = "chord_proto",
    srcs = ["chord.proto"],
    use_trpc_plugin = True,
)

cc_binary(
    name = "chord_server",
    srcs = ["chord_server.cc"],
    deps = [
        ":chord_proto",
        "@trpc_cpp//trpc/client:make_client_context",
        "@trpc_cpp//trpc/client:trpc_client",
        "@trpc_cpp//trpc/common:trpc_app",
    ],
)

cc_binary(
    name = "chord_client",
    srcs = ["chord_client.cc"],
    deps = [
        ":chord_proto",
        "@com_github_gflags_gflags//:gflags",
        "@trpc_cpp//trpc/client:make_client_context",
        "@trpc_cpp//trpc/client:trpc_client",
        "@trpc_cpp//trpc/common:runtime_manager",
    ],
)

