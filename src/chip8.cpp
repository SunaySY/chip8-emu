#include "chip8.h"

#include <chrono>
#include <fstream>
#include <random>
#include <vector>

namespace {
// Built-in 4x5 font sprites for 0-F stored at memory 0x000.
constexpr std::array<uint8_t, 80> kFontset = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80  // F
};

// RNG used by opcode CXKK.
uint8_t random_byte() {
    static thread_local std::mt19937 rng{
        static_cast<uint32_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count())};
    static thread_local std::uniform_int_distribution<int> dist(0, 255);
    return static_cast<uint8_t>(dist(rng));
}
} // namespace

Chip8::Chip8(Chip8Config config) : config_(config) { reset(); }

void Chip8::reset() {
    // Clear all runtime state.
    memory_.fill(0);
    v_.fill(0);
    stack_.fill(0);
    display_.fill(0);
    keypad_.fill(0);

    i_ = 0;
    pc_ = 0x200;
    sp_ = 0;
    delay_timer_ = 0;
    sound_timer_ = 0;
    draw_flag_ = false;

    // Load built-in fontset into memory.
    for (size_t i = 0; i < kFontset.size(); ++i) {
        memory_[i] = kFontset[i];
    }
}

bool Chip8::load_rom(const std::string& path) {
    // Read ROM file into memory starting at 0x200.
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }

    std::streamsize size = file.tellg();
    if (size <= 0 || size > (kMemorySize - 0x200)) {
        return false;
    }

    file.seekg(0, std::ios::beg);
    std::vector<char> buffer(static_cast<size_t>(size));
    if (!file.read(buffer.data(), size)) {
        return false;
    }

    // Copy ROM bytes into memory.
    for (size_t i = 0; i < buffer.size(); ++i) {
        memory_[0x200 + i] = static_cast<uint8_t>(buffer[i]);
    }

    return true;
}

uint16_t Chip8::fetch_opcode() const {
    // Fetch 2-byte opcode at PC (big-endian).
    uint16_t high = memory_[pc_];
    uint16_t low = memory_[pc_ + 1];
    return static_cast<uint16_t>((high << 8) | low);
}

void Chip8::cycle() {
    // Fetch, advance PC, then decode/execute.
    uint16_t opcode = fetch_opcode();
    pc_ += 2;
    execute_opcode(opcode);
}

void Chip8::tick_timers() {
    // Timers tick at 60 Hz.
    if (delay_timer_ > 0) {
        --delay_timer_;
    }
    if (sound_timer_ > 0) {
        --sound_timer_;
    }
}

void Chip8::set_key(uint8_t key, bool pressed) {
    if (key < keypad_.size()) {
        keypad_[key] = pressed ? 1 : 0;
    }
}

const std::array<uint8_t, Chip8::kDisplayWidth * Chip8::kDisplayHeight>& Chip8::display() const {
    return display_;
}

bool Chip8::draw_flag() const { return draw_flag_; }

void Chip8::clear_draw_flag() { draw_flag_ = false; }

void Chip8::execute_opcode(uint16_t opcode) {
    // Decode common fields.
    uint16_t nnn = opcode & 0x0FFF;
    uint8_t kk = static_cast<uint8_t>(opcode & 0x00FF);
    uint8_t x = static_cast<uint8_t>((opcode & 0x0F00) >> 8);
    uint8_t y = static_cast<uint8_t>((opcode & 0x00F0) >> 4);
    uint8_t n = static_cast<uint8_t>(opcode & 0x000F);

    // Dispatch on the high nibble.
    switch (opcode & 0xF000) {
    case 0x0000:
        // System opcodes (CLS, RET). 0x0NNN is ignored on modern interpreters.
        if (opcode == 0x00E0) {
            // CLS: clear the screen.
            display_.fill(0);
            draw_flag_ = true;
        } else if (opcode == 0x00EE) {
            // RET: return from subroutine.
            if (sp_ > 0) {
                --sp_;
                pc_ = stack_[sp_];
            }
        }
        break;
    case 0x1000:
        // JP addr: set PC to target address.
        pc_ = nnn;
        break;
    case 0x2000:
        // CALL addr: push current PC, then jump.
        // Note: no explicit stack overflow check; keep ROMs well-behaved.
        stack_[sp_] = pc_;
        ++sp_;
        pc_ = nnn;
        break;
    case 0x3000:
        // SE Vx, byte: skip next instruction if Vx == kk.
        if (v_[x] == kk) {
            pc_ += 2;
        }
        break;
    case 0x4000:
        // SNE Vx, byte: skip next instruction if Vx != kk.
        if (v_[x] != kk) {
            pc_ += 2;
        }
        break;
    case 0x5000:
        // SE Vx, Vy: skip next instruction if Vx == Vy.
        if ((opcode & 0x000F) == 0 && v_[x] == v_[y]) {
            pc_ += 2;
        }
        break;
    case 0x6000:
        // LD Vx, byte: set Vx = kk.
        v_[x] = kk;
        break;
    case 0x7000:
        // ADD Vx, byte: Vx = Vx + kk (no carry).
        v_[x] = static_cast<uint8_t>(v_[x] + kk);
        break;
    case 0x8000:
        // ALU ops between Vx and Vy.
        switch (opcode & 0x000F) {
        case 0x0:
            // LD Vx, Vy.
            v_[x] = v_[y];
            break;
        case 0x1:
            // OR Vx, Vy.
            v_[x] |= v_[y];
            break;
        case 0x2:
            // AND Vx, Vy.
            v_[x] &= v_[y];
            break;
        case 0x3:
            // XOR Vx, Vy.
            v_[x] ^= v_[y];
            break;
        case 0x4: {
            // ADD Vx, Vy with carry stored in VF.
            uint16_t sum = v_[x] + v_[y];
            v_[0xF] = sum > 0xFF ? 1 : 0;
            v_[x] = static_cast<uint8_t>(sum & 0xFF);
            break;
        }
        case 0x5:
            // SUB Vx, Vy with borrow flag in VF.
            v_[0xF] = v_[x] > v_[y] ? 1 : 0;
            v_[x] = static_cast<uint8_t>(v_[x] - v_[y]);
            break;
        case 0x6:
            // SHR Vx, 1 with LSB in VF.
            // Quirk: some interpreters use Vy as source; controlled via config.
            {
                uint8_t source = config_.shift_uses_vy ? v_[y] : v_[x];
                v_[0xF] = source & 0x1;
                v_[x] = static_cast<uint8_t>(source >> 1);
            }
            break;
        case 0x7:
            // SUBN Vx, Vy: Vx = Vy - Vx, VF = no borrow.
            v_[0xF] = v_[y] > v_[x] ? 1 : 0;
            v_[x] = static_cast<uint8_t>(v_[y] - v_[x]);
            break;
        case 0xE:
            // SHL Vx, 1 with MSB in VF.
            // Quirk: some interpreters use Vy as source; controlled via config.
            {
                uint8_t source = config_.shift_uses_vy ? v_[y] : v_[x];
                v_[0xF] = (source & 0x80) ? 1 : 0;
                v_[x] = static_cast<uint8_t>(source << 1);
            }
            break;
        default:
            break;
        }
        break;
    case 0x9000:
        // SNE Vx, Vy: skip next instruction if Vx != Vy.
        if ((opcode & 0x000F) == 0 && v_[x] != v_[y]) {
            pc_ += 2;
        }
        break;
    case 0xA000:
        // LD I, addr: set index register.
        i_ = nnn;
        break;
    case 0xB000:
        // JP V0, addr: jump to nnn + V0.
        pc_ = static_cast<uint16_t>(nnn + v_[0]);
        break;
    case 0xC000:
        // RND Vx, byte: Vx = random_byte AND kk.
        v_[x] = static_cast<uint8_t>(random_byte() & kk);
        break;
    case 0xD000: {
        // DRW Vx, Vy, nibble: draw sprite at (Vx, Vy), set VF on collision.
        v_[0xF] = 0;
        for (uint8_t row = 0; row < n; ++row) {
            uint8_t sprite = memory_[i_ + row];
            for (uint8_t col = 0; col < 8; ++col) {
                if ((sprite & (0x80 >> col)) != 0) {
                    int px = (v_[x] + col) % kDisplayWidth;
                    int py = (v_[y] + row) % kDisplayHeight;
                    size_t index = static_cast<size_t>(py * kDisplayWidth + px);
                    if (display_[index] == 1) {
                        v_[0xF] = 1;
                    }
                    display_[index] ^= 1;
                }
            }
        }
        draw_flag_ = true;
        break;
    }
    case 0xE000:
        // Key-based skips.
        if (kk == 0x9E) {
            // SKP Vx: skip if key in Vx is pressed.
            if (keypad_[v_[x]] != 0) {
                pc_ += 2;
            }
        } else if (kk == 0xA1) {
            // SKNP Vx: skip if key in Vx is not pressed.
            if (keypad_[v_[x]] == 0) {
                pc_ += 2;
            }
        }
        break;
    case 0xF000:
        // Timers, memory, and key waits.
        switch (kk) {
        case 0x07:
            // LD Vx, DT.
            v_[x] = delay_timer_;
            break;
        case 0x0A: {
            // LD Vx, K: block until a key is pressed.
            bool key_pressed = false;
            for (uint8_t k = 0; k < keypad_.size(); ++k) {
                if (keypad_[k]) {
                    v_[x] = k;
                    key_pressed = true;
                    break;
                }
            }
            if (!key_pressed) {
                pc_ -= 2;
            }
            break;
        }
        case 0x15:
            // LD DT, Vx.
            delay_timer_ = v_[x];
            break;
        case 0x18:
            // LD ST, Vx.
            sound_timer_ = v_[x];
            break;
        case 0x1E:
            // ADD I, Vx.
            i_ = static_cast<uint16_t>(i_ + v_[x]);
            break;
        case 0x29:
            // LD F, Vx: set I to sprite for digit in Vx.
            i_ = static_cast<uint16_t>(v_[x] * 5);
            break;
        case 0x33: {
            // LD B, Vx: store BCD of Vx at I, I+1, I+2.
            uint8_t value = v_[x];
            memory_[i_] = value / 100;
            memory_[i_ + 1] = (value / 10) % 10;
            memory_[i_ + 2] = value % 10;
            break;
        }
        case 0x55:
            // LD [I], Vx: store V0..Vx into memory.
            // Quirk: optionally increment I after the copy via config.
            for (uint8_t idx = 0; idx <= x; ++idx) {
                memory_[i_ + idx] = v_[idx];
            }
            if (config_.increment_i_on_fx55_fx65) {
                i_ = static_cast<uint16_t>(i_ + x + 1);
            }
            break;
        case 0x65:
            // LD Vx, [I]: load V0..Vx from memory.
            // Quirk: optionally increment I after the copy via config.
            for (uint8_t idx = 0; idx <= x; ++idx) {
                v_[idx] = memory_[i_ + idx];
            }
            if (config_.increment_i_on_fx55_fx65) {
                i_ = static_cast<uint16_t>(i_ + x + 1);
            }
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}
