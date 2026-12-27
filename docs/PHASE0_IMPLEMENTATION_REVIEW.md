# Phase 0 - Existing Implementation Review

审查日期：2026-12-27

审查范围：当前 `mini-doip-gateway` 工作区全部源码、头文件、构建配置、测试、文档和可用 Git 状态。审查只读，不修改现有源码、头文件、测试或构建配置。

## 1. Executive Summary

当前项目不是完整的 DoIP gateway，也不是完整的 DoIP Tester；它是一个聚焦于 **Generic Header 编解码和 Routing Activation 交换** 的 Windows 单连接演示实现，并已有相应的单元测试和 TCP 集成测试。项目 Roadmap 已整理至 [DOIP_PROJECT_ROADMAP.md](./DOIP_PROJECT_ROADMAP.md)。

- 核心结论：项目已具备最基本的 DoIP 报文编码、解码、固定长度 TCP 收发、Routing Activation 单上下文和 Tester 验证能力。
- 实际完成度：在完整 `DOIP_PROJECT_ROADMAP.md` 中仍处于 Phase 1 初期基础实现状态，不能据此判断为 Phase 1 完成。
- 最显著的能力缺口：Vehicle Identification、Alive Check、Diagnostic Message/ACK/NACK、TCP 多连接、接收空闲超时、多 ECU 路由、UDS 和安全机制均未实现。
- 测试：现有构建目录中全部 10 个 CTest 测试通过。测试覆盖主要是协议编解码、Routing Activation 状态和 Windows Winsock 流程，不是标准 ISO 合规性测试。
- 架构：协议核心与 Windows TCP 传输在源码层面大致分离，便于继续小步扩展；但路由对象与单连接 gateway 状态耦合，暂不具备多 ECU/多连接扩展能力。

## 2. Repository Structure

### 2.1 实际目录树

```text
.
├── CMakeLists.txt
├── README.md
├── docs/
│   ├── DOIP_PROJECT_ROADMAP.md
│   ├── PHASE0_IMPLEMENTATION_REVIEW.md
│   ├── PROJECT_INTERVIEW_NOTES.md
│   └── technical-guide/
│       ├── cn/
│       └── en/
├── scripts/
│   └── demo-doip.ps1
├── c-core/
│   ├── CMakeLists.txt
│   ├── include/
│   │   ├── doip_gateway.h
│   │   ├── doip_header.h
│   │   ├── doip_message.h
│   │   ├── doip_payload.h
│   │   ├── doip_payload_type.h
│   │   ├── doip_routing_activation.h
│   │   ├── doip_routing_activation_request.h
│   │   ├── doip_routing_activation_response.h
│   │   ├── doip_routing_activation_state.h
│   │   ├── doip_tcp_server.h
│   │   ├── doip_tester.h
│   └── src/
│   │   ├── doip_gateway.c
│   │   ├── doip_header.c
│   │   ├── doip_message.c
│   │   ├── doip_payload.c
│   │   ├── doip_routing_activation.c
│   │   ├── doip_routing_activation_request.c
│   │   ├── doip_routing_activation_response.c
│   │   ├── doip_routing_activation_state.c
│   │   ├── doip_tcp_server.c
│   │   ├── doip_tcp_server_main.c
│   │   ├── doip_tester.c
│   │   └── doip_tester_main.c
│   └── tests/
│       ├── CMakeLists.txt
│       └── test_doip_*.c
├── python-tests/
└── build/（现有构建产物，不作为源码目录）
```

`python-tests/` 和 test-results 子目录存在于工作区快照中，但本次审查未发现其作为 CMake 测试入口或项目功能实现被引用。

### 2.2 目录结构评价

- public interface 位于 `c-core/include/`，实现位于 `c-core/src/`，测试位于 `c-core/tests/`，边界基本清晰。
- Header、Message、Payload、Routing Activation、Gateway、TCP Server、Tester 职责分层总体合理。
- 未发现明显重复协议实现；部分较底层的编码/解码通过 `doip_routing_activation*.c` 分层复用。
- 当前没有大型职责混杂源文件，但 `doip_tcp_server.c` 同时承担 socket 生命周期、单连接收发和协议消息处理。
- 缺少独立模块：Vehicle Identification、Alive Check、Diagnostic Message、ECU Configuration/Routing、UDS、logging 和 configuration。
- 没有发现可以仅由文件名确认的明显无用源文件；部分功能头文件虽声明为独立模块，实际实现范围仍需结合代码判断。

## 3. Current Architecture

当前实际调用链为：

```text
Tester -> Winsock TCP -> exact Header/Payload receive
       -> Gateway process_message
       -> Message/Header/Payload decode
       -> Routing Activation Request decode
       -> Routing Activation State
       -> Routing Activation Response encode
       -> Winsock send
```

证据：

- Tester 发送入口：`doip_tester.c:234`、`doip_tester.c:291`。
- TCP 接收入口：`doip_tcp_server.c:182`、`doip_tcp_server.c:197`、`doip_tcp_server.c:226`。
- Gateway 分发入口：`doip_gateway.c:44`。
- 单线程、单 context 约束在 [doip_gateway.h](../c-core/include/doip_gateway.h) 和 [doip_tcp_server.h](../c-core/include/doip_tcp_server.h) 中明确说明。

## 4. DoIP Protocol Implementation Review

### 4.1 Generic Header

| Feature | Status | Evidence |
|---|---|---|
| 8-byte Header 结构和编码 | Implemented | `doip_header.h:10-15` defines 8-byte layout and fields; `doip_header.c:12-40` encodes Big-Endian |
| 8-byte Header 解码 | Implemented | `doip_header.c:42-75` |
| Protocol/Inverse 校验 | Implemented | `doip_header.c:24-27`、`doip_header.c:57-60`；仅支持 `0x02/0xFD` |
| Payload Length 编码/解码 | Implemented | `doip_header.c:28-31`、`doip_header.c:64-68` |
| 消息长度一致性 | Implemented | `doip_message.c:50-81` rejects shorter/trailing payload |
| Payload Type 校验 | Partially Implemented | Header 解码不拒绝未知 Payload Type；Gateway 根据已知 Routing Activation 类型拒绝 |
| 不完整 Header/报文 | Partially Implemented | TCP 使用 exact 8-byte 和 exact payload read；`doip_message_decode` 对缓冲区不足返回错误 |
| Payload Length 合法性范围 | Partially Implemented | TCP 本地限制为 4096；core 对单次消息长度做了不足/多余检查，但无更完整协议合法范围策略 |
| 非整数溢出/越界风险 | Implemented | 现有固定缓冲区和边界检查足以覆盖已实现路径；未发现明显整数溢出 |

风险说明：

- `doip_header_decode()` 不校验 Payload Type，而是把其留给上层。
- `doip_payload_copy()` 使用 `uint32_t i` 循环复制；Payload 长度先受 capacity 检查，但源缓冲区不得短于声明长度由上层保证。`doip_payload_copy.c:14-31`。
- `doip_message_decode()` 使用 `available_payload_size > decoded_header.payload_length` 判定 trailing data 为 `INVALID_LENGTH`，适合完整消息视图，不适合 TCP 流中连续报文；但 TCP 层会先按每报文长度读取。

### 4.2 Vehicle Identification

状态：**Not Implemented**。

- `doip_payload_type.h:8-11` 仅定义 Vehicle Identification Request/Response 相关 Payload Type 常量，没有对应编码、解码、响应或 UDP 实现。
- 搜索整个 `c-core` 未发现 VIN/EID/GID、Vehicle Announcement、逻辑地址配置或发现流程实现。
- README 和测试中也没有相关工作流。

### 4.3 Routing Activation

| Feature | Status | Evidence |
|---|---|---|
| Request 7-byte codec | Implemented | `doip_routing_activation_request.c:3-34` encode; `:36-68` decode |
| Response 9-byte codec | Implemented | `doip_routing_activation_response.c:3-34` encode; `:36-77` decode |
| 状态管理 | Implemented | `doip_routing_activation_state.c:16-53` |
| 重复请求 | Implemented | 同地址重复激活成功 |
| 不同 Logical Address 冲突 | Partially Implemented | 不覆盖活动地址并返回可配置冲突码 |
| Activation Type 验证 | Partially Implemented | Request 解码保存 activation_type，但状态处理不检查支持范围；只接受请求并按地址状态决策 |
| 源 Logical Address 验证 | Partially Implemented | 未检查地址是否为有效或已授权地址，仅接收任意 16-bit source |
| 标准响应码完整性 | Not Implemented | 未实现完整标准响应码策略，冲突码由配置传入 |

证据位置：

- 首次激活与重复激活：`doip_routing_activation_state.c:16-53`。
- Gateway 只支持 Routing Activation Request Payload Type：`doip_gateway.c:69-78`。
- 请求与响应都固定为基本 7-byte/9-byte payload。

### 4.4 Alive Check

状态：**Not Implemented**。

- 没有 Alive Check Request/Response Payload Type 或编解码。
- 服务端没有收到报文空闲超时、Alive Check 定时器或无响应连接清理。
- TCP 断开时会重置 Routing Activation：`doip_tcp_server.c:467-477`。

### 4.5 Diagnostic Message

状态：**Not Implemented**。

- 未发现 Diagnostic Message、ACK 或 NACK Payload Type。
- Gateway 在收到任何非 Routing Activation Request 的 Payload Type 时返回 `DOIP_RESULT_UNSUPPORTED`：`doip_gateway.c:69-78`。
- 未实现 Source/Target Address 校验、Unknown Target、错误状态或 ECU 转发。

### 4.6 Additional DoIP Messages

- Entity Status：**Not Implemented**。
- Diagnostic Power Mode：**Not Implemented**。
- `doip_payload_type.h` 中没有对应 Payload Type。

## 5. TCP/IP Communication Review

### 5.1 TCP Server

| Item | Status | Evidence |
|---|---|---|
| WSAStartup/socket/bind/listen/accept | Implemented | `doip_tcp_server.c:299-401`、`:403-487` |
| 单客户端处理 | Implemented | `doip_tcp_server.c:403-487` 每次只 accept 一个并同步处理 |
| 短读处理 | Implemented | `receive_exact()` 循环接收：`doip_tcp_server.c:99-132` |
| 短发送处理 | Implemented | `send_all()` 循环发送：`doip_tcp_server.c:142-177` |
| Header/Payload 分阶段读取 | Implemented | `doip_tcp_server.c:197-230` |
| TCP 粘包/拆包 | Partially Implemented | exact reads 支持拆包和连续报文，但没有通用流缓冲区或任意部分共用测试 |
| 多 Tester 连接 | Not Implemented | 一次只处理一个 client |
| 空闲超时/Alive Check | Not Implemented | TCP receive 无 idle timeout |
| Resource cleanup | Implemented/Mostly | 正常关闭监听、客户端和 Winsock；错误路径逐步清理 |

接收逻辑先读取 8-byte Header，再读取声明长度的 Payload，不假设一次 `recv()` 返回完整报文。

连续报文也能按 Header/Payload 循环处理。当前实现没有通用 receive ring buffer，但对该固定的逐报文协议流程已经可以工作。

### 5.2 风险点

- TCP 服务器缺少单客户端空闲超时：一个不发数据、不断开的客户端会占用唯一连接。
- protocol error 会关闭当前连接并继续监听：实现稳定性较好，但没有 DoIP 错误响应或日志统计。
- Listener 和 client 只绑定 IPv4 numeric 地址。
- 只在 Windows 编译 Winsock Server/Tester；CMake 其他平台不构建这些目标。
- 未发现明显缓冲区溢出；payload 本地上限为 4096，receive_exact 强制 exact count。

## 6. Multi-ECU Gateway Review

状态：**Not Implemented**。

没有 ECU 配置、ECU registration/lookup、routing table、Target Address 路由、ECU 响应回送或 ECU unavailable 处理。

当前项目类型最准确可描述为：

- **Single-context Routing Activation protocol implementation**
- **Windows Tester-to-Gateway integration demo**
- **不是完整 DoIP Gateway**
- **不是 Multi-ECU Gateway**
- **不是 UDS ECU simulator**

证据：Gateway 结构只有一个 Routing Activation context 和一个 entity logical address：`doip_gateway.h:10-17`；TCP 服务单一 Gateway 实例和单客户端：`doip_tcp_server.h:12-26`、`doip_tcp_server.c:403-487`。

## 7. UDS Integration Review

状态：**Not Implemented**。

- 没有 UDS Request/Response interface。
- 没有 Service Dispatcher、Diagnostic Session、Security Access、Negative Response、DID、DTC、Routine 或 ECU reset 状态。
- SID `0x10/0x11/0x14/0x19/0x22/0x27/0x28/0x2E/0x31/0x3E/0x34/0x36/0x37` 均未在 `c-core` 源码或头文件中找到实现。
- 因此无需区分为模拟数据或部分服务：当前不存在对应模块。

## 8. Architecture and Code Quality Review

### 8.1 C99 和技术约束

- 顶层 CMake 设置 C99、`CMAKE_C_STANDARD_REQUIRED ON` 和禁用编译器扩展：`CMakeLists.txt:5-7`。
- 未发现 C++ 或 C bitfields。
- 广泛使用固定宽度类型。
- 网络字段通过显式位移和字节数组编码解码。
- 使用统一的 `doip_result_t` 枚举：`doip_types.h:7-14`。
- 代码使用 ISO C 类型和函数。

编译警告：

- GCC/Clang 启用 `-Wall -Wextra -Wpedantic` 的目标包括 core、TCP、Tester 和各测试。
- 已运行版本使用现有 Ninja/MSYS2 GCC 配置，但未输出完整 warning 日志；CTest 不包含 warning-as-error。

### 8.2 代码质量

正面方面：

- 输入指针、buffer capacity 和固定长度检查较完整。
- 多个失败路径有状态不变和 output 初始清零设计。
- `doip_gateway_process_message` 在状态处理前检查输出 capacity。
- 资源清理通过 `release_server_resources()` 集中处理。
- 测试基本覆盖 null、small buffer、big-endian、state conflict 和 buffer alias。

问题和限制：

- TCP 连接状态和 Gateway Routing Activation context 在对象内耦合，但项目当前范围明确；后续多连接需要拆分。
- `doip_result_t` 缺少网络错误、timeout、resource exhausted 等细分错误码，网络错误主要由 `last_socket_error` 保存。
- result 枚举的名称部分偏执行状态而非协议错误，后续可根据具体模块继续细化。
- 测试主要为手写断言框架，没有外部测试依赖；适合当前规模。
- 没有配置文件、日志模块或静态分析配置。

## 9. Diagnostic Cybersecurity Preliminary Review

| Security Item | Status |
|---|---|
| Routing Activation 基本访问控制 | Not Implemented |
| Tester Logical Address 校验/授权 | Partially Implemented（仅地址冲突和重复；无授权列表） |
| Target ECU 权限检查 | Not Implemented |
| 诊断请求转发限制 | Not Implemented（无诊断转发） |
| 请求频率限制 | Not Implemented |
| 异常请求记录 | Partially Implemented（部分控制台错误，但无安全事件日志） |
| 缓冲区安全问题 | Not Implemented（未发现当前已实现路径中的明显越界；但没有 fuzz/静态验证） |
| 不可信 Payload Length 防护 | Implemented（server 上限 4096；超过即拒绝） |
| 连接耗尽防护 | Not Implemented |
| 敏感数据日志 | Unknown / Not Verified（当前日志不含诊断数据，但未发现对应模块） |

## 10. Build and Test Review

| Item | Status | Evidence / Result |
|---|---|---|
| Build | Clean Rebuild Not Verified | 现有 `build/` 使用 CMake + Ninja + MSYS2 GCC 配置；本次未执行 Clean Rebuild。 |
| C99 Compliance | Implemented | 顶层 CMake 设置 C99/required/no extensions |
| Unit Tests | Implemented | 8 个 portable/protocol unit test targets；10 个 CTest 中包括 2 个 Windows integration targets |
| Integration Tests | Partially Implemented | TCP server 和 tester 测试已执行并通过；主要为 loopback 和模拟 peer，无真实 ECU |
| Test Runner | Implemented | CMake/CTest；默认 10 个测试 |
| 自动化脚本 | Implemented | `scripts/demo-doip.ps1` 支持启动、健康检查、Tester 和清理 |
| GitHub Actions CI | Not Implemented | 工作区未发现 `.github/workflows` |
| Static Analysis | Not Implemented | 未发现 static analysis 配置或工具脚本 |
| Robustness/Fuzz | Not Implemented | 未发现 fuzz entry point、sanitizer 或独立 malformed/fuzz suite |

已执行：

- `ctest --test-dir build -V`
- 结果：10/10 passed。
- test_tcp_server 和 test_tester 均通过。
- 测试耗时约 10.86 秒。

未执行：

- Clean Rebuild；现有构建目录中的 CTest 结果不代表 Clean Build 验证。
- sanitizer、Valgrind、静态分析、标准 fuzz 或真实硬件测试。
- 本次审查没有执行清理或删除操作。

## 11. Overall Implementation Status

| Module | Feature | Status | Evidence | Remarks |
|---|---|---|---|---|
| DoIP Core | Generic Header | Implemented | `doip_header.c:12-75` | only project version `0x02/0xFD` |
| DoIP Core | Vehicle Identification | Not Implemented | only constants in `doip_payload_type.h:8-11` | no VIN/EID/GID/UDP workflow |
| DoIP Core | Routing Activation | Partially Implemented | request/response/state/gateway | activation type and address authorization incomplete |
| DoIP Core | Alive Check | Not Implemented | no payload or timer | server lacks idle timeout |
| DoIP Core | Diagnostic Message | Not Implemented | gateway rejects unsupported payload | no forwarding |
| DoIP Core | ACK / NACK | Not Implemented | no Diagnostic ACK/NACK payload | no distinct DoIP diagnostic status |
| DoIP Core | Entity Status | Not Implemented | no module or payload type |  |
| DoIP Core | Power Mode | Not Implemented | no module or payload type |  |
| TCP/IP | TCP Server | Implemented | `doip_tcp_server.c:299-487` | Windows/IPv4 only |
| TCP/IP | TCP Connection Management | Partially Implemented | single client, accept/close/reset | no idle timeout or multiple clients |
| TCP/IP | TCP Fragmentation / Coalescing | Partially Implemented | exact header/payload reads | no generalized stream buffer |
| Gateway | ECU Configuration | Not Implemented | no ECU config module |  |
| Gateway | Logical Address Management | Partially Implemented | entity and tester addresses in RA exchange | no ECU table or validation |
| Gateway | Multi-ECU Routing | Not Implemented | no routing table/forwarding |  |
| UDS | Service Dispatcher | Not Implemented | no UDS module |  |
| UDS | Session Management | Not Implemented | no session state |  |
| UDS | Security Access | Not Implemented | no SID `0x27` |  |
| UDS | Diagnostic Services | Not Implemented | no SID implementation |  |
| UDS | ECU Reprogramming | Not Implemented | no `0x34/0x36/0x37` |  |
| Security | Access Control | Not Implemented | no authorization policy | only state conflict behavior |
| Security | Rate Limiting | Not Implemented | no request counting |  |
| Testing | Unit Tests | Implemented | 8 protocol/core test executables | hand-written assertions |
| Testing | Integration Tests | Partially Implemented | TCP server/tester loopback tests | no real ECU or full workflow |
| Testing | Robustness Tests | Partially Implemented | malformed, length and boundary tests | no stream timeout/fuzz suite |
| Testing | Fuzz Testing | Not Implemented | no fuzz entry point |  |
| CI | GitHub Actions | Not Implemented | no `.github/workflows` |  |

## 12. Architecture and Technical Risk Assessment

### 12.1 Critical

未发现可以确认的 Critical 风险。

- 已实现路径使用固定 4096 payload buffer 和 exact length check，未发现明显越界或动态分配错误。
- 结论不替代 fuzz 或 sanitizer 发现潜在问题。

### 12.2 High

1. **只能支持一个 Tester/单个 Routing Activation context**
   - 文件：`doip_tcp_server.c:403-487`、`doip_gateway.h:10-17`
   - 问题：新的 client 在旧 client 完成或断开前不能被 accept。
   - 影响：无法满足 Phase 1 多 Tester/多连接目标，且单个慢速连接可阻止后续连接。
   - 建议：先建立明确的 connection table/connection state，再加入 accept loop，并保留现有单 connection 核心逻辑作为基础。

2. **Routing Activation 缺少 Activation Type 和 source address 措施**
   - 文件：`doip_routing_activation_request.c:36-68`、`doip_routing_activation_state.c:16-53`
   - 问题：任意 source address 和任意 activation type 的第一个请求都可能激活。
   - 影响：无法区分合法/非法路由激活，也不具备后续诊断权限控制基础。
   - 建议：增加地址有效性、activation type 和配置策略校验；先用明确的配置表，不要引入复杂标准策略。

3. **缺少 ECU routing 和 Diagnostic Message 路由**
   - 文件：`doip_gateway.c:69-78`
   - 问题：Gateway 对所有诊断目标和 payload 都返回 UNSUPPORTED。
   - 影响：无法实现核心 Multi-ECU Gateway 功能。
   - 建议：先新增 ECU logical-address table 和一个最小诊断 request/response frame，再逐步扩展。

### 12.3 Medium

1. **服务端没有空闲连接超时**
   - 文件：`doip_tcp_server.c:99-132`、`:182-263`
   - 问题：only stop request 或连接错误能够结束循环。
   - 影响：单连接资源可能长期占用，影响 Alive Check 和故障恢复。
   - 建议：为 server 增加 idle timeout、Alive Check 状态和断开清理测试。

2. **协议错误结果分类不细**
   - 文件：`doip_types.h:7-14`
   - 问题：没有 timeout、network、resource、routing 或 diagnostic distinct error。
   - 影响：TCP 和 gateway 调用方只能依赖有限 enum 和 Winsock error number。
   - 建议：保留现有 enum，Phase 1 小步增加明确的网络/协议/业务错误或结构化错误上下文。

3. **通用流帧处理仍需增强**
   - 文件：`doip_tcp_server.c:182-263`
   - 问题：逐次 exact receive 能处理基础 TCP 分片和粘包，但没有可复用的 receive buffer state。
   - 影响：未来增加多报文和超时时可能重复处理逻辑。
   - 建议：提取一个长度受控的 stream frame parser，并为 coalesced/partial frame 增加集中测试。

4. **缺少 CI 和静态分析**
   - 文件：根目录没有 `.github/workflows`；CMake 未配置 sanitizer/static analysis。
   - 影响：后续修改容易回退，malformed input 未持续验证。
   - 建议：在协议 robustness 模块稳定后配置 CMake CTest、warning 和至少一个 sanitizer job。

### 12.4 Low

1. `doip_routing_activation_response_decode()` 包含一个针对长度 13 的特殊 `UNSUPPORTED` 分支，没有明确注释或对应协议场景；建议保留到测试中澄清并减少特殊 magic length。
2. 部分日志直接写 stdout/stderr，没有可配置日志级别或结构化安全事件。
3. 响应头在 `doip_routing_activation.c:45` 使用字面量 `0x02/0xFD`，虽然与 Header 常量一致，建议统一使用常量以减少分叉。

## 13. Phase 1 Development Recommendations

### 13.1 已具备的 Phase 1 基础

- Generic Header 和 complete Message 编解码。
- 基本 Routing Activation Request/Response 编解码。
- 一个单上下文 Routing Activation 状态机。
- Windows single-client TCP server 和 Tester。
- short-read/short-write 处理。
- 本地 payload 上限和部分 malformed message 测试。
- C99 CMake + CTest 测试骨架。

### 13.2 可直接继续开发的内容

- 完善 Routing Activation address/type validation。
- 增加路由激活超时和重复/冲突策略测试。
- 增加通用 frame reconstruction 和接收超时。
- 增加 Entity/ECU logical address 配置模块。
- 增加 Vehicle Identification 和 Diagnostic Message 最小实现。

### 13.3 需要先进行的小范围架构调整

不建议大规模重构。建议只做以下调整：

1. 将单 connection 的收发解析与 server lifecycle 继续解耦成 connection/frame helper。
2. Gateway 中新增独立的 ECU/routing table，而不是把 ECU 地址和 routing 状态塞入 Routing Activation state。
3. 为 `doip_result_t` 增加必要的 timeout/network/routing 分类时，保持现有枚举兼容。

### 13.4 必须优先解决的问题

1. Routing Activation 激活类型和 source address 校验。
2. TCP 服务端 connection lifecycle、idle timeout 和多连接基础。
3. Diagnostic payload length、target address 和 Unknown Target 规则。
4. ECU routing table 与 request/response association。
5. 标准化测试：malformed header、oversized payload、fragmentation/coalescing、unexpected disconnect。

### 13.5 建议实施顺序

依赖关系排序：

1. **固定流缓冲和协议边界测试**
   - 先解决已知未覆盖的 coalescing/timeout/incomplete frame 行为。
2. **完善 Routing Activation**
   - activation type、source address、重复和冲突策略、超时。
3. **连接状态与 resource cleanup**
   - 增加 connection object 和 idle timeout；保留当前 server 核心。
4. **Vehicle Identification 最小实现**
   - 先实现 selected request/response payload，不扩展 UDP broad discovery。
5. **ECU configuration 和 logical-address table**
   - 为 Diagnostic Message 路由提供基本数据结构。
6. **Diagnostic Message/ACK/NACK**
   - 添加 source/target/address/payload validation。
7. **Alive Check 和多 Tester**
   - 在基本 connection table 稳定后实现。
8. **Phase 1 integration tests**
   - 覆盖 Vehicle Identification、RA、Diagnostic routing、timeout、disconnect、invalid target。

可以合并的任务：

- TCP server socket lifecycle、短读和 idle timeout可作为一个连接状态工作包。
- ECU table 与 diagnostic routing 可合并成 gateway routing 工作包。
- Routing Activation 和 Vehicle Identification Payload codec 可合并到一个 DoIP payload/message 编码工作包。

需要先完成的基础：

- Robust TCP frame parser。
- Fixed-width ECU address/config data type。
- Routing timeout and error result policy。
- Test helper for client/server loopback.

## 14. Conclusion

当前仓库已经完成一个可运行的、聚焦于 Routing Activation 的 DoIP 最小闭环：Generic Header 编解码、请求/响应 payload 编解码、Gateway 状态处理、Windows TCP 收发和 Tester 验证。现有 CTest 10/10 passing。

但项目尚未达到完整 Phase 1：Vehicle Identification、Alive Check、Diagnostic Message/ACK/NACK、Entity Status/Power Mode、multi-client、multi-ECU routing、UDS 和 security 均未实现。

架构总体适合继续小步扩展。当前 protocol core 与 Windows transport 边界清楚，保留现有模块后逐步增加 ECU 和 connection state，比大规模重构更合适。下一阶段应优先修正 Routing Activation 输入校验和 TCP stream/timeout/connection 状态，再增加 ECU routing 和诊断报文。
