#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <cstdio>
#include <cstdint>
#include <string>
#include <cstring>

// ====================================================
// 1. نواة قراءة أقراص PS2 (ISO 9660) وفحص ملفات BIOS
// ====================================================
class PS2Core {
public:
    std::wstring iso_path;
    std::wstring bios_path;
    std::wstring game_title = L"لا توجد لعبة محملة";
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
            MessageBoxW(hwnd, L"يرجى اختيار ملف لعبة PS2 أولاً (ISO / BIN / CHD)!", L"تنبيه", MB_ICONWARNING | MB_RTLREADING);
            return false;
        }

        std::wstring coreExe = GetAppDir() + L"pcsx2-core.exe";
        FILE* checkCore = _wfopen(coreExe.c_str(), L"rb");
        if (!checkCore) {
            std::wstring msg = L"تم التعرف على اللعبة بنجاح:\n" + game_title +
                               L"\n\nلتشغيل الرسوميات ثلاثية الأبعاد، ضع ملف نواة التشغيل (pcsx2-core.exe) بجانب هذا البرنامج.";
            MessageBoxW(hwnd, msg.c_str(), L"جاهز للتشغيل", MB_ICONINFORMATION | MB_RTLREADING);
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

// ====================================================
// 2. واجهة ويندوز الرسومية بدعم كامل للعربية (Unicode)
// ====================================================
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
    std::wstring biosText = L"حالة الـ BIOS: " + (ps2.bios_ready ? ps2.bios_path : L"غير محدد (اختره من قائمة ملف)");
    RECT biosRect = { 40, 120, rect.right - 40, 160 };
    DrawTextW(hdc, biosText.c_str(), -1, &biosRect, DT_RIGHT | DT_RTLREADING | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetTextColor(hdc, ps2.iso_ready ? RGB(80, 220, 120) : RGB(200, 210, 230));
    std::wstring gameText = L"اللعبة الحالية: " + ps2.game_title;
    RECT gameRect = { 40, 170, rect.right - 40, 210 };
    DrawTextW(hdc, gameText.c_str(), -1, &gameRect, DT_RIGHT | DT_RTLREADING | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetTextColor(hdc, RGB(140, 160, 190));
    RECT hintRect = { 40, 250, rect.right - 40, 310 };
    DrawTextW(hdc, L"الوضع المتنقل (Portable) مفعل تلقائياً - يتم حفظ الإعدادات وبطاقات الذاكرة في نفس المجلد.", -1, &hintRect, DT_CENTER | DT_RTLREADING | DT_WORDBREAK);

    DeleteObject(infoFont);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            HMENU menu = CreateMenu();
            HMENU fileMenu = CreatePopupMenu();
            AppendMenuW(fileMenu, MF_STRING, ID_LOAD_ISO,   L"اختيار لعبة PS2 (ISO / BIN)...");
            AppendMenuW(fileMenu, MF_STRING, ID_LOAD_BIOS,  L"تحديد ملف BIOS...");
            AppendMenuW(fileMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(fileMenu, MF_STRING, ID_START_GAME, L"بدء التشغيل (F5)");
            AppendMenuW(menu, MF_POPUP, (UINT_PTR)fileMenu, L"ملف (File)");
            SetMenu(hwnd, menu);

            CreateWindowW(L"BUTTON", L"اختيار لعبة (ISO)", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
                          140, 330, 160, 42, hwnd, (HMENU)ID_LOAD_ISO, NULL, NULL);
            CreateWindowW(L"BUTTON", L"تشغيل اللعبة", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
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
                        MessageBoxW(hwnd, L"ملف BIOS غير صالح (يجب أن يكون بحجم 4MB)!", L"خطأ", MB_ICONERROR | MB_RTLREADING);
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
    wc.hIcon = LoadIconW(hInst, L"IDI_APPICON");
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, L"MyPortablePS2Class", L"My Portable PS2 Emulator",
                                WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME, CW_USEDEFAULT, CW_USEDEFAULT,
                                640, 460, NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, nCmdShow);

    MSG msg{};
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
