#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace platform {

// Hosts the Picoware simulator and streams its frames to the UI.
class PicowareSession {
public:
    enum class State {
        Stopped,
        Starting,
        Running,
        Exited,
        Failed,
    };

    PicowareSession() = default;
    ~PicowareSession();

    PicowareSession(const PicowareSession&) = delete;
    PicowareSession& operator=(const PicowareSession&) = delete;

    void start();
    void stop();
    void poll();
    void send_key(uint32_t key, bool pressed);
    void release_keys();

    State state() const {
        return state_;
    }
    const std::string& message() const {
        return message_;
    }

    // Copies the newest frame; true when a new frame arrived since last call.
    bool take_frame(uint8_t* dst, size_t stride);

private:
    struct HeldKey {
        uint32_t code;
        uint64_t down_at;
        uint64_t sent_at;
    };

    void spawn();
    void finish_run(bool clean);
    void cleanup_ipc();
    void close_keys();
    void append_line(const std::string& line);
    std::string tail_text(const std::string& path, size_t max_lines) const;

    State state_{State::Stopped};
    std::string message_;
    std::string ipc_dir_;
    std::string runtime_path_;
    std::string root_path_;
    std::string sd_path_;
    int pid_{-1};
    int keys_fd_{-1};
    int exit_status_{-1};
    bool stopping_{false};
    bool error_seen_{false};
    bool frame_ready_{false};
    uint64_t started_at_{0};
    std::string last_frame_;
    std::vector<HeldKey> held_keys_;
};

} // namespace platform
