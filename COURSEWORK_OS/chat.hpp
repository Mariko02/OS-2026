#ifndef COURSEWORK_CHAT_HPP
#define COURSEWORK_CHAT_HPP

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stddef.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string>
#include <vector>

constexpr size_t max_line = 4096;
constexpr size_t max_message = 4000;
constexpr size_t max_queue = 65536;

struct Channel {
    int fd;
    std::string input;
    std::string output;
};

enum class Receive { data, end, failed };

inline bool console(int fd, const std::string &message) {
    size_t offset = 0;
    while (offset < message.size()) {
        const ssize_t count = write(fd, message.data() + offset, message.size() - offset);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        offset += static_cast<size_t>(count);
    }
    return true;
}

inline bool parse_port(const std::string &text, unsigned short &port) {
    if (text.empty() || text.size() > 5) {
        return false;
    }
    unsigned value = 0;
    for (const char ch : text) {
        if (ch < '0' || ch > '9') {
            return false;
        }
        value = value * 10 + static_cast<unsigned>(ch - '0');
    }
    if (value == 0 || value > 65535) {
        return false;
    }
    port = static_cast<unsigned short>(value);
    return true;
}

inline bool valid_name(const std::string &name) {
    if (name.empty() || name.size() > 24) {
        return false;
    }
    for (const char ch : name) {
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
              (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) {
            return false;
        }
    }
    return true;
}

inline bool nonblocking(int fd) {
    const int flags = fcntl(fd, F_GETFL);
    return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

inline bool split_lines(std::string &pending, const char *data, size_t count,
                        std::vector<std::string> &lines) {
    pending.append(data, count);
    size_t start = 0;
    for (size_t end = pending.find('\n'); end != std::string::npos;
         end = pending.find('\n', start)) {
        if (end - start > max_line) {
            return false;
        }
        size_t length = end - start;
        if (length != 0 && pending[end - 1] == '\r') {
            --length;
        }
        lines.push_back(pending.substr(start, length));
        start = end + 1;
    }
    pending.erase(0, start);
    return pending.size() <= max_line;
}

inline Receive receive(Channel &channel, std::vector<std::string> &lines) {
    char buffer[4096];
    const ssize_t count = recv(channel.fd, buffer, sizeof(buffer), 0);
    if (count > 0) {
        return split_lines(channel.input, buffer, static_cast<size_t>(count), lines)
            ? Receive::data : Receive::failed;
    }
    if (count == 0) {
        return Receive::end;
    }
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR
        ? Receive::data : Receive::failed;
}

inline bool queue_line(Channel &channel, const std::string &line) {
    if (line.size() > max_line || channel.output.size() + line.size() + 1 > max_queue) {
        return false;
    }
    channel.output += line;
    channel.output += '\n';
    return true;
}

inline bool flush(Channel &channel) {
    if (channel.output.empty()) {
        return true;
    }
    const ssize_t count = send(channel.fd, channel.output.data(), channel.output.size(), MSG_NOSIGNAL);
    if (count > 0) {
        channel.output.erase(0, static_cast<size_t>(count));
        return true;
    }
    return count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR);
}

#endif
