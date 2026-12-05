// Application settings driven by "name=value" overrides, such as command-line
// arguments. The attribute string given at registration carries a range and a
// description, which this program uses for validation and for the help text.
//
//     props-example-config width=1920 vsync=false volume=11
#include <props/props.h>

#include <cmath>
#include <iomanip>
#include <iostream>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <vector>

struct Settings {
    int width = 1280;
    int height = 720;
    bool vsync = true;
    double volume = 0.5;
    std::string title = "demo";
    const int version = 3;

    static void reg() {
        props::registry::class_<Settings>()
            .prop("width", &Settings::width, "min=320;max=7680;help=window width in pixels")
            .prop("height", &Settings::height, "min=200;max=4320;help=window height in pixels")
            .prop("vsync", &Settings::vsync, "help=wait for vertical sync")
            .prop("volume", &Settings::volume, "min=0;max=1;help=master volume")
            .prop("title", &Settings::title, "help=window title")
            .prop("version", &Settings::version, "help=settings format, fixed");
    }
};

// Splits "a=1;b=2" into a map. The library stores the attribute string as
// given and leaves its meaning to the program.
std::map<std::string, std::string> parse_attributes(const std::string& text) {
    std::map<std::string, std::string> out;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find(';', start);
        if (end == std::string::npos) end = text.size();
        const std::string item = text.substr(start, end - start);
        const std::size_t eq = item.find('=');
        if (eq != std::string::npos) out[item.substr(0, eq)] = item.substr(eq + 1);
        start = end + 1;
    }
    return out;
}

// Reads a bound such as "0.5" with a '.' whatever C locale the program set,
// as the library reads numbers.
bool read_bound(const std::string& text, double& out) {
    std::istringstream in(text);
    in.imbue(std::locale::classic());
    return static_cast<bool>(in >> out) && in.peek() == std::istringstream::traits_type::eof();
}

// Applies one "name=value" override. Returns an empty string on success and
// the reason otherwise; a rejected override leaves the settings unchanged.
std::string apply(Settings& settings, const std::string& arg) {
    const std::size_t eq = arg.find('=');
    if (eq == std::string::npos) return "expected name=value";
    const std::string name = arg.substr(0, eq);
    const std::string value = arg.substr(eq + 1);

    const props::property& p = props::registry::get<Settings>(name.c_str());
    if (!p) return "unknown setting";
    if (p.is_read_only()) return "read-only";

    // Try the value on a copy first, so that the range can be checked on the
    // converted number before the real settings change.
    Settings trial = settings;
    if (!p.set(&trial, value)) return "not a valid value";

    const std::map<std::string, std::string> attributes = parse_attributes(p.atributes);
    double number = 0;
    if (p.try_get(&trial, number)) {
        if (std::isnan(number)) return "not a number"; // "nan" reads as a value, and passes both tests below
        const auto min = attributes.find("min");
        const auto max = attributes.find("max");
        double bound = 0;
        if (min != attributes.end()) {
            if (!read_bound(min->second, bound)) return "the setting's minimum \"" + min->second + "\" is not a number";
            if (number < bound) return "below the minimum " + min->second;
        }
        if (max != attributes.end()) {
            if (!read_bound(max->second, bound)) return "the setting's maximum \"" + max->second + "\" is not a number";
            if (number > bound) return "above the maximum " + max->second;
        }
    }

    p.set(&settings, value);
    return std::string();
}

void print(const Settings& settings) {
    props::registry::for_each<Settings>([&](const props::property& p) {
        const std::map<std::string, std::string> attributes = parse_attributes(p.atributes);
        const auto help = attributes.find("help");
        std::cout << "  " << std::left << std::setw(8) << p.name << ' ' << std::setw(12)
                  << p.get<Settings, std::string>(&settings) << ' '
                  << (help != attributes.end() ? help->second : std::string()) << '\n';
    });
}

int main(int argc, char** argv) {
    Settings::reg();

    Settings settings;
    std::cout << "defaults:\n";
    print(settings);

    // Without arguments, run a fixed list that shows each kind of outcome.
    std::vector<std::string> overrides(argv + 1, argv + argc);
    const bool demo = overrides.empty();
    if (demo) {
        overrides = { "width=1920", "height=1080", "vsync=false", "title=Night Drive",
                      "volume=11", "width=wide", "height=1080.5", "version=4", "fullscreen=1", "volume" };
    }

    int rejected = 0;
    std::cout << "overrides:\n";
    for (const std::string& arg : overrides) {
        const std::string error = apply(settings, arg);
        if (!error.empty()) ++rejected;
        std::cout << "  " << std::left << std::setw(18) << arg << ' ' << (error.empty() ? "ok" : "rejected: " + error) << '\n';
    }

    std::cout << "result:\n";
    print(settings);

    if (!demo) return rejected == 0 ? 0 : 1;
    const bool as_expected = rejected == 6 && settings.width == 1920 && settings.height == 1080 &&
        !settings.vsync && settings.volume == 0.5 && settings.title == "Night Drive";
    return as_expected ? 0 : 1;
}
