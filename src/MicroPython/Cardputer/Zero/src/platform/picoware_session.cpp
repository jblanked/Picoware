#include "picoware_session.h"
#include "linux_input.h"

#include <lvgl.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

#ifndef APP_PICOWARE_ROOT
#define APP_PICOWARE_ROOT ""
#endif
#ifndef APP_PICOWARE_RUNTIME
#define APP_PICOWARE_RUNTIME ""
#endif
#ifndef APP_PICOWARE_SD
#define APP_PICOWARE_SD ""
#endif

namespace platform {
namespace {

constexpr size_t kWidth = 320;
constexpr size_t kHeight = 170;
constexpr size_t kFrameBytes = kWidth * kHeight * 2;
constexpr uint64_t kRepeatDelayMs = 400;
constexpr uint64_t kRepeatIntervalMs = 60;
constexpr uint64_t kRestartGraceMs = 3000;
constexpr uint32_t kEscCode = 0xB1;

uint64_t now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

std::string env_or(const char* name, const char* fallback) {
    const char* value = std::getenv(name);
    if (value && value[0] != '\0') {
        return value;
    }
    return fallback;
}

uint32_t picoware_key(uint32_t key) {
    if (key >= 32 && key <= 126) {
        return key;
    }
    switch (key) {
    case LV_KEY_UP:
        return 0xB5;
    case LV_KEY_DOWN:
        return 0xB6;
    case LV_KEY_LEFT:
        return 0xB4;
    case LV_KEY_RIGHT:
        return 0xB7;
    case LV_KEY_ESC:
        return kEscCode;
    case LV_KEY_BACKSPACE:
        return 8;
    case LV_KEY_ENTER:
        return 13;
    case LV_KEY_NEXT:
        return 9;
    case LV_KEY_HOME:
        return 0xD2;
    case LV_KEY_END:
        return 0xD5;
    case LV_KEY_DEL:
        return 0xD4;
    case kKeyInsert:
        return 0xD1;
    case kKeyPageUp:
        return 0xD6;
    case kKeyPageDown:
        return 0xD7;
    default:
        break;
    }
    if (key >= kKeyF1 && key < kKeyF1 + 10) {
        const uint32_t index = key - kKeyF1;
        return index < 9 ? 0x81 + index : 0x90;
    }
    return 0;
}

} // namespace

PicowareSession::~PicowareSession() {
    stop();
}

void PicowareSession::start() {
    if (state_ == State::Starting || state_ == State::Running) {
        return;
    }
    cleanup_ipc();

    runtime_path_ = env_or("PICOWARE_MICROPYTHON", APP_PICOWARE_RUNTIME);
    root_path_ = env_or("PICOWARE_ROOT", APP_PICOWARE_ROOT);
    sd_path_ = env_or("PICOWARE_SD", APP_PICOWARE_SD);
    if (sd_path_.empty() && !USE_DESKTOP) {
        const char* home = std::getenv("HOME");
        std::string base = home ? std::string(home) + "/.local/share/picoware-zero" : "/tmp/picoware-zero";
        sd_path_ = base + "/sdcard";
    }

    struct stat info{};
    if (runtime_path_.empty() || access(runtime_path_.c_str(), X_OK) != 0) {
        state_ = State::Failed;
        message_ = "Picoware runtime not found: " + runtime_path_;
        return;
    }
    const auto run_py = root_path_ + "/simulator/run.py";
    if (stat(run_py.c_str(), &info) != 0) {
        state_ = State::Failed;
        message_ = "Picoware root not found: " + root_path_;
        return;
    }

    // Private IPC directory shared with the simulator process.
    const char* shm = "/dev/shm";
    std::string dir_base = shm;
    struct stat shm_info{};
    if (stat(shm, &shm_info) != 0) {
        const char* tmp = std::getenv("TMPDIR");
        dir_base = tmp && tmp[0] != '\0' ? tmp : "/tmp";
    }
    while (!dir_base.empty() && dir_base.back() == '/') {
        dir_base.pop_back();
    }
    std::string template_path = dir_base + "/picoware-zero-XXXXXX";
    std::vector<char> mutable_template(template_path.begin(), template_path.end());
    mutable_template.push_back('\0');
    char* dir = mkdtemp(mutable_template.data());
    if (!dir) {
        state_ = State::Failed;
        message_ = std::string("Failed to create IPC dir: ") + dir_base;
        return;
    }
    ipc_dir_ = dir;

    const auto keys_path = ipc_dir_ + "/keys.txt";
    keys_fd_ = open(keys_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (keys_fd_ < 0) {
        cleanup_ipc();
        state_ = State::Failed;
        message_ = "Failed to create keys file in " + ipc_dir_;
        return;
    }

    spawn();
    state_ = State::Starting;
    message_ = "Starting Picoware...";
    stopping_ = false;
    error_seen_ = false;
    frame_ready_ = false;
    last_frame_.clear();
    held_keys_.clear();
}

void PicowareSession::spawn() {
    std::string argv_storage; // Keep strings alive for execv.
    argv_storage = root_path_ + "/simulator/run.py";
    std::string sd_flag, sd_value, audio_flag, audio_value;
    if (!sd_path_.empty()) {
        sd_flag = "--sd";
        sd_value = sd_path_;
    }
    if (!USE_DESKTOP) {
        audio_flag = "--audio";
        audio_value = "silent";
    }

    std::vector<const char*> argv = {
        runtime_path_.c_str(),
        "-X",
        "heapsize=16M",
        argv_storage.c_str(),
        "--board",
        "cardputer-zero",
        "--viewer-dir",
        ipc_dir_.c_str(),
    };
    if (!sd_flag.empty()) {
        argv.push_back(sd_flag.c_str());
        argv.push_back(sd_value.c_str());
    }
    if (!audio_flag.empty()) {
        argv.push_back(audio_flag.c_str());
        argv.push_back(audio_value.c_str());
    }
    argv.push_back(nullptr);

    const pid_t pid = fork();
    if (pid < 0) {
        close_keys();
        cleanup_ipc();
        state_ = State::Failed;
        message_ = "Failed to fork Picoware runtime";
        return;
    }
    if (pid == 0) {
        // Child: detach stdio, run the simulator.
        if (chdir(root_path_.c_str()) != 0) {
            _exit(127);
        }
        const int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
        }
        const auto log_path = ipc_dir_ + "/runtime.log";
        const int log_fd = open(log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (log_fd >= 0) {
            dup2(log_fd, STDOUT_FILENO);
            dup2(log_fd, STDERR_FILENO);
        }
        for (int fd = 3; fd < 256; ++fd) {
            close(fd);
        }
#ifdef __linux__
        prctl(PR_SET_PDEATHSIG, SIGTERM);
#endif
        execv(runtime_path_.c_str(), const_cast<char**>(argv.data()));
        _exit(127);
    }
    pid_ = pid;
    started_at_ = now_ms();
}

void PicowareSession::stop() {
    if (pid_ >= 0) {
        stopping_ = true;
        // Request shutdown; the simulator blocks until it exists.
        const auto frame = ipc_dir_ + "/frame.rgb565.quit";
        FILE* quit = std::fopen(frame.c_str(), "w");
        if (quit) {
            std::fputs("stop\n", quit);
            std::fclose(quit);
        }
        const auto deadline = now_ms() + 2000;
        while (now_ms() < deadline) {
            int status = 0;
            if (waitpid(pid_, &status, WNOHANG) == pid_) {
                pid_ = -1;
                break;
            }
            lv_delay_ms(10);
        }
        if (pid_ >= 0) {
            kill(pid_, SIGTERM);
            const auto grace = now_ms() + 500;
            while (now_ms() < grace) {
                int status = 0;
                if (waitpid(pid_, &status, WNOHANG) == pid_) {
                    pid_ = -1;
                    break;
                }
                lv_delay_ms(10);
            }
            if (pid_ >= 0) {
                kill(pid_, SIGKILL);
                int status = 0;
                waitpid(pid_, &status, 0);
                pid_ = -1;
            }
        }
    }
    close_keys();
    cleanup_ipc();
    state_ = State::Stopped;
}

void PicowareSession::poll() {
    if (state_ != State::Starting && state_ != State::Running) {
        return;
    }

    const auto now = now_ms();
    for (auto& held : held_keys_) {
        // ESC must not repeat or Picoware sees it as stuck.
        if (held.code == kEscCode) {
            continue;
        }
        if (now - held.down_at >= kRepeatDelayMs && now - held.sent_at >= kRepeatIntervalMs) {
            held.sent_at = now;
            append_line("down " + std::to_string(held.code) + " 1");
        }
    }

    // Read the newest frame written by the simulator.
    const auto frame_path = ipc_dir_ + "/frame.rgb565";
    FILE* file = std::fopen(frame_path.c_str(), "rb");
    if (file) {
        std::string frame(kFrameBytes, '\0');
        const auto read = std::fread(frame.data(), 1, frame.size(), file);
        std::fclose(file);
        if (read == kFrameBytes && frame != last_frame_) {
            last_frame_ = std::move(frame);
            frame_ready_ = true;
            if (state_ == State::Starting) {
                state_ = State::Running;
                message_.clear();
            }
        }
    }

    // A crash leaves the simulator waiting for a quit file.
    struct stat error_info{};
    if (!error_seen_ && stat((frame_path + ".error").c_str(), &error_info) == 0) {
        error_seen_ = true;
        FILE* quit = std::fopen((frame_path + ".quit").c_str(), "w");
        if (quit) {
            std::fputs("stop\n", quit);
            std::fclose(quit);
        }
    }

    int status = 0;
    const pid_t done = waitpid(pid_, &status, WNOHANG);
    if (done == pid_) {
        pid_ = -1;
        const bool clean = WIFEXITED(status) && WEXITSTATUS(status) == 0 && !error_seen_;
        exit_status_ = status;
        finish_run(clean);
    }
}

void PicowareSession::finish_run(bool clean) {
    close_keys();
    if (stopping_) {
        state_ = State::Stopped;
        return;
    }
    if (clean && now_ms() - started_at_ > kRestartGraceMs) {
        // Clean exit after real use means Picoware asked for a reset.
        held_keys_.clear();
        start();
        return;
    }
    const int exit_code = WIFEXITED(exit_status_) ? WEXITSTATUS(exit_status_) : -1;
    state_ = State::Exited;
    message_ = "Picoware stopped (exit " + std::to_string(exit_code) + ")";
    const auto error = tail_text(ipc_dir_ + "/frame.rgb565.error", 8);
    if (!error.empty()) {
        message_ += "\n" + error;
    }
    else {
        const auto log = tail_text(ipc_dir_ + "/runtime.log", 6);
        if (!log.empty()) {
            message_ += "\n" + log;
        }
    }
    message_ += "\nENTER restart / hold ESC exit";
}

void PicowareSession::cleanup_ipc() {
    if (ipc_dir_.empty()) {
        return;
    }
    for (const char* name : {"frame.rgb565",
                             "frame.rgb565.quit",
                             "frame.rgb565.error",
                             "frame.rgb565.log",
                             "frame.rgb565.status",
                             "keys.txt",
                             "runtime.log"}) {
        std::string path = ipc_dir_ + "/" + name;
        std::remove(path.c_str());
    }
    rmdir(ipc_dir_.c_str());
    ipc_dir_.clear();
}

void PicowareSession::close_keys() {
    if (keys_fd_ >= 0) {
        close(keys_fd_);
        keys_fd_ = -1;
    }
}

void PicowareSession::append_line(const std::string& line) {
    if (keys_fd_ < 0) {
        return;
    }
    std::string out = line + "\n";
    // Ignore EINTR and full-disk noise; polling retries the frame anyway.
    if (write(keys_fd_, out.data(), out.size()) < 0) {
        LV_LOG_WARN("picoware key write failed: %s", strerror(errno));
    }
}

std::string PicowareSession::tail_text(const std::string& path, size_t max_lines) const {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        return {};
    }
    std::string text;
    char buffer[256];
    size_t read = 0;
    while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
        text.append(buffer, read);
    }
    std::fclose(file);

    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = text.substr(start, end - start);
        if (!line.empty()) {
            lines.push_back(std::move(line));
        }
        if (end == text.size()) {
            break;
        }
        start = end + 1;
    }
    if (lines.size() > max_lines) {
        lines.erase(lines.begin(), lines.end() - max_lines);
    }

    std::string out;
    for (const auto& line : lines) {
        if (!out.empty()) {
            out += "\n";
        }
        out += line;
    }
    return out;
}

bool PicowareSession::take_frame(uint8_t* dst, size_t stride) {
    if (!frame_ready_ || last_frame_.size() != kFrameBytes) {
        return false;
    }
    const size_t row_bytes = kWidth * 2;
    for (size_t y = 0; y < kHeight; ++y) {
        std::memcpy(dst + y * stride, last_frame_.data() + y * row_bytes, row_bytes);
    }
    frame_ready_ = false;
    return true;
}

void PicowareSession::send_key(uint32_t key, bool pressed) {
    if (state_ == State::Exited && key == LV_KEY_ENTER) {
        start();
        return;
    }
    if (state_ != State::Starting && state_ != State::Running) {
        return;
    }
    const auto code = picoware_key(key);
    if (!code) {
        return;
    }
    if (pressed) {
        for (const auto& held : held_keys_) {
            if (held.code == code) {
                return;
            }
        }
        const auto now = now_ms();
        held_keys_.push_back({code, now, now});
        append_line("down " + std::to_string(code) + " 0");
    }
    else {
        for (auto it = held_keys_.begin(); it != held_keys_.end(); ++it) {
            if (it->code == code) {
                held_keys_.erase(it);
                break;
            }
        }
        append_line("up " + std::to_string(code) + " 0");
    }
}

void PicowareSession::release_keys() {
    held_keys_.clear();
    if (keys_fd_ >= 0) {
        append_line("release_all 0 0");
    }
}

} // namespace platform
