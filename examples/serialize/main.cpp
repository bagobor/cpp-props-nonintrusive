// Saves an object to "name=value" lines and loads it back, without any code
// written for the particular class: save() and load() work for every class
// that registered its properties.
#include <props/props.h>

#include <iostream>
#include <sstream>
#include <string>

// One "name=value" line per property that can be written back. Read-only
// properties are left out because load() could not restore them.
template <class T>
std::string save(const T& object) {
    std::ostringstream out;
    props::registry::for_each<T>([&](const props::property& p) {
        if (p.is_read_only()) return;
        out << p.name << '=' << p.template get<T, std::string>(&object) << '\n';
    });
    return out.str();
}

// Applies each "name=value" line to `object`. Returns the number of lines
// that could not be applied: no '=', an unknown name, or a value the
// property does not accept. Those lines are reported on `errors`.
template <class T>
int load(T& object, const std::string& text, std::ostream& errors) {
    int failed = 0;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        const std::size_t eq = line.find('=');
        if (eq == std::string::npos) {
            errors << "  skipped (no '='): " << line << '\n';
            ++failed;
            continue;
        }
        const std::string name = line.substr(0, eq);
        const std::string value = line.substr(eq + 1);
        const props::property& p = props::registry::get<T>(name.c_str());
        if (!p) {
            errors << "  skipped (unknown property): " << line << '\n';
            ++failed;
        } else if (!p.set(&object, value)) {
            errors << "  skipped (value not accepted): " << line << '\n';
            ++failed;
        }
    }
    return failed;
}

class Player {
public:
    static void reg() {
        props::registry::class_<Player>()
            .prop("name", &Player::name)
            .prop("level", &Player::level)
            .prop("health", &Player::health)
            .prop("alive", &Player::alive)
            .prop("rank", &Player::rank)
            .reg("score", &Player::get_score, &Player::set_score)
            .reg("power", &Player::power); // getter only: not saved
    }

    std::string name = "nobody";
    int level = 1;
    double health = 100.0;
    bool alive = true;
    char rank = 'C';

    long long get_score() const { return score; }
    void set_score(long long s) { score = s; }
    double power() const { return level * health; }

private:
    long long score = 0;
};

int main() {
    Player::reg();

    Player hero;
    hero.name = "Ada Lovelace";
    hero.level = 42;
    hero.health = 72.5;
    hero.alive = true;
    hero.rank = 'A';
    hero.set_score(9000000000LL);

    const std::string saved = save(hero);
    std::cout << "saved:\n" << saved;

    Player copy;
    const int failed = load(copy, saved, std::cout);
    const std::string resaved = save(copy);
    std::cout << "loaded and saved again:\n" << resaved;

    const bool round_trip = failed == 0 && resaved == saved && copy.name == hero.name &&
        copy.level == hero.level && copy.health == hero.health && copy.rank == hero.rank &&
        copy.get_score() == hero.get_score();
    std::cout << "round trip " << (round_trip ? "ok" : "FAILED") << '\n';

    // Bad input changes nothing and is reported.
    std::cout << "loading bad input:\n";
    const int bad = load(copy, "level=high\nmana=10\npower=1\nlevel=43\n", std::cout);
    const bool bad_handled = bad == 3 && copy.level == 43;
    std::cout << bad << " lines rejected, level is now " << copy.level << '\n';

    return round_trip && bad_handled ? 0 : 1;
}
