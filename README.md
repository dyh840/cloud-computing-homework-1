# 编程作业一 tRPC 服务开发

本仓库提供一个基于 tRPC-Cpp 的 C++ RPC 服务。自设计的 `Chord` service 在 `chord.proto` 中定义 `Put` 和 `Get` 两个接口，服务端按键的哈希值将请求转发至归属节点；客户端可指定入口节点执行调用。

## 目录

- `examples/mini_chord/`：服务端、客户端、proto、Bazel 构建文件和配置生成脚本。
- `evidence/put.log`、`evidence/get.log`：2026 年 11 月在三台 ECS 上实际运行的请求日志，分别记录 300 次成功写入和 300 次成功读取。
- `evidence/helloworld-and-build-transcript.txt`：此前终端输出的摘录，记录 helloworld 客户端成功调用和 mini-Chord 编译成功；文件中注明了摘录来源。

## 编译与运行

本目录是放进 [tRPC-Cpp](https://github.com/trpc-group/trpc-cpp) 源码树的 `examples/mini_chord/` 示例，不是独立编译的完整框架。将该目录复制到 tRPC-Cpp 的 `examples/` 下，在 tRPC-Cpp 根目录执行：

```bash
python3 examples/mini_chord/make_config.py \
  127.0.0.1:12345 127.0.0.1:12346 127.0.0.1:12347 \
  --output examples/mini_chord/conf
bazel build --jobs=2 \
  --cxxopt=-include --cxxopt=cstdint --cxxopt=-Wno-template-body \
  --conlyopt=-include --conlyopt=arpa/inet.h \
  //examples/mini_chord:chord_server //examples/mini_chord:chord_client
```

在三个终端分别执行：

```bash
MINI_NODE=0 ./bazel-bin/examples/mini_chord/chord_server --config=examples/mini_chord/conf/node0.yaml
MINI_NODE=1 ./bazel-bin/examples/mini_chord/chord_server --config=examples/mini_chord/conf/node1.yaml
MINI_NODE=2 ./bazel-bin/examples/mini_chord/chord_server --config=examples/mini_chord/conf/node2.yaml
```

在第四个终端调用服务：

```bash
./bazel-bin/examples/mini_chord/chord_client --client_config=examples/mini_chord/conf/node0.yaml --entry=0 --op=put --key=hello --value=world
./bazel-bin/examples/mini_chord/chord_client --client_config=examples/mini_chord/conf/node0.yaml --entry=2 --op=get --key=hello
```

实际三机运行日志中的示例：`put key=ecs-000 ok=1 owner=19318 path=0,1`；相应读取为 `get key=ecs-000 ok=1 found=1 value=value-0 owner=19318 path=1`。`path` 记录了 RPC 经过的节点。

## 实现范围与说明

程序采用固定的三个节点、16 位哈希环和 finger 表，每个键只在归属节点内存中保存一份。没有实现节点动态加入、持久化和故障恢复。本作业的代码由 AI 辅助生成；我负责环境配置、编译部署、跨节点运行测试和日志核对。

