// Self-checking tests. No framework: each CHECK prints on failure and the
// process exits non-zero if any failed.
#include "../props.h"

#include <iostream>
#include <string>
#include <type_traits>

int other_tu_lookup(); // tests/other_tu.cpp: proves props.h can be included twice

static int failures = 0;
#define CHECK(...) \
    do { if (!(__VA_ARGS__)) { ++failures; std::cout << __FILE__ << ":" << __LINE__ << ": FAILED: " #__VA_ARGS__ "\n"; } } while (0)

struct Base {
    int bx = 7;
    int base_get() const { return bx; }
    void base_set(int v) { bx = v; }
};

struct Point { int x = 0, y = 0; };

struct S : Base {
    int i = 1;
    unsigned u = 0;
    short sh = 0;
    double d = 0;
    float f = 0;
    char c = 'x';
    bool flag = false;
    std::string s = "init";
    const float k = 10.0f;
    int ro = 3;
    Point pt;

    std::string name_ = "bob";
    const std::string& name() const { return name_; }
    void set_name(const std::string& n) { name_ = n; }
    int twice() const { return i * 2; }
};

static void register_types() {
    registry::class_<S>()
        .base<Base>()
        .prop("i", &S::i)
        .prop("u", &S::u)
        .prop("sh", &S::sh)
        .prop("d", &S::d)
        .prop("f", &S::f)
        .prop("c", &S::c)
        .prop("flag", &S::flag)
        .prop("s", &S::s, "editor=text")
        .prop("k", &S::k)
        .prop("ro", &S::ro, true)
        .prop("pt", &S::pt)
        .prop("bx", &S::bx)
        .reg("name", &S::name, &S::set_name)
        .reg("twice", &S::twice)
        .reg("base", &S::base_get, &S::base_set);
}

static_assert(!std::is_copy_constructible<property>::value, "property owns its holder; copying must not compile");
static_assert(!std::is_copy_assignable<property>::value, "property owns its holder; copying must not compile");

static void test_missing_property_is_falsy() {
    const property& missing = registry::get<S>("nope");
    CHECK(!missing);
    S o;
    CHECK(!missing.set(&o, 5));
    CHECK(missing.get<S, int>(&o) == 0);
    CHECK(missing.get<S, std::string>(&o).empty());
    CHECK(!registry::get<Point>("x")); // unregistered class
    CHECK(static_cast<bool>(registry::get<S>("i")));
}

static void test_same_type_roundtrip() {
    S o;
    CHECK(registry::get<S>("i").set(&o, 42));
    CHECK(o.i == 42);
    CHECK(registry::get<S>("i").get<S, int>(&o) == 42);
    CHECK(registry::get<S>("s").set(&o, "hello big world"));
    CHECK(o.s == "hello big world");
    CHECK(registry::get<S>("s").get<S, std::string>(&o) == "hello big world");
    CHECK(std::string(registry::get<S>("s").atributes) == "editor=text");
}

static void test_inherited_member() {
    S o;
    CHECK(registry::get<S>("bx").set(&o, 99));
    CHECK(o.bx == 99);
    CHECK(registry::get<S>("bx").get<S, int>(&o) == 99);
    CHECK(registry::get<S>("base").set(&o, 5));
    CHECK(o.bx == 5);
}

static void test_wrong_owner_is_rejected() {
    Point p;
    CHECK(!registry::get<S>("i").set(&p, 1));
    CHECK(registry::get<S>("s").get<Point, std::string>(&p).empty());
    int out = 123;
    CHECK(!registry::get<S>("i").try_get(&p, out));
    CHECK(out == 123);
}

static void test_cross_type_numeric() {
    S o;
    // exact values survive the text round trip
    const double pi = 3.14159265358979;
    CHECK(registry::get<S>("d").set(&o, static_cast<long double>(pi)));
    CHECK(o.d == pi);
    CHECK(registry::get<S>("d").set(&o, 2));
    CHECK(o.d == 2.0);
    CHECK(registry::get<S>("i").set(&o, 7.0));
    CHECK(o.i == 7);
    CHECK(registry::get<S>("i").set(&o, "5"));
    CHECK(o.i == 5);
    CHECK(registry::get<S>("i").get<S, std::string>(&o) == "5");
    CHECK(registry::get<S>("i").get<S, long long>(&o) == 5);

    // lossy or malformed input is refused and leaves the value alone
    o.i = 42;
    CHECK(!registry::get<S>("i").set(&o, 2.9));
    CHECK(!registry::get<S>("i").set(&o, ""));
    CHECK(!registry::get<S>("i").set(&o, "abc"));
    CHECK(!registry::get<S>("i").set(&o, "12abc"));
    CHECK(!registry::get<S>("i").set(&o, "99999999999999999999"));
    CHECK(o.i == 42);
    CHECK(!registry::get<S>("u").set(&o, -1));
    CHECK(o.u == 0);
    CHECK(!registry::get<S>("sh").set(&o, 70000));
    CHECK(o.sh == 0);

    int out = 0;
    o.d = 2.5;
    CHECK(!registry::get<S>("d").try_get(&o, out));
}

static void test_bool_and_char() {
    S o;
    CHECK(registry::get<S>("flag").set(&o, "true"));
    CHECK(o.flag);
    CHECK(registry::get<S>("flag").set(&o, "0"));
    CHECK(!o.flag);
    CHECK(registry::get<S>("flag").set(&o, 1));
    CHECK(o.flag);
    CHECK(!registry::get<S>("flag").set(&o, "maybe"));
    CHECK(o.flag);

    // char properties are text: one character in, one character out
    CHECK(registry::get<S>("c").set(&o, 'q'));
    CHECK(o.c == 'q');
    CHECK(registry::get<S>("c").set(&o, "A"));
    CHECK(o.c == 'A');
    CHECK(!registry::get<S>("c").set(&o, 65));
    CHECK(o.c == 'A');
    CHECK(registry::get<S>("c").get<S, std::string>(&o) == "A");
}

static void test_read_only() {
    S o;
    CHECK(!registry::get<S>("k").set(&o, 1.0f));
    CHECK(registry::get<S>("k").get<S, float>(&o) == 10.0f);
    CHECK(!registry::get<S>("ro").set(&o, 9));
    CHECK(!registry::get<S>("ro").set(&o, "9"));
    CHECK(o.ro == 3);
    CHECK(registry::get<S>("ro").get<S, int>(&o) == 3);
    CHECK(!registry::get<S>("twice").set(&o, 9));
    CHECK(registry::get<S>("twice").get<S, int>(&o) == 2);
}

static void test_reference_getter() {
    S o;
    const property& name = registry::get<S>("name");
    CHECK(name.get<S, std::string>(&o) == "bob");
    CHECK(name.set(&o, std::string("alice smith")));
    CHECK(o.name_ == "alice smith");
    CHECK(name.set(&o, "carol"));
    CHECK(name.get<S, std::string>(&o) == "carol");
}

static void test_non_streamable_value() {
    S o;
    Point p;
    p.x = 3;
    p.y = 4;
    const property& pt = registry::get<S>("pt");
    CHECK(pt.set(&o, p));
    CHECK(pt.get<S, Point>(&o).y == 4);
    CHECK(!pt.set(&o, "3,4")); // no text form for Point
    CHECK(o.pt.x == 3);
}

int main() {
    register_types();
    test_missing_property_is_falsy();
    test_same_type_roundtrip();
    test_inherited_member();
    test_wrong_owner_is_rejected();
    test_cross_type_numeric();
    test_bool_and_char();
    test_read_only();
    test_reference_getter();
    test_non_streamable_value();
    CHECK(other_tu_lookup() == 7);

    registry::Clear();
    CHECK(!registry::get<S>("i"));

    if (failures) {
        std::cout << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "all checks passed\n";
    return 0;
}
