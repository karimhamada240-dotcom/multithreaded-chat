#include <windows.h>
#include <vector>
#include <string>

std::vector<std::string> messages;
HANDLE mutex;
HWND hwndA, hwndB;
std::string nameA = "User A";
std::string nameB = "User B";
HFONT hFont; 


const COLORREF COL_BG_DARK = RGB(18, 18, 18);       
const COLORREF COL_BUBBLE_ME = RGB(5, 70, 64);      
const COLORREF COL_BUBBLE_OTHER = RGB(38, 45, 49);  
const COLORREF COL_TEXT_WHITE = RGB(225, 225, 225); 
const COLORREF COL_EDIT_BG = RGB(42, 42, 42);       

HBRUSH hBrushEdit; 

HFONT CreateModernFont() {
    return CreateFont(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, 
        DEFAULT_PITCH | FF_SWISS, "Segoe UI");
}


HWND hNameEdit;
struct NameInputData { std::string *target; };

LRESULT CALLBACK NameWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static NameInputData *data;
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCT *cs = (CREATESTRUCT *) lParam;
            data = (NameInputData *) cs->lpCreateParams;
            
            hNameEdit = CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "",
                                    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                    20, 20, 200, 30, hwnd, NULL, NULL, NULL);
            SendMessage(hNameEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

            HWND btn = CreateWindow("BUTTON", "OK",
                        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                        230, 20, 50, 30, hwnd, (HMENU)1, NULL, NULL);
            SendMessage(btn, WM_SETFONT, (WPARAM)hFont, TRUE);

            SetFocus(hNameEdit);
            break;
        }
        case WM_COMMAND:
            if (LOWORD(wParam) == 1) { 
                char buffer[50];
                GetWindowText(hNameEdit, buffer, 50);
                if (strlen(buffer) > 0 && data) *(data->target) = buffer;
                DestroyWindow(hwnd);
            }
            break;
        default: return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

void AskUserName(HINSTANCE hInst, std::string &targetName, const char *title) {
    NameInputData data;
    data.target = &targetName;

    WNDCLASS wc = {};
    wc.lpfnWndProc = NameWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "NameWindowClass";
    wc.hbrBackground = (HBRUSH)GetStockObject(LTGRAY_BRUSH); 
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wc);

    HWND hwnd = CreateWindowEx(0, "NameWindowClass", title,
                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                            CW_USEDEFAULT, CW_USEDEFAULT, 320, 100, NULL, NULL, hInst, &data);

    RECT rc; GetWindowRect(hwnd, &rc);
    int xPos = (GetSystemMetrics(SM_CXSCREEN) - rc.right) / 2;
    int yPos = (GetSystemMetrics(SM_CYSCREEN) - rc.bottom) / 2;
    SetWindowPos(hwnd, 0, xPos, yPos, 0, 0, SWP_NOZORDER | SWP_NOSIZE);

    MSG msg;
    while (IsWindow(hwnd) && GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

void AddMessage(const std::string &msg) {
    WaitForSingleObject(mutex, INFINITE);
    messages.push_back(msg);
    if (messages.size() > 50) messages.erase(messages.begin());
    ReleaseMutex(mutex);

    InvalidateRect(hwndA, NULL, TRUE);
    InvalidateRect(hwndB, NULL, TRUE);
}

void DrawMessages(HWND hwnd, HDC hdc) {
    RECT rc;
    GetClientRect(hwnd, &rc);

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBitmap = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
    SelectObject(memDC, memBitmap);

    HBRUSH bg = CreateSolidBrush(COL_BG_DARK);
    FillRect(memDC, &rc, bg);
    DeleteObject(bg);

    SelectObject(memDC, hFont);
    int y = 10;
    
    char winTitle[100];
    GetWindowText(hwnd, winTitle, 100);
    std::string currentTitle = winTitle;

    for (auto &msg: messages) {
        bool isMe = false;
        size_t colonPos = msg.find(':');
        if (colonPos != std::string::npos) {
            std::string sender = msg.substr(0, colonPos);
            if (currentTitle.find(sender) != std::string::npos) isMe = true;
        }

        COLORREF bubbleColor = isMe ? COL_BUBBLE_ME : COL_BUBBLE_OTHER;
        HBRUSH bubbleBrush = CreateSolidBrush(bubbleColor);
        
        RECT bubble = {10, y, rc.right - 20, y + 30};
        FillRect(memDC, &bubble, bubbleBrush);
        
        DeleteObject(bubbleBrush);

        SetBkMode(memDC, TRANSPARENT);
        SetTextColor(memDC, COL_TEXT_WHITE); 
        RECT textRect = {bubble.left + 10, bubble.top, bubble.right - 10, bubble.bottom};
        DrawText(memDC, msg.c_str(), -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        y += 35;
    }

    BitBlt(hdc, 0, 0, rc.right, rc.bottom, memDC, 0, 0, SRCCOPY);

    DeleteObject(memBitmap);
    DeleteDC(memDC);
}

LRESULT CALLBACK ChatWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static HWND hEdit, hBtn;

    switch (msg) {
        case WM_CREATE: {
            RECT rc; GetClientRect(hwnd, &rc);
            int inputHeight = 40;
            int btnWidth = 80;

            hEdit = CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "",
                                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                10, rc.bottom - inputHeight - 10, rc.right - btnWidth - 30, inputHeight, 
                                hwnd, (HMENU) 2, NULL, NULL);
            SendMessage(hEdit, WM_SETFONT, (WPARAM)hFont, TRUE);

            hBtn = CreateWindow("BUTTON", "Send",
                        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                        rc.right - btnWidth - 10, rc.bottom - inputHeight - 10, btnWidth, inputHeight, 
                        hwnd, (HMENU)1, NULL, NULL);
            SendMessage(hBtn, WM_SETFONT, (WPARAM)hFont, TRUE);

            SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)hEdit);
            break;
        }

        case WM_CTLCOLOREDIT: {
            HDC hdcEdit = (HDC)wParam;
            SetTextColor(hdcEdit, COL_TEXT_WHITE);
            SetBkColor(hdcEdit, COL_EDIT_BG);
            return (LRESULT)hBrushEdit;
        }

        case WM_SIZE: {
            RECT rc; GetClientRect(hwnd, &rc);
            int inputHeight = 30;
            int btnWidth = 80;
            HWND hEdit = (HWND)GetWindowLongPtr(hwnd, GWLP_USERDATA);
            HWND hBtn = GetDlgItem(hwnd, 1);
            
            SetWindowPos(hEdit, NULL, 10, rc.bottom - inputHeight - 10, rc.right - btnWidth - 30, inputHeight, SWP_NOZORDER);
            SetWindowPos(hBtn, NULL, rc.right - btnWidth - 10, rc.bottom - inputHeight - 10, btnWidth, inputHeight, SWP_NOZORDER);
            break;
        }

        case WM_COMMAND:
            if (LOWORD(wParam) == 1) { 
                HWND hEdit = (HWND) GetWindowLongPtr(hwnd, GWLP_USERDATA);
                char buffer[256];
                GetWindowText(hEdit, buffer, 256);
                if (strlen(buffer) > 0) {
                    std::string sender = (hwnd == hwndA) ? nameA : nameB;
                    AddMessage(sender + ": " + buffer);
                    SetWindowText(hEdit, "");
                    SetFocus(hEdit); 
                }
            }
            break;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            DrawMessages(hwnd, hdc);
            EndPaint(hwnd, &ps);
            break;
        }
        
        case WM_ERASEBKGND:
            return 1;

        case WM_DESTROY:
            PostQuitMessage(0);
            break;

        default: return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    mutex = CreateMutex(NULL, FALSE, NULL);
    hFont = CreateModernFont();
    hBrushEdit = CreateSolidBrush(COL_EDIT_BG);

    AskUserName(hInst, nameA, "Enter User A Name");
    AskUserName(hInst, nameB, "Enter User B Name");

    WNDCLASS wc = {};
    wc.lpfnWndProc = ChatWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "ChatWindowClass";
    wc.hbrBackground = CreateSolidBrush(COL_BG_DARK); 
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClass(&wc);

    hwndA = CreateWindowEx(0, "ChatWindowClass", ("Chat - " + nameA).c_str(),
                        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 400, 500,
                        NULL, NULL, hInst, NULL);

    hwndB = CreateWindowEx(0, "ChatWindowClass", ("Chat - " + nameB).c_str(),
                        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 520, 100, 400, 500,
                        NULL, NULL, hInst, NULL);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            HWND hFocus = GetFocus();
            HWND hParent = GetParent(hFocus);
            if (hParent == hwndA || hParent == hwndB) {
                SendMessage(hParent, WM_COMMAND, 1, 0); 
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    DeleteObject(hBrushEdit);
    DeleteObject(hFont);
    CloseHandle(mutex);
    return 0;
}
