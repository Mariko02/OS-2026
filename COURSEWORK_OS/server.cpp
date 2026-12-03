#include "chat.hpp"

namespace {

struct Client {
    Channel channel;
    std::string login;
    bool input_ended = false;
    bool disconnected = false;
};

struct Room {
    std::string name;
    std::vector<int> members;
};

struct Chat {
    std::vector<Client> clients;
    std::vector<Room> rooms;
};

std::string word(const std::string &line, size_t &pos) {
    const size_t start = pos;
    while (pos < line.size() && line[pos] != ' ') {
        ++pos;
    }
    const size_t end = pos;
    while (pos < line.size() && line[pos] == ' ') {
        ++pos;
    }
    return line.substr(start, end - start);
}

bool has_member(const Room &room, int fd) {
    for (int member : room.members) {
        if (member == fd) {
            return true;
        }
    }
    return false;
}

Client *find_client(Chat &chat, const std::string &login) {
    for (Client &client : chat.clients) {
        if (!client.disconnected && !client.input_ended && !client.login.empty() &&
            client.login == login) {
            return &client;
        }
    }
    return nullptr;
}

Room *find_room(Chat &chat, const std::string &name) {
    for (Room &room : chat.rooms) {
        if (room.name == name) {
            return &room;
        }
    }
    return nullptr;
}

void reply(Client &client, const std::string &line) {
    if (!queue_line(client.channel, line)) {
        client.disconnected = true;
    }
}

bool valid_line(const std::string &line) {
    for (unsigned char ch : line) {
        if (ch < 32 || ch == 127) {
            return false;
        }
    }
    return true;
}

void login(Chat &chat, Client &client, const std::string &name) {
    if (!valid_name(name)) {
        reply(client, "ERR invalid login");
    } else if (find_client(chat, name)) {
        reply(client, "ERR login already in use");
    } else {
        client.login = name;
        reply(client, "OK login " + name);
    }
    if (client.login.empty()) {
        client.input_ended = true;
    }
}

void handle_line(Chat &chat, Client &client, const std::string &line) {
    if (!valid_line(line)) {
        reply(client, "ERR invalid characters");
        return;
    }
    if (client.login.empty()) {
        login(chat, client, line);
        return;
    }

    size_t pos = 0;
    const std::string command = word(line, pos);
    const std::string target = word(line, pos);
    const std::string message = line.substr(pos);

    if (command == "/msg" || command == "/group") {
        if (!valid_name(target) || message.empty() || message.size() > max_message) {
            reply(client, "ERR expected target and message (1-4000 bytes)");
            return;
        }
        if (command == "/msg") {
            Client *destination = find_client(chat, target);
            if (!destination) {
                reply(client, "ERR user is offline");
                return;
            }
            reply(*destination, "FROM " + client.login + " " + message);
            if (destination->disconnected) {
                reply(client, "ERR user is offline");
            } else {
                reply(client, "OK sent " + target);
            }
            return;
        }

        const Room *room = find_room(chat, target);
        if (!room || !has_member(*room, client.channel.fd)) {
            reply(client, "ERR join the group first");
            return;
        }
        const std::string delivery = "GROUP " + target + " " + client.login + " " + message;
        for (Client &destination : chat.clients) {
            if (!destination.disconnected && !destination.input_ended &&
                has_member(*room, destination.channel.fd)) {
                reply(destination, delivery);
            }
        }
        return;
    }

    if (command == "/create" || command == "/join") {
        if (!valid_name(target) || !message.empty()) {
            reply(client, "ERR expected a group name");
            return;
        }
        Room *room = find_room(chat, target);
        if (command == "/create") {
            if (room) {
                reply(client, "ERR group already exists");
            } else {
                chat.rooms.push_back({target, {client.channel.fd}});
                reply(client, "OK created " + target);
            }
        } else if (!room) {
            reply(client, "ERR group does not exist");
        } else {
            if (!has_member(*room, client.channel.fd)) {
                room->members.push_back(client.channel.fd);
            }
            reply(client, "OK joined " + target);
        }
        return;
    }

    if (!line.empty()) {
        reply(client, "ERR commands: /msg /create /join /group");
    }
}

void process(Chat &chat, Client &client, short events) {
    if (client.disconnected || (events & (POLLERR | POLLNVAL))) {
        client.disconnected = true;
        return;
    }
    if (!client.input_ended && (events & (POLLIN | POLLHUP))) {
        std::vector<std::string> lines;
        const Receive result = receive(client.channel, lines);
        if (result == Receive::failed) {
            client.disconnected = true;
            return;
        }
        for (const std::string &line : lines) {
            handle_line(chat, client, line);
            if (client.input_ended || client.disconnected) {
                break;
            }
        }
        client.input_ended = client.input_ended || result == Receive::end;
    }
    if (!client.disconnected && (events & (POLLOUT | POLLHUP))) {
        client.disconnected = !flush(client.channel);
    }
}

void remove_disconnected(Chat &chat) {
    for (size_t i = 0; i < chat.clients.size();) {
        const Client &client = chat.clients[i];
        if (!client.disconnected && !(client.input_ended && client.channel.output.empty())) {
            ++i;
            continue;
        }
        const int fd = client.channel.fd;
        close(fd);
        chat.clients.erase(chat.clients.begin() + i);
        for (size_t room_index = 0; room_index < chat.rooms.size();) {
            auto &members = chat.rooms[room_index].members;
            for (size_t member = 0; member < members.size(); ++member) {
                if (members[member] == fd) {
                    members.erase(members.begin() + member);
                    break;
                }
            }
            if (members.empty()) {
                chat.rooms.erase(chat.rooms.begin() + room_index);
            } else {
                ++room_index;
            }
        }
    }
}

int run(int listener) {
    Chat chat;
    for (;;) {
        std::vector<pollfd> descriptors{{listener, POLLIN, 0}};
        for (const Client &client : chat.clients) {
            short events = client.input_ended ? 0 : POLLIN;
            if (!client.channel.output.empty()) {
                events |= POLLOUT;
            }
            descriptors.push_back({client.channel.fd, events, 0});
        }
        if (poll(descriptors.data(), descriptors.size(), -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            console(STDERR_FILENO, "poll failed\n");
            break;
        }
        if (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            console(STDERR_FILENO, "listening socket failed\n");
            break;
        }
        for (size_t i = 0; i < chat.clients.size(); ++i) {
            process(chat, chat.clients[i], descriptors[i + 1].revents);
        }
        remove_disconnected(chat);

        if (descriptors[0].revents & POLLIN) {
            const int fd = accept(listener, nullptr, nullptr);
            if (fd >= 0) {
                if (chat.clients.size() >= 128 || !nonblocking(fd)) {
                    close(fd);
                } else {
                    chat.clients.push_back({{fd, {}, {}}, {}});
                }
            }
        }
    }
    for (const Client &client : chat.clients) {
        close(client.channel.fd);
    }
    return 1;
}

}

int main(int argc, char **argv) {
    unsigned short port = 5555;
    if (argc > 2 || (argc == 2 && !parse_port(argv[1], port))) {
        console(STDERR_FILENO, "Usage: ./server [port]\n");
        return 1;
    }
    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) {
        console(STDERR_FILENO, "socket failed\n");
        return 1;
    }

    const int reuse = 1;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0 ||
        bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0 ||
        listen(listener, 32) < 0 || !nonblocking(listener)) {
        console(STDERR_FILENO, "could not listen on this port\n");
        close(listener);
        return 1;
    }
    console(STDOUT_FILENO, "Listening on port " + std::to_string(port) + "\n");
    const int status = run(listener);
    close(listener);
    return status;
}
