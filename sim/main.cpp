// The remote's display in the terminal. Same menus and drawing code as on the ESP32.
// sim --shots FOLDER saves example screens instead.
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "fake_heater.hpp"
#include "link.hpp"
#include "screen.hpp"
#include "unit.hpp"

namespace {
volatile sig_atomic_t stopped = 0;

uint8_t none(u8x8_t *, uint8_t, uint8_t, void *) { return 1; }

void setup(u8g2_t &display) {
    u8g2_Setup_ssd1306_128x64_noname_f(&display, U8G2_R0, none, none);
}

bool pixel(u8g2_t &display, int x, int y) {
    return u8g2_GetBufferPtr(&display)[x + y / 8 * 128] >> (y & 7) & 1;
}

std::string terminal(u8g2_t &display) {
    winsize size{};
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &size);
    std::string out = "\x1b[H";
    if (size.ws_col >= 128 && size.ws_row >= 37) { // Half blocks, two pixels per character
        for (int y = 0; y < 64; y += 2) {
            for (int x = 0; x < 128; ++x) {
                const bool a = pixel(display, x, y), b = pixel(display, x, y + 1);
                out += a && b ? "█" : a ? "▀" : b ? "▄" : " ";
            }
            out += "\x1b[K\r\n";
        }
    } else { // Braille, eight pixels per character
        static const int dots[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
        for (int y = 0; y < 64; y += 4) {
            for (int x = 0; x < 128; x += 2) {
                int code = 0;
                for (int r = 0; r < 4; ++r)
                    for (int c = 0; c < 2; ++c)
                        if (pixel(display, x + c, y + r)) code |= dots[r][c];
                out += char(0xE2);
                out += char(0xA0 | code >> 6);
                out += char(0x80 | (code & 0x3F));
            }
            out += "\x1b[K\r\n";
        }
    }
    return out;
}

uint32_t clockMs() {
    timespec t{};
    clock_gettime(CLOCK_MONOTONIC, &t);
    return uint32_t(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

int interactive() {
    if (!isatty(STDIN_FILENO)) {
        fprintf(stderr, "Run the simulator in a terminal.\n");
        return 1;
    }
    termios saved{};
    tcgetattr(STDIN_FILENO, &saved);
    termios raw = saved;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    signal(SIGINT, [](int) { stopped = 1; });
    signal(SIGTERM, [](int) { stopped = 1; });
    printf("\x1b[?1049h\x1b[?25l");

    u8g2_t display;
    setup(display);
    ui::Ui menu;
    FakeHeater heater;
    unit::Unit logic;
    unsigned presses = 0;
    // The same link the units will use, with a pretend radio that can lose messages.
    radiolink::Key key{};
    for (uint8_t &b : key.bytes) b = uint8_t(random() | 1);
    radiolink::Remote remote(key);
    radiolink::Heater base(key);
    int loss = 0;
    unsigned sent = 0, lost = 0;
    srandom(unsigned(time(nullptr)));
    auto arrives = [&] {
        ++sent;
        const bool ok = random() % 100 >= loss;
        lost += !ok;
        return ok;
    };
    const uint32_t start = clockMs();
    while (!stopped) {
        const uint32_t now = clockMs() - start;
        heater.advance(now);
        unit::Sample sample;
        sample.amps = heater.amps();
        sample.exhaustC = heater.exhaustC;
        if (logic.update(sample, now)) { // ON/OFF is sent as from the original remote
            ++presses;
            heater.press(now);
        }
        ui::Status actual;
        actual.heater = logic.state();
        actual.airC = heater.airC;
        actual.exhaustC = heater.exhaustC;
        actual.volts = heater.volts();
        actual.amps = heater.amps();
        char in[16];
        const ssize_t n = read(STDIN_FILENO, in, sizeof in);
        for (ssize_t i = 0; i < n; ++i) {
            if (in[i] == 27 && i + 2 < n && in[i + 1] == '[') {
                i += 2;
                if (in[i] == 'A') menu.press(ui::Button::Up, now);
                if (in[i] == 'B') menu.press(ui::Button::Down, now);
                continue;
            }
            switch (in[i]) {
            case '\n': case '\r': case ' ': menu.press(ui::Button::Ok, now); break;
            case 'k': loss = loss == 0 ? 50 : loss == 50 ? 100 : 0; break;
            case 'i': heater.deaf = !heater.deaf; break;
            case 'f': heater.lights = !heater.lights; break;
            case 'p': heater.press(now); break;
            case 'q': stopped = 1; break;
            }
        }
        menu.update(now);
        remote.command(menu.takeRequest(), now);
        radiolink::Packet question, answer;
        if (remote.transmit(now, uint32_t(random()), question) && arrives()) {
            ui::Request execute;
            if (base.receive(question, actual, logic.ready(), now, uint32_t(random()), answer, execute)) {
                logic.contact(now);
                logic.request(execute, now);
                if (arrives()) remote.receive(answer, now);
            }
        }
        if (remote.takeResult() == radiolink::Result::Rejected) menu.reject(now);
        menu.setStatus(remote.status());
        drawScreen(&display, menu, 72, true, now);
        std::string out = terminal(display);
        out += "\x1b[K\r\nArrow up/down and Enter = the buttons   q = quit\x1b[K\r\n";
        out += "Radio: " + std::to_string(sent) + " messages, " + std::to_string(lost) + " lost\x1b[K\r\n";
        static const char *const states[] = {"off", "starting", "running", "cooling"};
        out += "Heater: " + std::string(states[int(heater.state())]) + ", panel screen " +
               (heater.screenOn(now) ? "on" : "off") + ", ON/OFF sent " + std::to_string(presses) + " times\x1b[K\r\n";
        out += "k = interference " + std::to_string(loss) + " %   i = heater " + (heater.deaf ? "CANNOT HEAR" : "hears") +
               "   f = " + (heater.lights ? "ignites" : "DOES NOT IGNITE") + "   p = press the panel button\x1b[K\x1b[J";
        fwrite(out.data(), 1, out.size(), stdout);
        fflush(stdout);
        usleep(50000);
    }
    printf("\x1b[?25h\x1b[?1049l");
    tcsetattr(STDIN_FILENO, TCSANOW, &saved);
    return 0;
}

int shots(const std::string &folder) {
    using namespace ui;
    u8g2_t display;
    setup(display);
    auto status = [](Heater heater, float air, float exhaust, float volts, float amps) {
        Status s;
        s.received = true;
        s.heater = heater;
        s.airC = air; s.exhaustC = exhaust; s.volts = volts; s.amps = amps;
        return s;
    };
    const Status off = status(Heater::Off, 7.5f, 8, 12.8f, 0), run = status(Heater::Running, 21.5f, 184, 12.6f, 1.4f),
                 cool = status(Heater::Cooling, -10.5f, 96, 12.6f, 2.1f), bad = status(Heater::Fault, 7, 9, 11.2f, 0);
    auto save = [&](const char *name, const Status &s, bool demo, const std::function<void(Ui &)> &steps, uint32_t now) {
        Ui menu;
        menu.setStatus(s);
        steps(menu);
        menu.update(now);
        drawScreen(&display, menu, 72, demo, now);
        FILE *file = fopen((folder + "/" + name + ".pbm").c_str(), "wb");
        if (!file) return false;
        fprintf(file, "P1\n128 64\n");
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 128; ++x) fputs(pixel(display, x, y) ? "1\n" : "0\n", file);
        return fclose(file) == 0;
    };
    auto ok = [](Ui &m) { m.press(Button::Ok, 0); };
    auto nothing = [](Ui &) {};
    auto send = [](Ui &m) { m.press(Button::Ok, 0); m.press(Button::Up, 0); m.press(Button::Ok, 0); };
    const bool saved =
        save("01-off", off, false, nothing, 0) & save("02-ask-start", off, false, ok, 0) &
        save("03-waiting", off, false, send, 500) & save("04-running", run, false, nothing, 0) &
        save("05-readings", run, false, [](Ui &m) { m.press(Button::Down, 0); }, 0) &
        save("06-ask-stop", run, false, ok, 0) & save("07-cooling", cool, true, nothing, 0) &
        save("08-cooling-wait", cool, false, ok, 0) & save("09-no-reaction", off, false, send, Ui::ReactionMs) &
        save("10-no-contact", Status(), false, nothing, 0) & save("11-cannot-reach", Status(), true, ok, 0) &
        save("12-fault", bad, false, nothing, 0);
    return saved ? 0 : 1;
}
} // namespace

int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "--shots")) return shots(argv[2]);
    return interactive();
}
