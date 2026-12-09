#include <iostream>
#include <string>

#include "gflags/gflags.h"
#include "examples/mini_chord/chord.trpc.pb.h"
#include "trpc/client/make_client_context.h"
#include "trpc/client/trpc_client.h"
#include "trpc/common/runtime_manager.h"

DEFINE_string(client_config, "", "Path to a node's YAML config");
DEFINE_int32(entry, 0, "Entry node: 0, 1, or 2");
DEFINE_string(op, "get", "put or get");
DEFINE_string(key, "", "Key");
DEFINE_string(value, "", "Value for put");

int Run() {
  using Proxy = trpc::mini::chord::ChordServiceProxy;
  auto proxy = trpc::GetTrpcClient()->GetProxy<Proxy>("peer" + std::to_string(FLAGS_entry));
  auto ctx = trpc::MakeClientContext(proxy);
  ctx->SetTimeout(5000);
  if (FLAGS_op == "put") {
    trpc::mini::chord::PutRequest request;
    trpc::mini::chord::PutReply reply;
    request.set_key(FLAGS_key);
    request.set_value(FLAGS_value);
    auto status = proxy->Put(ctx, request, &reply);
    if (!status.OK()) {
      std::cerr << status.ErrorMessage() << std::endl;
      return 1;
    }
    std::cout << "put key=" << FLAGS_key << " ok=" << reply.ok() << " owner=" << reply.owner()
              << " path=";
    for (auto node : reply.path()) std::cout << node << ',';
    std::cout << " error=" << reply.error() << std::endl;
    return reply.ok() ? 0 : 1;
  }
  trpc::mini::chord::GetRequest request;
  trpc::mini::chord::GetReply reply;
  request.set_key(FLAGS_key);
  auto status = proxy->Get(ctx, request, &reply);
  if (!status.OK()) {
    std::cerr << status.ErrorMessage() << std::endl;
    return 1;
  }
  std::cout << "get key=" << FLAGS_key << " ok=" << reply.ok() << " found=" << reply.found()
            << " value=" << reply.value() << " owner=" << reply.owner() << " path=";
  for (auto node : reply.path()) std::cout << node << ',';
  std::cout << " error=" << reply.error() << std::endl;
  return reply.ok() && reply.found() ? 0 : 1;
}

int main(int argc, char** argv) {
  google::ParseCommandLineFlags(&argc, &argv, true);
  if (FLAGS_client_config.empty() || FLAGS_entry < 0 || FLAGS_entry > 2 ||
      (FLAGS_op != "put" && FLAGS_op != "get") || FLAGS_key.empty()) {
    std::cerr << "Use --client_config=... --entry=0..2 --op=put|get --key=... [--value=...]" << std::endl;
    return 2;
  }
  if (trpc::TrpcConfig::GetInstance()->Init(FLAGS_client_config) != 0) {
    std::cerr << "Cannot load client config" << std::endl;
    return 2;
  }
  return trpc::RunInTrpcRuntime([] { return Run(); });
}

