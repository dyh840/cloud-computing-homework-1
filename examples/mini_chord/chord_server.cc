#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "examples/mini_chord/chord.trpc.pb.h"
#include "trpc/client/make_client_context.h"
#include "trpc/client/trpc_client.h"
#include "trpc/common/trpc_app.h"

namespace {

using Proxy = trpc::mini::chord::ChordServiceProxy;

uint16_t Hash(const std::string& text) {
  uint32_t x = 2166136261u;
  for (unsigned char c : text) x = (x ^ c) * 16777619u;
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return static_cast<uint16_t>(x);
}

// Clockwise interval (start, end], including wraparound.
bool InInterval(uint16_t value, uint16_t start, uint16_t end) {
  if (start < end) return start < value && value <= end;
  if (start > end) return value > start || value <= end;
  return true;
}

uint16_t Distance(uint16_t from, uint16_t to) {
  return static_cast<uint16_t>(to - from);
}

class ChordService : public trpc::mini::chord::Chord {
 public:
  explicit ChordService(int self) : self_(self) {
    for (int i = 0; i < 3; ++i) {
      ids_[i] = Hash("node-" + std::to_string(i));
      peers_[i] = trpc::GetTrpcClient()->GetProxy<Proxy>("peer" + std::to_string(i));
    }
    order_ = {0, 1, 2};
    std::sort(order_.begin(), order_.end(), [this](int a, int b) { return ids_[a] < ids_[b]; });
    auto it = std::find(order_.begin(), order_.end(), self_);
    pred_ = order_[(it - order_.begin() + 2) % 3];
    successor_ = order_[(it - order_.begin() + 1) % 3];
    for (int i = 0; i < 16; ++i) {
      uint16_t start = static_cast<uint16_t>(ids_[self_] + (1u << i));
      finger_[i] = Successor(start);
    }
    std::cout << "node=" << self_ << " id=" << ids_[self_] << " predecessor=" << pred_
              << " successor=" << successor_ << " finger=";
    for (int peer : finger_) std::cout << peer << ',';
    std::cout << std::endl;
  }

  trpc::Status Put(trpc::ServerContextPtr, const trpc::mini::chord::PutRequest* request,
                   trpc::mini::chord::PutReply* reply) override {
    auto path = request->path();
    path.Add(self_);
    reply->mutable_path()->CopyFrom(path);
    if (path.size() > 6) {
      reply->set_error("hop limit exceeded");
      return trpc::kSuccStatus;
    }
    uint16_t key_id = Hash(request->key());
    if (Owner(key_id)) {
      std::lock_guard<std::mutex> lock(mu_);
      values_[request->key()] = request->value();
      reply->set_ok(true);
      reply->set_owner(ids_[self_]);
      return trpc::kSuccStatus;
    }
    int next = Next(key_id);
    trpc::mini::chord::PutRequest forward = *request;
    forward.mutable_path()->CopyFrom(path);
    auto ctx = trpc::MakeClientContext(peers_[next]);
    ctx->SetTimeout(1500);
    auto status = peers_[next]->Put(ctx, forward, reply);
    if (!status.OK()) {
      reply->Clear();
      reply->mutable_path()->CopyFrom(path);
      reply->set_error("node " + std::to_string(next) + ": " + status.ErrorMessage());
    }
    return trpc::kSuccStatus;
  }

  trpc::Status Get(trpc::ServerContextPtr, const trpc::mini::chord::GetRequest* request,
                   trpc::mini::chord::GetReply* reply) override {
    auto path = request->path();
    path.Add(self_);
    reply->mutable_path()->CopyFrom(path);
    if (path.size() > 6) {
      reply->set_error("hop limit exceeded");
      return trpc::kSuccStatus;
    }
    uint16_t key_id = Hash(request->key());
    if (Owner(key_id)) {
      std::lock_guard<std::mutex> lock(mu_);
      auto it = values_.find(request->key());
      reply->set_ok(true);
      reply->set_found(it != values_.end());
      reply->set_owner(ids_[self_]);
      if (it != values_.end()) reply->set_value(it->second);
      return trpc::kSuccStatus;
    }
    int next = Next(key_id);
    trpc::mini::chord::GetRequest forward = *request;
    forward.mutable_path()->CopyFrom(path);
    auto ctx = trpc::MakeClientContext(peers_[next]);
    ctx->SetTimeout(1500);
    auto status = peers_[next]->Get(ctx, forward, reply);
    if (!status.OK()) {
      reply->Clear();
      reply->mutable_path()->CopyFrom(path);
      reply->set_error("node " + std::to_string(next) + ": " + status.ErrorMessage());
    }
    return trpc::kSuccStatus;
  }

 private:
  int Successor(uint16_t position) const {
    for (int peer : order_) if (ids_[peer] >= position) return peer;
    return order_[0];
  }

  bool Owner(uint16_t key) const { return InInterval(key, ids_[pred_], ids_[self_]); }

  int Next(uint16_t key) const {
    if (InInterval(key, ids_[self_], ids_[successor_])) return successor_;
    uint16_t target = Distance(ids_[self_], key);
    for (int i = 15; i >= 0; --i) {
      int peer = finger_[i];
      uint16_t distance = Distance(ids_[self_], ids_[peer]);
      if (distance > 0 && distance < target) return peer;
    }
    return successor_;
  }

  int self_, pred_, successor_;
  std::array<uint16_t, 3> ids_{};
  std::array<int, 3> order_{};
  std::array<int, 16> finger_{};
  std::array<std::shared_ptr<Proxy>, 3> peers_{};
  std::mutex mu_;
  std::map<std::string, std::string> values_;
};

class ChordApp : public trpc::TrpcApp {
 public:
  int Initialize() override {
    const char* value = std::getenv("MINI_NODE");
    if (!value || std::string(value).size() != 1 || *value < '0' || *value > '2') {
      std::cerr << "Set MINI_NODE to 0, 1, or 2" << std::endl;
      return -1;
    }
    RegisterService("trpc.mini.chord.Chord", std::make_shared<ChordService>(*value - '0'));
    return 0;
  }

  void Destroy() override {}
};

}  // namespace

int main(int argc, char** argv) {
  ChordApp app;
  app.Main(argc, argv);
  app.Wait();
  return 0;
}

