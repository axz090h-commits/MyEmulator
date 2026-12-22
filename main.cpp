#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <cstdio>
#include <cstdint>
#include <string>
#include <cstring>

class PS2Core {
public:
    std::wstring iso_path;
    std::wstring bios_path;
    std::wstring game_title = L"\u0644\u0627 \u062A\u0648\u062C\u062F \u0644\u0639\u0628\u0629 \u0645\u062D\u0645\u0644\u0629";
    bool bios_ready = false;
    bool iso_ready = false;

    std::wstring GetAppDir() {
        wchar_t path[MAX_PATH]{};
        GetModuleFileNameW(NULL, path, MAX_PATH);
        std::wstring dir(path);
        size_t pos = dir.find_last_of(L"\\/");
        return (pos != std::wstring::npos) ? dir.substr(0, pos + 1) : L"";
    }

    bool LoadISO(const wchar_t* filename) {
        FILE* file = _wfopen(filename, L"rb");
        if (!file) return false;

        _fseeki64(file, 0x8000, SEEK_SET);
        char sector[2048]{};
        fread(sector, 1, sizeof(sector), file);

        if (std::strncmp(sector + 1, "CD001", 5) != 0) {
            _fseeki64(file, 16LL * 2352 + 16, SEEK_SET);
            fread(sector, 1, sizeof(sector), file);
        }
        fclose(file);

        char volName[33]{};
        std::memcpy(volName, sector + 40, 32);
        for (int i = 31; i >= 0; --i) {
            if (volName[i] == ' ' || volName[i] == '\0') volName[i] = '\0';
            else break;
        }

        iso_path = filename;
        if (std::strlen(volName) > 0) {
            std::string asciiName(volName);
            game_title = std::wstring(asciiName.begin(), asciiName.end());
        } else {
            game_title = L"PS2 Disc Image";
        }
        iso_ready = true;
        return true;
    }

    bool LoadBIOS(const wchar_t* filename) {
        FILE* file = _wfopen(filename, L"rb");
        if (!file) return false;
        _fseeki64(file, 0, SEEK_END);
        long long size = _ftelli64(file);
        fclose(file);

        if (size < 1024 * 1024) return false;

        bios_path = filename;
        bios_ready = true;
        return true;
    }

    bool LaunchEngine(HWND hwnd) {
        if (!iso_ready) {
            MessageBoxW(hwnd,
                L"\u064A\u0631\u062C\u0649 \u0627\u062E\u062A\u064A\u0627\u0631 \u0645\u0644\u0641 \u0644\u0639\u0628\u0629 PS2 \u0623\u0648\u0644\u0627\u064B (ISO / BIN / CHD)",
                L"\u062A\u0646\u0628\u064A\u0647", MB_ICONWARNING | MB_RTLREADING);
            return false;
        }

        std::wstring coreExe = GetAppDir() + L"pcsx2-core.exe";
        FILE* checkCore = _wfopen(coreExe.c_str(), L"rb");
        if (!checkCore) {
            std::wstring msg = L"\u062A\u0645 \u0627\u0644\u062A\u0639\u0631\u0641 \u0639\u0644\u0649 \u0627\u0644\u0644\u0639\u0628\u0629:\n" + game_title +
                               L"\n\n\u0636\u0639 \u0645\u0644\u0641 pcsx2-core.exe \u0628\u062C\u0627\u0646\u0628 \u0627\u0644\u0628\u0631\u0646\u0627\u0645\u062C \u0644\u062A\u0634\u063A\u064A\u0644 \u0627\u0644\u0645\u062D\u0627\u0643\u0627\u0629.";
            MessageBoxW(hwnd, msg.c_str(), L"\u062C\u0627\u0647\u0632 \u0644\u0644\u062A\u0634\u063A\u064A\u0644", MB_ICONINFORMATION | MB_RTLREADING);
            return false;
        }
        fclose(checkCore);

        std::wstring iniPath = GetAppDir() + L"portable.ini";
        FILE* portableFlag = _wfopen(iniPath.c_str(), L"wb");
        if (portableFlag) fclose(portableFlag);

        std::wstring cmd = L"\"" + coreExe + L"\" -fullscreen \"" + iso_path + L"\"";
        STARTUPINFOW si{};
        PROCESS_INFORMATION pi{};
        si.cb = sizeof(si);
        if (CreateProcessW(NULL, &cmd[0], NULL, NULL, FALSE, 0, NULL, GetAppDir().c_str(), &si, &pi)) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            return true;
        }
        return false;
    }
};

PS2Core ps2;
#define ID_LOAD_ISO   301
#define ID_LOAD_BIOS  302
#define ID_START_GAME 303

void DrawDashboard(HDC hdc, RECT rect) {
    HBRUSH bg = CreateSolidBrush(RGB(10, 14, 28));
    FillRect(hdc, &rect, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);

    HFONT titleFont = CreateFontW(34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ARABIC_CHARSET,
                                  OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Segoe UI");
    SelectObject(hdc, titleFont);
    SetTextColor(hdc, RGB(45, 130, 255));
    RECT titleRect = { 20, 30, rect.right - 20, 80 };
    DrawTextW(hdc, L"MY PORTABLE PS2 EMULATOR", -1, &titleRect, DT_CENTER | DT_SINGLELINE);
    DeleteObject(titleFont);

    HFONT infoFont = CreateFontW(20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ARABIC_CHARSET,
                                 OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, VARIABLE_PITCH, L"Segoe UI");
    SelectObject(hdc, infoFont);

    SetTextColor(hdc, ps2.bios_ready ? RGB(80, 220, 120) : RGB(220, 180, 70));
    std::wstring biosStatus = ps2.bios_ready ? ps2.bios_path : L"\u063A\u064A\u0631 \u0645\u062D\u062F\u062F";
    std::wstring biosText = L"\u062D\u0627\u0644\u0629 BIOS: " + biosStatus;
    RECT biosRect = { 40, 120, rect.right - 40, 160 };
    DrawTextW(hdc, biosText.c_str(), -1, &biosRect, DT_RIGHT | DT_RTLREADING | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetTextColor(hdc, ps2.iso_ready ? RGB(80, 220, 120) : RGB(200, 210, 230));
    std::wstring gameText = L"\u0627\u0644\u0644\u0639\u0628\u0629 \u0627\u0644\u062D\u0627\u0644\u064A\u0629: " + ps2.game_title;
    RECT gameRect = { 40, 170, rect.right - 40, 210 };
    DrawTextW(hdc, gameText.c_str(), -1, &gameRect, DT_RIGHT | DT_RTLREADING | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetTextColor(hdc, RGB(140, 160, 190));
    RECT hintRect = { 40, 250, rect.right - 40, 310 };
    DrawTextW(hdc, L"\u0627\u0644\u0648\u0636\u0639 \u0627\u0644\u0645\u062A\u0646\u0642\u0644 (Portable) \u0645\u0641\u0639\u0644 \u062A\u0644\u0642\u0627\u0626\u064A\u0627\u064B", -1, &hintRect, DT_CENTER | DT_RTLREADING | DT_WORDBREAK);

    DeleteObject(infoFont);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            HMENU menu = CreateMenu();
            HMENU fileMenu = CreatePopupMenu();
            AppendMenuW(fileMenu, MF_STRING, ID_LOAD_ISO,   L"\u0627\u062E\u062A\u064A\u0627\u0631 \u0644\u0639\u0628\u0629 PS2 (ISO / BIN)...");
            AppendMenuW(fileMenu, MF_STRING, ID_LOAD_BIOS,  L"\u062A\u062D\u062F\u064A\u062F \u0645\u0644\u0641 BIOS...");
            AppendMenuW(fileMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(fileMenu, MF_STRING, ID_START_GAME, L"\u0628\u062F\u0621 \u0627\u0644\u062A\u0634\u063A\u064A\u0644 (F5)");
            AppendMenuW(menu, MF_POPUP, (UINT_PTR)fileMenu, L"\u0645\u0644\u0641 (File)");
            SetMenu(hwnd, menu);

            CreateWindowW(L"BUTTON", L"\u0627\u062E\u062A\u064A\u0627\u0631 \u0644\u0639\u0628\u0629 (ISO)", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
                          140, 330, 160, 42, hwnd, (HMENU)ID_LOAD_ISO, NULL, NULL);
            CreateWindowW(L"BUTTON", L"\u062A\u0634\u063A\u064A\u0644 \u0627\u0644\u0644\u0639\u0628\u0629", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                          330, 330, 160, 42, hwnd, (HMENU)ID_START_GAME, NULL, NULL);
            break;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == ID_LOAD_ISO) {
                wchar_t file[MAX_PATH] = L"";
                OPENFILENAMEW ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = L"PS2 Disc Images (*.iso;*.bin;*.chd;*.cso)\0*.iso;*.bin;*.chd;*.cso\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = file;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST;
                if (GetOpenFileNameW(&ofn)) {
                    ps2.LoadISO(file);
                    InvalidateRect(hwnd, NULL, TRUE);
                }
            } else if (id == ID_LOAD_BIOS) {
                wchar_t file[MAX_PATH] = L"";
                OPENFILENAMEW ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = L"PS2 BIOS Files (*.bin;*.rom)\0*.bin;*.rom\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = file;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST;
                if (GetOpenFileNameW(&ofn)) {
                    if (!ps2.LoadBIOS(file)) {
                        MessageBoxW(hwnd, L"\u0645\u0644\u0641 BIOS \u063A\u064A\u0631 \u0635\u0627\u0644\u062D!", L"\u062E\u0637\u0623", MB_ICONERROR | MB_RTLREADING);
                    }
                    InvalidateRect(hwnd, NULL, TRUE);
                }
            } else if (id == ID_START_GAME) {
                ps2.LaunchEngine(hwnd);
            }
            break;
        }
        case WM_KEYDOWN:
            if (wParam == VK_F5) ps2.LaunchEngine(hwnd);
            break;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rect;
            GetClientRect(hwnd, &rect);
            DrawDashboard(hdc, rect);
            EndPaint(hwnd, &ps);
            break;
        }
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int nCmdShow) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"MyPortablePS2Class";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, L"MyPortablePS2Class", L"My Portable PS2 Emulator",
                                WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME, CW_USEDEFAULT, CW_USEDEFAULT,
                                640, 460, NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, nCmdShow);


