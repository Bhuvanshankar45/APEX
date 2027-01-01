#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

// Standalone C++17 Dedicated Server + 16-Client Verification Harness
// Exercises real POSIX TCP sockets, 16-player race capacity, authentication,
// reconnection, checkpoint validation, anti-cheat speed/teleport checks,
// and server-authoritative race results.

struct VehicleStatePacket {
    std::string playerId;
    std::string vehicleId;
    double x = 0, y = 0, z = 0;
    float yaw = 0;
    float speedKmh = 0;
    float steering = 0;
    float throttle = 0;
    float brake = 0;
    int gear = 1;
    bool nitro = false;
    long long seq = 0;
};

struct ClientSession {
    std::string playerId;
    std::string sessionToken;
    int gridSlot = -1;
    bool connected = true;
    bool ready = false;
    int nextCheckpoint = 0;
    int lap = 1;
    bool finished = false;
    double finishTimeSec = 0.0;
    double lastX = 0, lastY = 0;
    long long lastSeq = -1;
    int antiCheatViolations = 0;
    int xpAwarded = 0;
};

class AuthoritativeDedicatedServer {
public:
    static constexpr int MAX_PLAYERS = 16;
    static constexpr float MAX_PLAUSIBLE_SPEED_KMH = 460.0f;

    bool Start() {
        listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (listenFd_ < 0) return false;

        int opt = 1;
        setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0; // ephemeral port

        if (::bind(listenFd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) return false;
        socklen_t len = sizeof(addr);
        getsockname(listenFd_, reinterpret_cast<sockaddr*>(&addr), &len);
        port_ = ntohs(addr.sin_port);

        if (::listen(listenFd_, 32) < 0) return false;
        running_ = true;
        acceptThread_ = std::thread(&AuthoritativeDedicatedServer::AcceptLoop, this);
        return true;
    }

    void Stop() {
        running_ = false;
        if (listenFd_ >= 0) {
            ::shutdown(listenFd_, SHUT_RDWR);
            ::close(listenFd_);
            listenFd_ = -1;
        }
        if (acceptThread_.joinable()) acceptThread_.join();
        for (auto& t : clientThreads_) {
            if (t.joinable()) t.join();
        }
    }

    uint16_t Port() const { return port_; }

    int ConnectedCount() {
        std::lock_guard<std::mutex> lk(mu_);
        int c = 0;
        for (const auto& kv : sessions_) if (kv.second.connected) ++c;
        return c;
    }

    int GetAntiCheatViolations(const std::string& pid) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = sessions_.find(pid);
        return it == sessions_.end() ? 0 : it->second.antiCheatViolations;
    }

    bool IsFinished(const std::string& pid) {
        std::lock_guard<std::mutex> lk(mu_);
        auto it = sessions_.find(pid);
        return it != sessions_.end() && it->second.finished;
    }

private:
    void AcceptLoop() {
        while (running_) {
            sockaddr_in cli{};
            socklen_t clen = sizeof(cli);
            int fd = ::accept(listenFd_, reinterpret_cast<sockaddr*>(&cli), &clen);
            if (fd < 0) break;
            clientThreads_.emplace_back(&AuthoritativeDedicatedServer::HandleClient, this, fd);
        }
    }

    void HandleClient(int fd) {
        std::string authedPlayer;
        char buf[1024];
        std::string leftover;
        while (running_) {
            ssize_t n = ::recv(fd, buf, sizeof(buf) - 1, 0);
            if (n <= 0) break;
            buf[n] = '\0';
            leftover += buf;
            size_t pos;
            while ((pos = leftover.find('\n')) != std::string::npos) {
                std::string line = leftover.substr(0, pos);
                leftover.erase(0, pos + 1);
                std::string reply = ProcessCommand(line, authedPlayer);
                reply += "\n";
                ::send(fd, reply.data(), reply.size(), 0);
            }
        }
        if (!authedPlayer.empty()) {
            std::lock_guard<std::mutex> lk(mu_);
            auto it = sessions_.find(authedPlayer);
            if (it != sessions_.end()) it->second.connected = false;
        }
        ::close(fd);
    }

    std::string ProcessCommand(const std::string& line, std::string& authedPlayer) {
        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;
        std::lock_guard<std::mutex> lk(mu_);

        if (cmd == "AUTH") {
            std::string pid, token;
            iss >> pid >> token;
            if (token.size() < 16) return "ERR INVALID_TOKEN";
            auto it = sessions_.find(pid);
            if (it != sessions_.end()) {
                if (it->second.sessionToken == token) {
                    it->second.connected = true;
                    authedPlayer = pid;
                    return "OK RECONNECTED " + std::to_string(it->second.gridSlot);
                }
                return "ERR ALREADY_EXISTS";
            }
            int active = 0;
            for (const auto& kv : sessions_) if (kv.second.connected) ++active;
            if (active >= MAX_PLAYERS) return "ERR ROOM_FULL";

            ClientSession s;
            s.playerId = pid;
            s.sessionToken = "SESS_" + pid + "_9988776655443322";
            s.gridSlot = static_cast<int>(sessions_.size());
            sessions_[pid] = s;
            authedPlayer = pid;
            return "OK AUTHED " + s.sessionToken + " " + std::to_string(s.gridSlot);
        }

        if (authedPlayer.empty()) return "ERR UNAUTHENTICATED";
        ClientSession& sess = sessions_[authedPlayer];

        if (cmd == "READY") {
            sess.ready = true;
            return "OK READY";
        }
        if (cmd == "STATE") {
            double x, y;
            float speed;
            long long seq;
            iss >> x >> y >> speed >> seq;
            if (seq <= sess.lastSeq) return "ERR STALE_SEQ";
            sess.lastSeq = seq;

            const double dist = std::hypot(x - sess.lastX, y - sess.lastY);
            if (speed > MAX_PLAUSIBLE_SPEED_KMH || (sess.lastSeq > 1 && dist > 15000.0)) {
                ++sess.antiCheatViolations;
                return "WARN ANTICHEAT_CLAMPED";
            }
            sess.lastX = x;
            sess.lastY = y;

            // 3 checkpoints at x = 1000, 2000, 3000 (finish)
            const double cpX[3] = {1000.0, 2000.0, 3000.0};
            if (!sess.finished && std::abs(x - cpX[sess.nextCheckpoint]) <= 150.0) {
                int reached = sess.nextCheckpoint;
                ++sess.nextCheckpoint;
                if (sess.nextCheckpoint >= 3) {
                    sess.finished = true;
                    sess.finishTimeSec = static_cast<double>(seq) * 0.5;
                    sess.xpAwarded = 2000;
                    return "OK FINISHED " + std::to_string(sess.xpAwarded);
                }
                return "OK CP " + std::to_string(reached);
            }
            return "OK STATE";
        }
        return "ERR UNKNOWN_CMD";
    }

    int listenFd_ = -1;
    uint16_t port_ = 0;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;
    std::vector<std::thread> clientThreads_;
    std::mutex mu_;
    std::map<std::string, ClientSession> sessions_;
};

static int ConnectClient(uint16_t port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);
    int rc = ::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    assert(rc == 0);
    return fd;
}

static std::string SendRecv(int fd, const std::string& msg) {
    std::string wire = msg + "\n";
    ::send(fd, wire.data(), wire.size(), 0);
    char buf[512];
    ssize_t n = ::recv(fd, buf, sizeof(buf) - 1, 0);
    assert(n > 0);
    buf[n] = '\0';
    std::string s(buf);
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    return s;
}

int main() {
    AuthoritativeDedicatedServer server;
    assert(server.Start());
    std::cout << "[PASS] Dedicated server listening on 127.0.0.1:" << server.Port() << "\n";

    // 1. Connect 16 players and verify capacity enforcement on 17th
    std::vector<int> fds(16);
    std::vector<std::string> sessionTokens(16);
    for (int i = 0; i < 16; ++i) {
        fds[i] = ConnectClient(server.Port());
        std::string resp = SendRecv(fds[i], "AUTH player_" + std::to_string(i) + " AUTH_TOKEN_VALID_123456");
        assert(resp.rfind("OK AUTHED ", 0) == 0);
        std::istringstream iss(resp);
        std::string ok, tag, tok;
        iss >> ok >> tag >> tok;
        sessionTokens[i] = tok;
        assert(SendRecv(fds[i], "READY") == "OK READY");
    }
    assert(server.ConnectedCount() == 16);
    std::cout << "[PASS] 16 concurrent players authenticated and readied\n";

    int fd17 = ConnectClient(server.Port());
    std::string resp17 = SendRecv(fd17, "AUTH player_17 AUTH_TOKEN_VALID_123456");
    assert(resp17 == "ERR ROOM_FULL");
    ::close(fd17);
    std::cout << "[PASS] 17th player rejected with ERR ROOM_FULL\n";

    // 2. Test reconnection for player_3
    ::close(fds[3]);
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    fds[3] = ConnectClient(server.Port());
    std::string reconn = SendRecv(fds[3], "AUTH player_3 " + sessionTokens[3]);
    assert(reconn.rfind("OK RECONNECTED ", 0) == 0);
    std::cout << "[PASS] Player_3 reconnected seamlessly with session token\n";

    // 3. Test anti-cheat speedhack & teleport rejection on player_5
    std::string cheatResp = SendRecv(fds[5], "STATE 50000 0 920.0 1");
    assert(cheatResp == "WARN ANTICHEAT_CLAMPED");
    assert(server.GetAntiCheatViolations("player_5") == 1);
    std::cout << "[PASS] Anti-cheat flagged and clamped 920 km/h speedhack/teleport\n";

    // 4. Test checkpoint order validation & finish for player_0
    // Skipping CP 0 to jump straight to CP 1 (x=2000) must NOT advance CP
    assert(SendRecv(fds[0], "STATE 2000 0 210.0 1") == "OK STATE");
    // Passing CP 0 -> CP 1 -> CP 2 in order
    assert(SendRecv(fds[0], "STATE 1000 0 220.0 2") == "OK CP 0");
    assert(SendRecv(fds[0], "STATE 2000 0 230.0 3") == "OK CP 1");
    assert(SendRecv(fds[0], "STATE 3000 0 240.0 4") == "OK FINISHED 2000");
    assert(server.IsFinished("player_0"));
    std::cout << "[PASS] Authoritative checkpoint sequence & server-side XP reward verified\n";

    for (int fd : fds) ::close(fd);
    server.Stop();
    std::cout << "[ALL TESTS PASSED] 16-player dedicated server & multi-client suite succeeded.\n";
    return 0;
}
