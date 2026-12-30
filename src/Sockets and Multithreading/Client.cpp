#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string>
#include <thread>
#include <mutex>
#include <queue>
#include <commctrl.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")

#define IDC_CHAT 101
#define IDC_INPUT 102
#define IDC_SEND 103
#define IDC_NAME 104

SOCKET clientSocket = INVALID_SOCKET;
HWND hChat, hInput, hName, hLabel1;
HFONT hFont;
WNDPROC OldEditProc;
static HWND hBtn; 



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

constexpr UINT NEW_LINE = WM_APP + 1;
std::mutex inboxLock;
std::queue<std::string> inbox;
void ReceiveMessages(HWND window) {
    std::string pending;
    char buffer[4096];
    int n;
    while ((n = recv(clientSocket, buffer, sizeof(buffer), 0)) > 0) {
        for (int i=0; i<n; ++i) {
            if (buffer[i]) {
                if (pending.size() >= 4096) return;
                pending.push_back(buffer[i]);
            } else {
                std::lock_guard<std::mutex> lock(inboxLock);
                inbox.push(pending + "\r\n");
                pending.clear();
                PostMessageA(window, NEW_LINE, 0, 0);
            }
        }
    }
}
void SendMessageGUI() {
    if (clientSocket == INVALID_SOCKET) return;

    char msg[1024]{}, name[100]{};
    GetWindowTextA(hInput, msg, sizeof(msg));
    GetWindowTextA(hName, name, sizeof(name));

    if (strlen(msg) > 0 && strlen(name) > 0) {
        std::string full = std::string(name) + ": " + msg;
        if (!sendFrame(clientSocket, full)) { MessageBoxA(hChat,"Connection lost.","Chat",MB_ICONERROR); return; }
        SetWindowTextA(hInput, "");
        SetFocus(hInput);
    }
}

LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        SendMessageGUI();
        return 0;
    }
    return CallWindowProc(OldEditProc, hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case NEW_LINE: {
        std::lock_guard<std::mutex> lock(inboxLock);
        while (!inbox.empty()) {
            int end = GetWindowTextLengthA(hChat);
            SendMessageA(hChat, EM_SETSEL, end, end);
            SendMessageA(hChat, EM_REPLACESEL, FALSE, (LPARAM)inbox.front().c_str());
            inbox.pop();
        }
        return 0;
    }
    case WM_CREATE:
        {
            hFont = CreateFontA(18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,
                                DEFAULT_PITCH|FF_DONTCARE,"Segoe UI");

            hLabel1 = CreateWindowA("STATIC", "Username:", WS_CHILD | WS_VISIBLE,
                                    20, 15, 80, 20, hwnd, NULL, NULL, NULL);
            hName = CreateWindowA("EDIT", "User", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                  105, 12, 120, 25, hwnd, (HMENU)IDC_NAME, NULL, NULL);

            hChat = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE |
                                  ES_AUTOVSCROLL | WS_VSCROLL | ES_READONLY, 20, 50, 445, 220,
                                  hwnd, (HMENU)IDC_CHAT, NULL, NULL);

            hInput = CreateWindowA("EDIT", "", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                   20, 285, 345, 30, hwnd, (HMENU)IDC_INPUT, NULL, NULL);

            hBtn = CreateWindowA("BUTTON", "SEND", WS_CHILD | WS_VISIBLE | BS_FLAT,
                                 375, 285, 90, 30, hwnd, (HMENU)IDC_SEND, NULL, NULL);

            SendMessage(hLabel1, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hName, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hChat, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hInput, WM_SETFONT, (WPARAM)hFont, TRUE);
            SendMessage(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);

            OldEditProc = (WNDPROC)SetWindowLongPtr(hInput, GWLP_WNDPROC, (LONG_PTR)EditProc);
            SetFocus(hInput);
        }
        break;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_SEND) SendMessageGUI();
        break;

    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(240,240,240));
        SetBkColor(hdc, RGB(45,45,48));
        static HBRUSH hBrushEdit = CreateSolidBrush(RGB(45,45,48));
        return (INT_PTR)hBrushEdit;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(200,200,200));
        SetBkColor(hdc, RGB(30,30,30));
        static HBRUSH hBrushStatic = CreateSolidBrush(RGB(30,30,30));
        return (INT_PTR)hBrushStatic;
    }

    case WM_DESTROY:

        DeleteObject(hFont);
        if (clientSocket != INVALID_SOCKET) { shutdown(clientSocket, SD_BOTH); }

        PostQuitMessage(0);
        break;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    WSADATA ws;
    WSAStartup(MAKEWORD(2,2), &ws);

    clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(54000);

    server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(clientSocket, (sockaddr*)&server, sizeof(server)) == SOCKET_ERROR) {
        MessageBoxA(NULL, "Start the local chat server first.", "Connection Error", MB_ICONERROR);
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    WNDCLASSA wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInst;
    wc.hbrBackground = CreateSolidBrush(RGB(30,30,30));
    wc.lpszClassName = "ChatGUI";
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowA("ChatGUI", "Modern Socket Chat", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                              400, 250, 500, 380, NULL, NULL, hInst, NULL);
    SetWindowTextA(hChat, "--- System: Connected to server ---\r\n");
    ShowWindow(hwnd, nCmdShow);

    std::thread receiver(ReceiveMessages, hwnd);
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }
    shutdown(clientSocket, SD_BOTH);
    receiver.join();
    closesocket(clientSocket);
    WSACleanup();
    return 0;
}
