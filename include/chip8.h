#pragma once

#include <array>
#include <cstdint>
#include <string>

struct Chip8Config {
    bool shift_uses_vy = false;
    bool increment_i_on_fx55_fx65 = false;
};

class Chip8 {
public:

    static constexpr int kMemorySize = 4096;
    static constexpr int kRegisterCount = 16;
    static constexpr int kStackSize = 16;
    static constexpr int kDisplayWidth = 64;
    static constexpr int kDisplayHeight = 32;
    static constexpr int kKeyCount = 16;

    explicit Chip8(Chip8Config config = Chip8Config{});

    void reset();
    bool load_rom(const std::string& path);
    void cycle();
    void tick_timers();
    void set_key(uint8_t key, bool pressed);

    const std::array<uint8_t, kDisplayWidth * kDisplayHeight>& display() const;
    bool draw_flag() const;
    void clear_draw_flag();

private:
    uint16_t fetch_opcode() const;
    void execute_opcode(uint16_t opcode);

    Chip8Config config_{};

    std::array<uint8_t, kMemorySize> memory_{};
    std::array<uint8_t, kRegisterCount> v_{};
    uint16_t i_ = 0;
    uint16_t pc_ = 0x200;
    uint8_t sp_ = 0;
    std::array<uint16_t, kStackSize> stack_{};

    uint8_t delay_timer_ = 0;
    uint8_t sound_timer_ = 0;

    std::array<uint8_t, kDisplayWidth * kDisplayHeight> display_{};
    std::array<uint8_t, kKeyCount> keypad_{};
    bool draw_flag_ = false;
};
