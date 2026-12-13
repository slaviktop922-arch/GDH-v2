// The Discord RPC library was originally created by Discord
// Modified by TobyAdd to remove unnecessary dependencies (rapidjson) and remove useless platforms (Windows only)
// https://github.com/discord/discord-rpc

#pragma once

#ifdef _WIN32

#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <random>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <windows.h>

struct DiscordRichPresence {
    const char* state;
    const char* details;
    std::int64_t startTimestamp;
    const char* largeImageKey;
    const char* largeImageText;
    const char* smallImageKey;
    const char* smallImageText;
};

namespace discord_rpc::detail {

inline constexpr std::size_t MaxRpcFrameSize = 64 * 1024;

class Backoff {
public:
    Backoff(std::int64_t min, std::int64_t max)
        : m_min(min)
        , m_max(max)
        , m_current(min)
        , m_generator(static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()))
    {
    }

    void reset() noexcept {
        m_current = m_min;
    }

    std::int64_t nextDelay() {
        const auto delay = static_cast<std::int64_t>(static_cast<double>(m_current) * 2.0 * m_distribution(m_generator));
        m_current = std::min(m_current + delay, m_max);
        return m_current;
    }

private:
    std::int64_t m_min;
    std::int64_t m_max;
    std::int64_t m_current;
    std::mt19937_64 m_generator;
    std::uniform_real_distribution<double> m_distribution{0.0, 1.0};
};

inline void appendEscaped(std::string& out, std::string_view value) {
    static constexpr char Hex[] = "0123456789abcdef";
    for (const unsigned char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out.push_back(Hex[c >> 4]);
                    out.push_back(Hex[c & 0x0F]);
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
}

inline void appendQuoted(std::string& out, std::string_view value) {
    out.push_back('"');
    appendEscaped(out, value);
    out.push_back('"');
}

inline void appendKey(std::string& out, std::string_view key) {
    appendQuoted(out, key);
    out.push_back(':');
}

inline void appendInt(std::string& out, std::int64_t value) {
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    if (result.ec == std::errc{}) {
        out.append(buffer, static_cast<std::size_t>(result.ptr - buffer));
    }
}

inline std::string buildPresence(int nonce, int pid, const DiscordRichPresence& presence) {
    std::string out;
    out.reserve(256);
    out += "{\"nonce\":\"";
    appendInt(out, nonce);
    out += "\",\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":";
    appendInt(out, pid);
    out += ",\"activity\":{";

    bool first = true;

    const auto addString = [&](const char* key, const char* value) {
        if (!value || !value[0]) return;
        if (!first) out.push_back(',');

        first = false;
        appendKey(out, key);
        appendQuoted(out, value);
    };

    addString("state", presence.state);
    addString("details", presence.details);

    if (presence.startTimestamp) {
        if (!first) {
            out.push_back(',');
        }
        first = false;
        appendKey(out, "timestamps");
        out.push_back('{');
        appendKey(out, "start");
        appendInt(out, presence.startTimestamp);
        out.push_back('}');
    }

    if ((presence.largeImageKey && presence.largeImageKey[0]) ||
        (presence.largeImageText && presence.largeImageText[0]) ||
        (presence.smallImageKey && presence.smallImageKey[0]) ||
        (presence.smallImageText && presence.smallImageText[0])) {
        if (!first) {
            out.push_back(',');
        }
        appendKey(out, "assets");
        out.push_back('{');

        bool firstAsset = true;
        const auto addAsset = [&](const char* key, const char* value) {
            if (!value || !value[0]) return;
            if (!firstAsset) out.push_back(',');

            firstAsset = false;
            appendKey(out, key);
            appendQuoted(out, value);
        };

        addAsset("large_image", presence.largeImageKey);
        addAsset("large_text", presence.largeImageText);
        addAsset("small_image", presence.smallImageKey);
        addAsset("small_text", presence.smallImageText);
        out.push_back('}');
    }

    out.push_back('}');
    out += "}}";
    return out;
}

inline std::string buildHandshake(int version, std::string_view applicationId) {
    std::string out;
    out.reserve(128);
    out += "{\"v\":";
    appendInt(out, version);
    out += ",\"client_id\":";
    appendQuoted(out, applicationId);
    out.push_back('}');
    return out;
}

class Connection {
public:
    Connection() = default;

    ~Connection() {
        close();
    }

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    bool open() noexcept {
        if (isOpen()) return true;

        wchar_t pipeName[] = L"\\\\.\\pipe\\discord-ipc-0";
        constexpr std::size_t digitIndex = sizeof(pipeName) / sizeof(pipeName[0]) - 2;

        for (wchar_t digit = L'0'; digit <= L'9';) {
            pipeName[digitIndex] = digit;
            m_pipe = CreateFileW(pipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (m_pipe != INVALID_HANDLE_VALUE) return true;

            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND) ++digit;
            else if (error == ERROR_PIPE_BUSY) {
                if (!WaitNamedPipeW(pipeName, 10000))
                    return false;
            }
            else {
                return false;
            }
        }

        return false;
    }

    void close() noexcept {
        if (m_pipe != INVALID_HANDLE_VALUE) {
            CloseHandle(m_pipe);
            m_pipe = INVALID_HANDLE_VALUE;
        }
    }

    bool isOpen() const noexcept {
        return m_pipe != INVALID_HANDLE_VALUE;
    }

    bool write(std::string_view data) noexcept {
        if (data.empty()) return true;

        if (m_pipe == INVALID_HANDLE_VALUE || data.size() > MAXDWORD) {
            return false;
        }

        DWORD written = 0;
        const auto length = static_cast<DWORD>(data.size());
        if (!WriteFile(m_pipe, data.data(), length, &written, nullptr) || written != length) {
            close();
            return false;
        }

        return true;
    }

    bool read(std::span<char> data) noexcept {
        if (data.empty()) return true;

        if (m_pipe == INVALID_HANDLE_VALUE || data.size() > MAXDWORD) {
            return false;
        }

        DWORD available = 0;
        if (!PeekNamedPipe(m_pipe, nullptr, 0, nullptr, &available, nullptr)) {
            close();
            return false;
        }

        if (available < data.size()) {
            return false;
        }

        DWORD read = 0;
        const auto length = static_cast<DWORD>(data.size());
        if (!ReadFile(m_pipe, data.data(), length, &read, nullptr) || read != length) {
            close();
            return false;
        }

        return true;
    }

private:
    HANDLE m_pipe = INVALID_HANDLE_VALUE;
};

class RpcConnection {
public:
    enum class State {
        Disconnected,
        SentHandshake,
        Connected
    };

    explicit RpcConnection(std::string_view applicationId) noexcept {
        copyString(m_applicationId, applicationId);
    }

    RpcConnection(const RpcConnection&) = delete;
    RpcConnection& operator=(const RpcConnection&) = delete;

    bool isOpen() const noexcept {
        return m_state == State::Connected;
    }

    void open();
    void close() noexcept;
    bool write(std::string_view data) noexcept;
    bool read(std::string_view& message) noexcept;

private:
    enum class Opcode : std::uint32_t {
        Handshake = 0,
        Frame = 1,
        Close = 2,
        Ping = 3,
        Pong = 4
    };

    struct Header {
        std::uint32_t opcode;
        std::uint32_t length;
    };

    static_assert(sizeof(Header) == 8);

    template <std::size_t N>
    static std::size_t copyString(std::array<char, N>& destination, std::string_view source) noexcept {
        const auto count = std::min(source.size(), destination.size() - 1);
        if (count != 0) {
            std::memcpy(destination.data(), source.data(), count);
        }
        destination[count] = '\0';
        return count;
    }

    bool writeFrame(Opcode opcode, std::string_view payload) noexcept {
        const Header header{
            static_cast<std::uint32_t>(opcode),
            static_cast<std::uint32_t>(payload.size())
        };

        if (!m_connection.write(std::string_view(reinterpret_cast<const char*>(&header), sizeof(header))) ||
            (!payload.empty() && !m_connection.write(payload))) {
            close();
            return false;
        }
        return true;
    }

    Connection m_connection;
    State m_state = State::Disconnected;
    std::array<char, 64> m_applicationId{};
    std::array<char, MaxRpcFrameSize> m_readFrame{};
};

inline void RpcConnection::open() {
    if (m_state == State::Connected) return;
    if (m_state == State::Disconnected && !m_connection.open()) return;

    if (m_state == State::SentHandshake) {
        std::string_view message;
        read(message);
        return;
    }

    const auto handshake = buildHandshake(1, m_applicationId.data());
    if (!writeFrame(Opcode::Handshake, handshake)) {
        close();
        return;
    }

    m_state = State::SentHandshake;
}

inline void RpcConnection::close() noexcept {
    m_connection.close();
    m_state = State::Disconnected;
}

inline bool RpcConnection::write(std::string_view data) noexcept {
    return writeFrame(Opcode::Frame, data);
}

inline bool RpcConnection::read(std::string_view& message) noexcept {
    if (m_state != State::SentHandshake && m_state != State::Connected)  return false;

    for (;;) {
        Header header{};
        if (!m_connection.read(std::span(reinterpret_cast<char*>(&header), sizeof(header)))) {
            if (!m_connection.isOpen()) {
                close();
            }
            return false;
        }

        if (header.length > m_readFrame.size()) {
            close();
            return false;
        }

        if (header.length != 0 &&
            !m_connection.read(std::span(m_readFrame.data(), header.length))) {
            close();
            return false;
        }

        message = std::string_view(m_readFrame.data(), header.length);

        switch (static_cast<Opcode>(header.opcode)) {
            case Opcode::Close:
                close();
                return false;

            case Opcode::Frame:
                if (m_state == State::SentHandshake) {
                    m_state = State::Connected;
                }
                return true;

            case Opcode::Ping:
                if (!writeFrame(Opcode::Pong, message)) {
                    return false;
                }
                break;

            case Opcode::Pong:
                break;

            case Opcode::Handshake:
            default:
                close();
                return false;
        }
    }
}

class IoThreadHolder {
public:
    void start();
    void notify() noexcept;
    void stop();

private:
    std::mutex m_mutex;
    std::condition_variable m_condition;
    std::jthread m_thread;
    bool m_wake = false;
};

struct State {
    std::unique_ptr<RpcConnection> connection;
    std::mutex presenceMutex;
    std::string pendingPresence;
    std::atomic_bool updatePresence{false};
    Backoff reconnectBackoff{500, 60 * 1000};
    std::chrono::steady_clock::time_point nextConnect = std::chrono::steady_clock::now();
    int pid = 0;
    int nonce = 1;
    std::unique_ptr<IoThreadHolder> ioThread;
};

inline State& state() noexcept {
    static State instance;
    return instance;
}

inline void updateReconnectTime() noexcept {
    state().nextConnect = std::chrono::steady_clock::now() + std::chrono::milliseconds(state().reconnectBackoff.nextDelay());
}

inline void signalIoActivity() noexcept {
    if (auto& ioThread = state().ioThread) ioThread->notify();
}

inline void updateConnection() {
    auto& s = state();
    if (!s.connection) return;

    if (!s.connection->isOpen()) {
        if (std::chrono::steady_clock::now() >= s.nextConnect) {
            updateReconnectTime();
            s.connection->open();
        }

        if (!s.connection->isOpen()) return;
    }

    std::string_view message;
    while (s.connection->read(message)) {}

    if (s.updatePresence.exchange(false)) {
        std::string payload;
        {
            std::lock_guard lock(s.presenceMutex);
            payload = std::move(s.pendingPresence);
        }

        if (!payload.empty() && !s.connection->write(payload)) {
            std::lock_guard lock(s.presenceMutex);
            if (s.pendingPresence.empty()) {
                s.pendingPresence = std::move(payload);
            }
            s.updatePresence.store(true);
        }
    }
}

inline void IoThreadHolder::start() {
    m_thread = std::jthread([this](std::stop_token stopToken) {
        while (!stopToken.stop_requested()) {
            updateConnection();

            std::unique_lock lock(m_mutex);
            m_condition.wait_for(lock, std::chrono::milliseconds(500), [&] {
                return m_wake || stopToken.stop_requested();
            });
            m_wake = false;
        }
    });
}

inline void IoThreadHolder::notify() noexcept {
    {
        std::lock_guard lock(m_mutex);
        m_wake = true;
    }
    m_condition.notify_one();
}

inline void IoThreadHolder::stop() {
    if (m_thread.joinable()) {
        m_thread.request_stop();
        m_condition.notify_all();
        m_thread.join();
    }
}

inline void initialize(const char* applicationId) {
    auto& s = state();
    if (s.ioThread) return;

    s.ioThread = std::make_unique<IoThreadHolder>();
    if (!s.ioThread) return;

    s.pid = static_cast<int>(GetCurrentProcessId());
    s.connection = std::make_unique<RpcConnection>(applicationId ? std::string_view(applicationId) : std::string_view{});
    s.reconnectBackoff.reset();
    s.nextConnect = std::chrono::steady_clock::now();
    s.ioThread->start();
}

inline void updatePresence(const DiscordRichPresence& presence) {
    auto& s = state();
    if (!s.connection) return;

    const int nonce = s.nonce++;
    auto payload = buildPresence(nonce, s.pid, presence);

    {
        std::lock_guard lock(s.presenceMutex);
        s.pendingPresence = std::move(payload);
        s.updatePresence.store(true);
    }

    signalIoActivity();
}

inline void shutdown() {
    auto& s = state();

    if (s.ioThread) {
        s.ioThread->stop();
        s.ioThread.reset();
    }

    {
        std::lock_guard lock(s.presenceMutex);
        s.pendingPresence.clear();
    }
    s.updatePresence.store(false);

    if (s.connection) {
        s.connection->close();
        s.connection.reset();
    }

    s.pid = 0;
    s.nonce = 1;
    s.nextConnect = std::chrono::steady_clock::now();
}

} // namespace discord_rpc::detail

inline void Discord_Initialize(const char* applicationId) {
    discord_rpc::detail::initialize(applicationId);
}

inline void Discord_Shutdown() {
    discord_rpc::detail::shutdown();
}

inline void Discord_UpdatePresence(const DiscordRichPresence& presence) {
    discord_rpc::detail::updatePresence(presence);
}

#endif