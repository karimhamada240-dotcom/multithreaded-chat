#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <string>
#include <algorithm>

#pragma comment(lib, "ws2_32.lib")

using namespace std;

vector<SOCKET> clients;
mutex clientsMutex;


// TCP may split a message or deliver several at once. Frames end with a NUL.
bool sendFrame(SOCKET socket, const std::string& text) {
    const char* cursor = text.c_str();
    int left = static_cast<int>(text.size()) + 1;
    while (left > 0) {
        int n = send(socket, cursor, left, 0);
        if (n <= 0) return false;
        cursor += n;
        left -= n;
    }
    return true;
}

void Broadcast(const string& msg) {
    lock_guard<mutex> lock(clientsMutex);
    for (SOCKET c : clients) {
        if (!sendFrame(c, msg)) shutdown(c, SD_BOTH);
    }
}

void HandleClient(SOCKET client) {
    char buffer[4096];
    string message;
    int bytes;
    bool valid = true;
    while (valid && (bytes = recv(client, buffer, sizeof(buffer), 0)) > 0) {
        for (int i = 0; i < bytes; ++i) {
            if (!buffer[i]) {
                if (!message.empty()) Broadcast(message);
                message.clear();
            } else if (message.size() < 4096) {
                message.push_back(buffer[i]);
            } else { valid = false; break; }
        }
    }
    lock_guard<mutex> lock(clientsMutex);
    closesocket(client);
    clients.erase(
        remove(clients.begin(), clients.end(), client),
        clients.end()
    );
    cout << "[Log] Client disconnected. Total: " << clients.size() << endl;
}

int main() {
    WSADATA ws;
    WSAStartup(MAKEWORD(2, 2), &ws);

    SOCKET server = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in hint{};
    hint.sin_family = AF_INET;
    hint.sin_port = htons(54000);
    hint.sin_addr.s_addr = htonl(INADDR_LOOPBACK); 

    if (bind(server, (sockaddr*)&hint, sizeof(hint)) == SOCKET_ERROR) {
        cout << "Bind failed!" << endl;
        return 1;
    }

    listen(server, SOMAXCONN);

    cout << "Server started on port 54000...\n";
    cout << "Listening on localhost" << endl;

    while (true) {
        SOCKET client = accept(server, nullptr, nullptr);
        if (client != INVALID_SOCKET) {
            {
                lock_guard<mutex> lock(clientsMutex);
                clients.push_back(client);
                cout << "[Log] New client connected. Total: " << clients.size() << endl;
            }
            thread(HandleClient, client).detach();
        }
    }

    closesocket(server);
    WSACleanup();
    return 0;
}
