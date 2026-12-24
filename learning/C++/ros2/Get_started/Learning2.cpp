// buffer_tensor_demo.cpp
// 编译: g++ -std=c++17 buffer_tensor_demo.cpp -o buffer_tensor_demo
// 运行: ./buffer_tensor_demo

#include <iostream>
#include <vector>
#include <memory>
#include <string>
#include <map>
#include <sstream>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <algorithm>

// =====================================================================
// 1. rosidl::Buffer<T>
//    可变长度原始数组字段（uint8[]、float32[] ...）的内存容器。
//    默认行为类似 std::vector<T>，并支持可插拔后端。
// =====================================================================
namespace rosidl {

template <typename T>
class Buffer {
public:
    using value_type      = T;
    using size_type       = std::size_t;
    using iterator        = typename std::vector<T>::iterator;
    using const_iterator  = typename std::vector<T>::const_iterator;

    Buffer() = default;
    explicit Buffer(size_type n) : data_(n) {}
    Buffer(size_type n, const T& v) : data_(n, v) {}
    Buffer(std::initializer_list<T> il) : data_(il) {}

    // ---- 类 std::vector 的接口 ----
    void resize(size_type n)                        { data_.resize(n); }
    void push_back(const T& v)                      { data_.push_back(v); }
    void clear()                                    { data_.clear(); }
    size_type size() const                          { return data_.size(); }
    bool empty() const                              { return data_.empty(); }
    T* data()                                       { return data_.data(); }
    const T* data() const                           { return data_.data(); }
    T& operator[](size_type i)                      { return data_[i]; }
    const T& operator[](size_type i) const          { return data_[i]; }
    iterator begin()                                { return data_.begin(); }
    iterator end()                                  { return data_.end(); }
    const_iterator begin() const                    { return data_.begin(); }
    const_iterator end() const                      { return data_.end(); }

    // 暴露底层 vector，仅用于演示/调试
    std::vector<T>& underlying()                    { return data_; }
    const std::vector<T>& underlying() const        { return data_; }

private:
    std::vector<T> data_;
};

// 序列化后的 BufferDescriptor 不得超过此大小
constexpr std::size_t kMaxBufferDescriptorSize = 4096;

} // namespace rosidl

// =====================================================================
// 2. rosidl::BufferBackend
//    插件接口：教导 RMW 如何传输存储在厂商特定内存域
//    （例如 GPU 内存）中的 rosidl::Buffer。
// =====================================================================
namespace rosidl {

class BufferBackend {
public:
    virtual ~BufferBackend() = default;

    // 后端名称（"cpu"、"cuda" ...）
    virtual std::string name() const = 0;

    // 该缓冲区序列化后的描述符大小（字节）
    virtual std::size_t describe(const void* data, std::size_t bytes) = 0;

    // 把缓冲区序列化为 descriptor 的字节流（替代原始 uint8[] 传输）
    virtual std::vector<std::uint8_t> serializeDescriptor(
        const void* data, std::size_t bytes) = 0;

    // 从 descriptor 反序列化回可用的字节向量
    virtual std::vector<std::uint8_t> deserializeDescriptor(
        const std::vector<std::uint8_t>& descriptor) = 0;
};

// --------------------------- CPU 后端 ---------------------------
class CpuBufferBackend : public BufferBackend {
public:
    std::string name() const override { return "cpu"; }

    std::size_t describe(const void*, std::size_t bytes) override {
        return bytes;                       // 原始字节直接就是描述符
    }

    std::vector<std::uint8_t> serializeDescriptor(
        const void* data, std::size_t bytes) override
    {
        std::vector<std::uint8_t> out(bytes);
        if (bytes) std::memcpy(out.data(), data, bytes);
        return out;
    }

    std::vector<std::uint8_t> deserializeDescriptor(
        const std::vector<std::uint8_t>& d) override
    {
        return d;
    }
};

// --------------------------- CUDA 后端 ---------------------------
// 模拟一个厂商特有的内存域：头部 "CUDA" + 8 字节长度 + 数据负载。
// 真实实现会在 GPU 内存上生成设备指针描述符，此处为了可在 CPU 上
// 演示而把负载放在主机内存里。
class CudaBufferBackend : public BufferBackend {
public:
    std::string name() const override { return "cuda"; }

    std::size_t describe(const void*, std::size_t bytes) override {
        return 4 + 8 + bytes;               // magic + length + payload
    }

    std::vector<std::uint8_t> serializeDescriptor(
        const void* data, std::size_t bytes) override
    {
        std::vector<std::uint8_t> out(4 + 8 + bytes);
        std::memcpy(out.data(), "CUDA", 4);
        std::uint64_t n = static_cast<std::uint64_t>(bytes);
        std::memcpy(out.data() + 4, &n, 8);
        if (bytes) std::memcpy(out.data() + 12, data, bytes);
        return out;
    }

    std::vector<std::uint8_t> deserializeDescriptor(
        const std::vector<std::uint8_t>& d) override
    {
        if (d.size() < 12) return {};
        return std::vector<std::uint8_t>(d.begin() + 12, d.end());
    }
};

} // namespace rosidl

// =====================================================================
// 3. Tensor message
//    普通 ROS 2 消息：携带张量元数据 + 由 Buffer 支持的 uint8[]。
//    （类比 tensor_msgs/msg/ExperimentalTensor）
// =====================================================================
struct TensorMessage {
    // 元数据
    std::vector<std::int64_t> shape;
    std::string               dtype;

    // 原始张量字节 —— 关键：由 rosidl::Buffer 支持
    rosidl::Buffer<std::uint8_t> data;

    static TensorMessage fromRaw(
        std::vector<std::int64_t> shape,
        std::string               dtype,
        const std::vector<std::uint8_t>& raw)
    {
        TensorMessage m;
        m.shape = std::move(shape);
        m.dtype = std::move(dtype);
        m.data.resize(raw.size());
        if (!raw.empty())
            std::memcpy(m.data.data(), raw.data(), raw.size());
        return m;
    }

    std::size_t elementCount() const {
        std::size_t n = 1;
        for (auto d : shape) n *= static_cast<std::size_t>(d);
        return n;
    }
};

// =====================================================================
// 4. SubscriptionOptions::acceptable_buffer_backends
//    订阅端愿意接收的后端列表：
//    - "cpu"（或空字符串）=> 仅 CPU
//    - "any"              => 任何已安装的后端
//    - "cpu,cuda,..."     => 逗号分隔的具体后端名称
//    CPU 始终是默认可接受的。
// =====================================================================
struct SubscriptionOptions {
    std::string acceptable_buffer_backends = "cpu";

    static std::string trimLower(std::string s) {
        // 去掉首尾空白并转小写
        auto isNotSpace = [](unsigned char c){ return !std::isspace(c); };
        s.erase(s.begin(), std::find_if(s.begin(), s.end(), isNotSpace));
        s.erase(std::find_if(s.rbegin(), s.rend(), isNotSpace).base(), s.end());
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c){ return std::tolower(c); });
        return s;
    }

    bool accepts(const std::string& backendName) const {
        const std::string target = trimLower(backendName);
        const std::string list   = trimLower(acceptable_buffer_backends);

        // 空列表 或 "cpu"  => 仅 CPU
        if (list.empty() || list == "cpu")
            return target == "cpu";

        // "any" => 任何已安装后端
        if (list == "any")
            return true;

        // 逗号分隔的显式列表
        std::stringstream ss(list);
        std::string item;
        while (std::getline(ss, item, ',')) {
            item = trimLower(item);
            if (item.empty()) continue;
            if (item == "any")  return true;
            if (item == target) return true;
        }
        return false;
    }
};

// =====================================================================
// 5. 订阅者：模拟 RMW 通过插件把 descriptor 交给订阅端
// =====================================================================
class Subscription {
public:
    using BackendMap = std::map<std::string, std::shared_ptr<rosidl::BufferBackend>>;

    Subscription(SubscriptionOptions opts, BackendMap backends)
        : opts_(std::move(opts)), backends_(std::move(backends)) {}

    // RMW 侧调用：收到一条来自 backendName 通道的消息
    void onSerializedMessage(const TensorMessage& meta,
                             const std::vector<std::uint8_t>& descriptor,
                             const std::string& backendName)
    {
        if (!opts_.accepts(backendName)) {
            std::cerr << "  [Subscriber] 拒绝来自后端 '" << backendName
                      << "' 的消息（不在可接受列表中）\n";
            return;
        }
        if (descriptor.size() > rosidl::kMaxBufferDescriptorSize) {
            std::cerr << "  [Subscriber] 拒绝消息：描述符 " << descriptor.size()
                      << " B 超过 kMaxBufferDescriptorSize="
                      << rosidl::kMaxBufferDescriptorSize << " B\n";
            return;
        }

        // 用对应后端反序列化描述符
        auto it = backends_.find(backendName);
        if (it == backends_.end()) {
            std::cerr << "  [Subscriber] 后端 '" << backendName
                      << "' 未安装\n";
            return;
        }
        auto bytes = it->second->deserializeDescriptor(descriptor);

        // 构造接收到的 TensorMessage（Buffer 持有还原后的字节）
        auto msg = TensorMessage::fromRaw(meta.shape, meta.dtype, bytes);

        std::cout << "  [Subscriber] 收到张量 | shape=(";
        for (std::size_t i = 0; i < msg.shape.size(); ++i) {
            if (i) std::cout << ",";
            std::cout << msg.shape[i];
        }
        std::cout << ") dtype=" << msg.dtype
                  << " elements=" << msg.elementCount()
                  << " bytes=" << msg.data.size()
                  << " (via backend '" << backendName << "')\n";
    }

private:
    SubscriptionOptions opts_;
    BackendMap          backends_;
};

// =====================================================================
// main
// =====================================================================
int main() {
    std::cout << "===========================================================\n"
              << " ROS 2 Buffer / Backend / Tensor 综合演示\n"
              << "===========================================================\n\n";

    // -------- 已安装的后端（对应 "any" 语义）--------
    Subscription::BackendMap installed;
    installed["cpu"]  = std::make_shared<rosidl::CpuBufferBackend>();
    installed["cuda"] = std::make_shared<rosidl::CudaBufferBackend>();

    std::cout << "已安装后端:";
    for (auto& kv : installed) std::cout << " " << kv.first;
    std::cout << "\n\n";

    // -------- 构造一条 Tensor message --------
    // shape=(2,3), dtype="float32" => 6 * 4 = 24 字节
    std::vector<std::uint8_t> raw(24);
    for (std::size_t i = 0; i < raw.size(); ++i) raw[i] = static_cast<std::uint8_t>(i);
    TensorMessage tensor = TensorMessage::fromRaw({2, 3}, "float32", raw);

    std::cout << "发送端张量: shape=(" << tensor.shape[0] << ","
              << tensor.shape[1] << ") dtype=" << tensor.dtype
              << " elements=" << tensor.elementCount()
              << " bytes=" << tensor.data.size() << "\n\n";

    // -------- 为每个后端生成 Buffer descriptor 并检查大小 --------
    std::cout << "---- 生成 Buffer descriptor ----\n";
    std::map<std::string, std::vector<std::uint8_t>> descriptors;
    for (auto& [name, backend] : installed) {
        auto desc = backend->serializeDescriptor(
            tensor.data.data(), tensor.data.size());
        descriptors[name] = desc;

        std::size_t expected = backend->describe(
            tensor.data.data(), tensor.data.size());

        std::cout << "  [" << name << "] descriptor = " << desc.size()
                  << " B (期望 " << expected << " B, 上限 "
                  << rosidl::kMaxBufferDescriptorSize << " B)";

        if (desc.size() > rosidl::kMaxBufferDescriptorSize) {
            std::cout << "  ✗ 超限\n";
        } else {
            std::cout << "  ✓ 通过\n";
        }
    }
    std::cout << "\n";

    // -------- 演示 5 种 acceptable_buffer_backends 语义 --------
    std::cout << "---- Subscription::acceptable_buffer_backends 语义 ----\n";
    const std::vector<std::string> lists = {
        "",           // 空 => 仅 CPU
        "cpu",        // 仅 CPU
        "cuda",       // 仅 CUDA
        "cpu,cuda",   // 明确列举
        "any"         // 任意已安装后端
    };

    for (const auto& list : lists) {
        std::cout << "\n>>> 可接受列表 = \"" << list << "\"\n";
        SubscriptionOptions opts;
        opts.acceptable_buffer_backends = list;

        std::cout << "  可接受性: ";
        for (auto& [name, _] : installed) {
            std::cout << name << "=" << (opts.accepts(name) ? "✓" : "✗") << " ";
        }
        std::cout << "\n";

        // 模拟 RMW 用该后端投递消息
        Subscription sub(opts, installed);
        for (auto& [name, backend] : installed) {
            sub.onSerializedMessage(tensor, descriptors[name], name);
        }
    }

    std::cout << "\n===========================================================\n"
              << " 演示结束\n"
              << "===========================================================\n";
    return 0;
}