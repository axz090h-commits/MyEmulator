#include <windows.h>
#include <commdlg.h>
#include <cstdint>
#include <fstream>
#include <vector>
#include <cstring>
#include <string>

// ====================================================
// 1. نواة هاردوير Game Boy (Sharp LR35902 CPU + PPU)
// ====================================================
class GameBoyEmulator {
public:
    uint8_t memory[0x10000]{};         // ذاكرة 64KB
    std::vector<uint8_t> rom;          // ذاكرة الكارتريدج (اللعبة)
    uint32_t framebuffer[160 * 144]{}; // شاشة 160x144 ملونة

    // مسجلات المعالج (Registers)
    struct Registers {
        union { struct { uint8_t f, a; }; uint16_t af; };
        union { struct { uint8_t c, b; }; uint16_t bc; };
        union { struct { uint8_t e, d; }; uint16_t de; };
        union { struct { uint8_t l, h; }; uint16_t hl; };
        uint16_t sp = 0xFFFE;
        uint16_t pc = 0x0100;
    } reg{};

    bool ime = false;            // تفعيل المقاطعات
    bool halted = false;
    uint8_t joypad_state = 0xFF; // حالة الأزرار (1 = غير مضغوط)
    int scanline_counter = 456;
    bool rom_loaded = false;
    std::string current_rom_path;

    // لوحة الألوان الكلاسيكية (أخضر Game Boy الأصلي)
    const uint32_t palette[4] = {
        0xFFE0F8D0, // أبيض مخضر فاتح
        0xFF88C070, // أخضر فاتح
        0xFF346856, // أخضر داكن
        0xFF081820  // أسود مخضر
    };

    GameBoyEmulator() { Reset(); }

    void Reset() {
        std::memset(memory, 0, sizeof(memory));
        std::memset(framebuffer, 0, sizeof(framebuffer));
        reg.af = 0x01B0; reg.bc = 0x0013; reg.de = 0x00D8; reg.hl = 0x014D;
        reg.sp = 0xFFFE; reg.pc = 0x0100;
        memory[0xFF40] = 0x91; // LCDC مفعل
        memory[0xFF47] = 0xFC; // لوحة ألوان الخلفية
        memory[0xFF48] = 0xFF;
        memory[0xFF49] = 0xFF;
        ime = false; halted = false;
        scanline_counter = 456;
    }

    bool LoadROM(const char* filename) {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return false;
        std::streamsize size = file.tellg();
        if (size < 0x150) return false;
        file.seekg(0, std::ios::beg);
        rom.resize(size);
        file.read(reinterpret_cast<char*>(rom.data()), size);
        file.close();

        Reset();
        size_t copy_size = (rom.size() > 0x8000) ? 0x8000 : rom.size();
        std::memcpy(memory, rom.data(), copy_size);
        current_rom_path = filename;
        rom_loaded = true;
        return true;
    }

    // حفظ واسترجاع التقدم في ملف .sav بجانب الـ EXE (متنقل)
    std::string GetSavePath() {
        char exePath[MAX_PATH];
        GetModuleFileNameA(NULL, exePath, MAX_PATH);
        std::string dir(exePath);
        size_t pos = dir.find_last_of("\\/");
        dir = (pos != std::string::npos) ? dir.substr(0, pos + 1) : "";
        return dir + "quicksave.sav";
    }

    bool SaveState() {
        if (!rom_loaded) return false;
        std::ofstream out(GetSavePath(), std::ios::binary);
        if (!out.is_open()) return false;
        out.write(reinterpret_cast<char*>(memory), sizeof(memory));
        out.write(reinterpret_cast<char*>(&reg), sizeof(reg));
        out.write(reinterpret_cast<char*>(&ime), sizeof(ime));
        out.write(reinterpret_cast<char*>(&halted), sizeof(halted));
        out.write(reinterpret_cast<char*>(&scanline_counter), sizeof(scanline_counter));
        return true;
    }

    bool LoadState() {
        if (!rom_loaded) return false;
        std::ifstream in(GetSavePath(), std::ios::binary);
        if (!in.is_open()) return false;
        in.read(reinterpret_cast<char*>(memory), sizeof(memory));
        in.read(reinterpret_cast<char*>(&reg), sizeof(reg));
        in.read(reinterpret_cast<char*>(&ime), sizeof(ime));
        in.read(reinterpret_cast<char*>(&halted), sizeof(halted));
        in.read(reinterpret_cast<char*>(&scanline_counter), sizeof(scanline_counter));
        return true;
    }

    uint8_t Read8(uint16_t addr) {
        if (addr == 0xFF00) {
            uint8_t req = memory[0xFF00];
            uint8_t res = 0xCF;
            if (!(req & 0x10)) res &= (joypad_state & 0x0F) | 0xF0;
            if (!(req & 0x20)) res &= ((joypad_state >> 4) & 0x0F) | 0xF0;
            return res;
        }
        return memory[addr];
    }

    void Write8(uint16_t addr, uint8_t val) {
        if (addr < 0x8000) {
            if (addr >= 0x2000 && addr < 0x4000 && rom.size() > 0x8000) {
                uint8_t bank = val & 0x1F;
                if (bank == 0) bank = 1;
                size_t offset = bank * 0x4000;
                if (offset + 0x4000 <= rom.size()) {
                    std::memcpy(&memory[0x4000], &rom[offset], 0x4000);
                }
            }
            return;
        }
        if (addr == 0xFF04) { memory[0xFF04] = 0; return; }
        if (addr == 0xFF44) { memory[0xFF44] = 0; return; }
        if (addr == 0xFF46) {
            uint16_t src = val << 8;
            for (int i = 0; i < 0xA0; ++i) memory[0xFE00 + i] = Read8(src + i);
            return;
        }
        memory[addr] = val;
    }

    uint16_t Read16(uint16_t addr) { return Read8(addr) | (Read8(addr + 1) << 8); }
    void Write16(uint16_t addr, uint16_t val) { Write8(addr, val & 0xFF); Write8(addr + 1, val >> 8); }

    void SetFlag(uint8_t f, bool v) { if (v) reg.f |= f; else reg.f &= ~f; }
    bool GetFlag(uint8_t f) { return (reg.f & f) != 0; }
    enum Flags { FLAG_Z = 0x80, FLAG_N = 0x40, FLAG_H = 0x20, FLAG_C = 0x10 };

    void Add8(uint8_t v) {
        uint16_t r = reg.a + v;
        SetFlag(FLAG_Z, (r & 0xFF) == 0);
        SetFlag(FLAG_N, false);
        SetFlag(FLAG_H, ((reg.a & 0xF) + (v & 0xF)) > 0xF);
        SetFlag(FLAG_C, r > 0xFF);
        reg.a = r & 0xFF;
    }

    void Sub8(uint8_t v) {
        int r = reg.a - v;
        SetFlag(FLAG_Z, (r & 0xFF) == 0);
        SetFlag(FLAG_N, true);
        SetFlag(FLAG_H, (reg.a & 0xF) < (v & 0xF));
        SetFlag(FLAG_C, r < 0);
        reg.a = r & 0xFF;
    }

    void Cp8(uint8_t v) {
        int r = reg.a - v;
        SetFlag(FLAG_Z, (r & 0xFF) == 0);
        SetFlag(FLAG_N, true);
        SetFlag(FLAG_H, (reg.a & 0xF) < (v & 0xF));
        SetFlag(FLAG_C, r < 0);
    }

    uint8_t Inc8(uint8_t v) {
        uint8_t r = v + 1;
        SetFlag(FLAG_Z, r == 0);
        SetFlag(FLAG_N, false);
        SetFlag(FLAG_H, (v & 0xF) == 0xF);
        return r;
    }

    uint8_t Dec8(uint8_t v) {
        uint8_t r = v - 1;
        SetFlag(FLAG_Z, r == 0);
        SetFlag(FLAG_N, true);
        SetFlag(FLAG_H, (v & 0xF) == 0);
        return r;
    }

    int StepCPU() {
        if (!rom_loaded) return 4;

        uint8_t ie = memory[0xFFFF];
        uint8_t iflag = memory[0xFF0F];
        if ((ime || halted) && (ie & iflag & 0x1F)) {
            halted = false;
            if (ime) {
                ime = false;
                for (int i = 0; i < 5; ++i) {
                    if ((ie & iflag) & (1 << i)) {
                        memory[0xFF0F] &= ~(1 << i);
                        reg.sp -= 2;
                        Write16(reg.sp, reg.pc);
                        reg.pc = 0x0040 + (i * 8);
                        return 20;
                    }
                }
            }
        }
        if (halted) return 4;

        uint8_t op = Read8(reg.pc++);
        switch (op) {
            case 0x00: return 4;
            case 0x01: reg.bc = Read16(reg.pc); reg.pc += 2; return 12;
            case 0x02: Write8(reg.bc, reg.a); return 8;
            case 0x03: reg.bc++; return 8;
            case 0x04: reg.b = Inc8(reg.b); return 4;
            case 0x05: reg.b = Dec8(reg.b); return 4;
            case 0x06: reg.b = Read8(reg.pc++); return 8;
            case 0x0A: reg.a = Read8(reg.bc); return 8;
            case 0x0B: reg.bc--; return 8;
            case 0x0C: reg.c = Inc8(reg.c); return 4;
            case 0x0D: reg.c = Dec8(reg.c); return 4;
            case 0x0E: reg.c = Read8(reg.pc++); return 8;
            case 0x11: reg.de = Read16(reg.pc); reg.pc += 2; return 12;
            case 0x12: Write8(reg.de, reg.a); return 8;
            case 0x13: reg.de++; return 8;
            case 0x14: reg.d = Inc8(reg.d); return 4;
            case 0x15: reg.d = Dec8(reg.d); return 4;
            case 0x16: reg.d = Read8(reg.pc++); return 8;
            case 0x18: { int8_t e = (int8_t)Read8(reg.pc++); reg.pc += e; return 12; }
            case 0x1A: reg.a = Read8(reg.de); return 8;
            case 0x1B: reg.de--; return 8;
            case 0x1C: reg.e = Inc8(reg.e); return 4;
            case 0x1D: reg.e = Dec8(reg.e); return 4;
            case 0x1E: reg.e = Read8(reg.pc++); return 8;
            case 0x20: { int8_t e = (int8_t)Read8(reg.pc++); if (!GetFlag(FLAG_Z)) { reg.pc += e; return 12; } return 8; }
            case 0x21: reg.hl = Read16(reg.pc); reg.pc += 2; return 12;
            case 0x22: Write8(reg.hl++, reg.a); return 8;
            case 0x23: reg.hl++; return 8;
            case 0x24: reg.h = Inc8(reg.h); return 4;
            case 0x25: reg.h = Dec8(reg.h); return 4;
            case 0x26: reg.h = Read8(reg.pc++); return 8;
            case 0x28: { int8_t e = (int8_t)Read8(reg.pc++); if (GetFlag(FLAG_Z)) { reg.pc += e; return 12; } return 8; }
            case 0x2A: reg.a = Read8(reg.hl++); return 8;
            case 0x2B: reg.hl--; return 8;
            case 0x2C: reg.l = Inc8(reg.l); return 4;
            case 0x2D: reg.l = Dec8(reg.l); return 4;
            case 0x2E: reg.l = Read8(reg.pc++); return 8;
            case 0x30: { int8_t e = (int8_t)Read8(reg.pc++); if (!GetFlag(FLAG_C)) { reg.pc += e; return 12; } return 8; }
            case 0x31: reg.sp = Read16(reg.pc); reg.pc += 2; return 12;
            case 0x32: Write8(reg.hl--, reg.a); return 8;
            case 0x33: reg.sp++; return 8;
            case 0x34: Write8(reg.hl, Inc8(Read8(reg.hl))); return 12;
            case 0x35: Write8(reg.hl, Dec8(Read8(reg.hl))); return 12;
