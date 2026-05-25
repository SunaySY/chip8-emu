#include "chip8.h"

#include <chrono>
#include <iostream>
#include <thread>

namespace {
// Render the 64x32 buffer using ASCII for now.
void render_terminal(const Chip8& chip8) {
    const auto& buffer = chip8.display();

    // ANSI clear + home cursor for a full redraw.
    std::cout << "\x1b[2J\x1b[H";
    for (int y = 0; y < Chip8::kDisplayHeight; ++y) {
        for (int x = 0; x < Chip8::kDisplayWidth; ++x) {
            size_t index = static_cast<size_t>(y * Chip8::kDisplayWidth + x);
            std::cout << (buffer[index] ? '#' : '.');
        }
        std::cout << '\n';
    }
    std::cout << std::flush;
}
}

int main(int argc, char** argv) {
    // Parse CLI input and load ROM.
    if (argc < 2) {
        std::cerr << "Usage: chip8 <rom_path>\n";
        return 1;
    }

    Chip8 chip8;
    if (!chip8.load_rom(argv[1])) {
        std::cerr << "Failed to load ROM: " << argv[1] << "\n";
        return 1;
    }

    // Set up timing for CPU cycles and 60 Hz timers.
    using clock = std::chrono::high_resolution_clock;
    auto last_cycle = clock::now();
    auto last_timer = clock::now();

    // 600 Hz is a typical starting point for classic CHIP-8.
    const auto cycle_interval = std::chrono::microseconds(1000000 / 600);
    const auto timer_interval = std::chrono::microseconds(1000000 / 60);

    // Main emulation loop.
    while (true) {
        auto now = clock::now();
        if (now - last_cycle >= cycle_interval) {
            // Run one CPU cycle.
            chip8.cycle();
            last_cycle = now;
        }
        if (now - last_timer >= timer_interval) {
            // Tick timers at 60 Hz regardless of CPU speed.
            chip8.tick_timers();
            last_timer = now;
        }
        if (chip8.draw_flag()) {
            // Redraw only when the CPU touched the framebuffer.
            render_terminal(chip8);
            chip8.clear_draw_flag();
        }
        // Tiny sleep to reduce busy-waiting.
        std::this_thread::sleep_for(std::chrono::microseconds(500));
    }

    return 0;
}
