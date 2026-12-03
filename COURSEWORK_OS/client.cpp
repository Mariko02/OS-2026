#include "chat.hpp"

namespace {

bool input_lines(Channel &channel, std::string &partial, bool &input_ended) {
    char buffer[4096];
    const ssize_t count = read(STDIN_FILENO, buffer, sizeof(buffer));
    if (count < 0) {
        return errno == EINTR;
    }

    std::vector<std::string> lines;
    if (count > 0) {
        if (!split_lines(partial, buffer, static_cast<size_t>(count), lines)) {
            return false;
        }
    } else {
        input_ended = true;
        if (!partial.empty()) {
            lines.push_back(partial);
        }
    }

    for (const std::string &line : lines) {
        if (line == "/quit") {
            input_ended = true;
            break;
        }
        if (!line.empty() && !queue_line(channel, line)) {
            return false;
        }
    }
    return true;
}

int run(Channel &channel, const std::string &name) {
    queue_line(channel, name);
    std::string input;
    bool logged_in = false;
    bool input_ended = false;
    bool write_closed = false;

    for (;;) {
        short events = POLLIN;
        if (!channel.output.empty()) {
            events |= POLLOUT;
        } else if (input_ended && !write_closed) {
            if (shutdown(channel.fd, SHUT_WR) < 0) {
                console(STDERR_FILENO, "shutdown failed\n");
                return 1;
            }
            write_closed = true;
        }

        const bool read_console = logged_in && !input_ended && channel.output.size() < max_queue / 2;
        pollfd descriptors[] = {
            {channel.fd, events, 0},
            {read_console ? STDIN_FILENO : -1, POLLIN, 0},
        };
        if (poll(descriptors, 2, -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            console(STDERR_FILENO, "poll failed\n");
            return 1;
        }

        const short network = descriptors[0].revents;
        if (network & (POLLIN | POLLHUP)) {
            std::vector<std::string> lines;
            const Receive result = receive(channel, lines);
            if (result == Receive::failed) {
                console(STDERR_FILENO, "receive failed\n");
                return 1;
            }
            for (const std::string &line : lines) {
                if (!console(STDOUT_FILENO, line + '\n')) {
                    return 1;
                }
                if (!logged_in) {
                    if (line != "OK login " + name) {
                        return 1;
                    }
                    logged_in = true;
                    console(STDOUT_FILENO, "Commands: /msg NAME TEXT, /create GROUP, "
                            "/join GROUP, /group GROUP TEXT, /quit\n");
                }
            }
            if (result == Receive::end) {
                if (!write_closed) {
                    console(STDERR_FILENO, "server closed the connection\n");
                    return 1;
                }
                return 0;
            }
        }

        if ((network & (POLLERR | POLLNVAL)) || ((network & POLLOUT) && !flush(channel))) {
            console(STDERR_FILENO, "connection failed\n");
            return 1;
        }
        const short terminal = descriptors[1].revents;
        if ((terminal & (POLLERR | POLLNVAL)) ||
            ((terminal & (POLLIN | POLLHUP)) && !input_lines(channel, input, input_ended))) {
            console(STDERR_FILENO, "input failed or line is too long\n");
            return 1;
        }
    }
}

}

int main(int argc, char **argv) {
    unsigned short port = 0;
    sockaddr_in address{};
    if (argc != 4 || !parse_port(argv[2], port) || !valid_name(argv[3]) ||
        inet_pton(AF_INET, argv[1], &address.sin_addr) != 1) {
        console(STDERR_FILENO, "Usage: ./client IPv4 port login\n");
        return 1;
    }
    address.sin_family = AF_INET;
    address.sin_port = htons(port);

    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        console(STDERR_FILENO, "socket failed\n");
        return 1;
    }
    if (connect(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0 ||
        !nonblocking(fd)) {
        console(STDERR_FILENO, "connection failed\n");
        close(fd);
        return 1;
    }
    Channel channel{fd, {}, {}};
    const int status = run(channel, argv[3]);
    close(fd);
    return status;
}
