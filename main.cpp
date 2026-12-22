#include <windows.h>
#include <commdlg.h>
#include <cstdint>
#include <fstream>
#include <vector>
#include <string>
#include <cstring>

// ====================================================
// 1. نواة قراءة أقراص PS2 (ISO 9660) وفحص ملفات BIOS
// ====================================================
class PS2Core {
public:
    std::string iso_path;
    std::string bios_path;
    std::string game_title = "لا توجد لعبة محملة";
    std::string game_id = "---";
    bool bios_ready = false;
    bool iso_ready = false;

    // الحصول على مجلد البرنامج الحالي (لجعل المحاكي متنقل Portable)
    std::string GetAppDir() {
        char path[MAX_PATH];
        GetModuleFileNameA(NULL, path, MAX_PATH);
        std::string dir(path);
        size_t pos = dir.find_last_of("\\/");
        return (pos != std::string::npos) ? dir.substr(0, pos + 1) : "";
    }

    // قراءة معلومات لعبة PS2 من ملف ISO مباشرة
    bool LoadISO(const char* filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) return false;

        // فحص قطاع النظام في معيار ISO9660 (القطاع 16 = 0x8000)
        file.seekg(0x8000, std::ios::beg);
        char sector[2048]{};
        file.read(sector, sizeof(sector));

        if (std::strncmp(sector + 1, "CD001", 5) != 0) {
            // قد يكون ملف BIN بقطاع 2352 بايت
            file.seekg(16 * 2352 + 16, std::ios::beg);
            file.read(sector, sizeof(sector));
        }

        // استخراج اسم القرص الداخلي (Volume Identifier)
        char volName[33]{};
        std::memcpy(volName, sector + 40, 32);
        for (int i = 31; i >= 0; --i) {
            if (volName[i] == ' ' || volName[i] == '\0') volName[i] = '\0';
            else break;
        }

        iso_path = filename;
        game_title = (std::strlen(volName) > 0) ? volName : "PS2 Disc Image";
        iso_ready = true;
        return true;
    }

    bool LoadBIOS(const char* filename) {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return false;
        std::streamsize size = file.tellg();
        // ملفات BIOS الخاصة بـ PS2 حجمها القياسي 4 ميجابايت
        if (size < 1024 * 1024) return false;

        bios_path = filename;
        bios_ready = true;
        return true;
    }

    // تشغيل المحرك التنفيذي المرافق (pcsx2-core.exe) في الوضع المتنقل
    bool LaunchEngine(HWND hwnd) {
        if (!iso_ready) {
            MessageBoxA(hwnd, "يرجى اختيار ملف لعبة PS2 أولاً (ISO / BIN / CHD)!", "تنبيه", MB_ICONWARNING);
            return false;
        }

        std::string coreExe = GetAppDir() + "pcsx2-core.exe";
        std::ifstream checkCore(coreExe);
        if (!checkCore.good()) {
            std::string msg = "تم التعرف على اللعبة بنجاح:\n" + game_title +
                              "\n\nلتشغيل الرسوميات ثلاثية الأبعاد، ضع ملف نواة التشغيل (pcsx2-core.exe) بجانب هذا البرنامج.";
            MessageBoxA(hwnd, msg.c_str(), "جاهز للتشغيل", MB_ICONINFORMATION);
            return false;
        }

        // إنشاء ملف portable.ini تلقائيًا لحفظ الإعدادات في نفس المجلد
        std::ofstream portableFlag(GetAppDir() + "portable.ini");
        portableFlag.close();

        std::string cmd = "\"" + coreExe + "\" -fullscreen \"" + iso_path + "\"";
        STARTUPINFOA si{};
        PROCESS_INFORMATION pi{};
        si.cb = sizeof(si);
        if (CreateProcessA(NULL, const_cast<char*>(cmd.c_str()), NULL, NULL, FALSE, 0, NULL, GetAppDir().c_str(), &si, &pi)) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            return true;
        }
        return false;
    }
};

// ====================================================
// 2. واجهة ويندوز الرسومية (Win32 GUI)
// ====================================================
PS2Core ps2;
#define ID_LOAD_ISO   301
#define ID_LOAD_BIOS  302
#define ID_START_GAME 303

void DrawDashboard(HDC hdc, RECT rect) {
    // خلفية داكنة بأسلوب بلايستيشن 2 الكلاسيكي
    HBRUSH bg = CreateSolidBrush(RGB(10, 14, 28));
    FillRect(hdc, &rect, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);

    // العنوان الرئيسي
    HFONT titleFont = CreateFontA(34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, VARIABLE_PITCH, "Segoe UI");
    SelectObject(hdc, titleFont);
    SetTextColor(hdc, RGB(45, 130, 255));
    RECT titleRect = { 20, 30, rect.right - 20, 80 };
    DrawTextA(hdc, "MY PORTABLE PS2 EMULATOR", -1, &titleRect, DT_CENTER | DT_SINGLELINE);
    DeleteObject(titleFont);

    // صندوق حالة النظام
    HFONT infoFont = CreateFontA(20, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_OUTLINE_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, VARIABLE_PITCH, "Segoe UI");
    SelectObject(hdc, infoFont);

    SetTextColor(hdc, ps2.bios_ready ? RGB(80, 220, 120) : RGB(220, 180, 70));
    std::string biosText = "حالة الـ BIOS: " + (ps2.bios_ready ? ps2.bios_path : "غير محدد (اختره من قائمة ملف)");
    RECT biosRect = { 40, 120, rect.right - 40, 160 };
    DrawTextA(hdc, biosText.c_str(), -1, &biosRect, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetTextColor(hdc, ps2.iso_ready ? RGB(80, 220, 120) : RGB(200, 210, 230));
    std::string gameText = "اللعبة الحالية: " + ps2.game_title;
    RECT gameRect = { 40, 170, rect.right - 40, 210 };
    DrawTextA(hdc, gameText.c_str(), -1, &gameRect, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

    SetTextColor(hdc, RGB(140, 160, 190));
    RECT hintRect = { 40, 250, rect.right - 40, 310 };
    DrawTextA(hdc, "الوضع المتنقل (Portable) مفعل تلقائياً - يتم حفظ الإعدادات وبطاقات الذاكرة في نفس المجلد.", -1, &hintRect, DT_CENTER | DT_WORDBREAK);

    DeleteObject(infoFont);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            HMENU menu = CreateMenu();
            HMENU fileMenu = CreatePopupMenu();
            AppendMenuA(fileMenu, MF_STRING, ID_LOAD_ISO,   "اختيار لعبة PS2 (ISO / BIN)...");
            AppendMenuA(fileMenu, MF_STRING, ID_LOAD_BIOS,  "تحديد ملف BIOS...");
            AppendMenuA(fileMenu, MF_SEPARATOR, 0, NULL);
            AppendMenuA(fileMenu, MF_STRING, ID_START_GAME, "بدء التشغيل (F5)");
            AppendMenuA(menu, MF_POPUP, (UINT_PTR)fileMenu, "ملف (File)");
            SetMenu(hwnd, menu);

            CreateWindowA("BUTTON", "اختيار لعبة (ISO)", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
                          140, 330, 160, 42, hwnd, (HMENU)ID_LOAD_ISO, NULL, NULL);
            CreateWindowA("BUTTON", "تشغيل اللعبة", WS_TABSTOP | WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                          330, 330, 160, 42, hwnd, (HMENU)ID_START_GAME, NULL, NULL);
            break;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == ID_LOAD_ISO) {
                char file[MAX_PATH] = "";
                OPENFILENAMEA ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = "PS2 Disc Images (*.iso;*.bin;*.chd;*.cso)\0*.iso;*.bin;*.chd;*.cso\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = file;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST;
                if (GetOpenFileNameA(&ofn)) {
                    ps2.LoadISO(file);
                    InvalidateRect(hwnd, NULL, TRUE);
                }
            } else if (id == ID_LOAD_BIOS) {
                char file[MAX_PATH] = "";
                OPENFILENAMEA ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hwnd;
                ofn.lpstrFilter = "PS2 BIOS Files (*.bin;*.rom)\0*.bin;*.rom\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = file;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST;
                if (GetOpenFileNameA(&ofn)) {
                    if (!ps2.LoadBIOS(file)) {
                        MessageBoxA(hwnd, "ملف BIOS غير صالح (يجب أن يكون بحجم 4MB)!", "خطأ", MB_ICONERROR);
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
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    WNDCLASSA wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "MyPortablePS2Class";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIconA(hInst, "IDI_APPICON");
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowExA(0, "MyPortablePS2Class", "My Portable PS2 Emulator",
                                WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME, CW_USEDEFAULT, CW_USEDEFAULT,
                                640, 460, NULL, NULL, hInst, NULL);
    ShowWindow(hwnd, nCmdShow);

    MSG msg{};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
