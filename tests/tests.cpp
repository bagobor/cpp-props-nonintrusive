// Self-checking tests. No framework: each CHECK prints on failure and the
// process exits non-zero if any failed.
#include <props/props.h>

#include <iostream>
#include <string>
#include <type_traits>
#include <string_view>
#include <vector>

using props::property;
using props::registry;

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

// A hierarchy where each class registers only its own properties.
struct Animal {
    int legs = 4;
    std::string sound = "generic";
    std::string name = "animal";
};

struct Tagged {
    int tag = 0;
};

// Tagged is a second base, so its part of a Dog does not start where the Dog does.
struct Dog : Animal, Tagged {
    int tricks = 0;
    std::string name = "dog";
};

struct Puppy : Dog {
    int age_weeks = 8;
};

struct Stray : Animal {}; // derived, but never registered

// Registers itself before main() through props::auto_register.
struct Auto : props::auto_register<Auto> {
    int n = 0;
    static int reg_calls;
    static void reg() {
        ++reg_calls;
        registry::class_<Auto>().prop("n", &Auto::n);
    }
};
int Auto::reg_calls = 0;

static void register_types() {
    registry::class_<Animal>()
        .prop("legs", &Animal::legs)
        .prop("sound", &Animal::sound)
        .prop("name", &Animal::name);
    registry::class_<Tagged>()
        .prop("tag", &Tagged::tag);
    registry::class_<Dog>()
        .base<Animal>()
        .base<Tagged>()
        .base<Tagged>() // naming a base twice is harmless
        .prop("tricks", &Dog::tricks)
        .prop("name", &Dog::name);
    registry::class_<Puppy>()
        .base<Dog>()
        .prop("age_weeks", &Puppy::age_weeks);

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

static void test_base_class_properties() {
    Puppy p;

    // found one and two levels up
    CHECK(static_cast<bool>(registry::get<Dog>("legs")));
    CHECK(static_cast<bool>(registry::get<Puppy>("legs")));
    CHECK(static_cast<bool>(registry::get<Puppy>("tricks")));
    CHECK(!registry::get<Puppy>("nope"));
    CHECK(!registry::get<Animal>("tricks")); // lookup never goes down to derived classes

    // usable through the derived class, typed and as text
    CHECK(registry::get<Puppy>("legs").set(&p, 3));
    CHECK(p.legs == 3);
    CHECK(registry::get<Puppy>("legs").get<Puppy, int>(&p) == 3);
    CHECK(registry::get<Puppy>("legs").set(&p, "2"));
    CHECK(p.legs == 2);
    CHECK(registry::get<Puppy>("sound").set(&p, "yip yip"));
    CHECK(p.sound == "yip yip");
    CHECK(registry::get<Puppy>("sound").get<Puppy, std::string>(&p) == "yip yip");
    CHECK(registry::get<Puppy>("tricks").set(&p, 5));
    CHECK(p.tricks == 5);

    // a base that is not at the start of the object
    CHECK(registry::get<Puppy>("tag").set(&p, 77));
    CHECK(p.tag == 77);
    CHECK(p.legs == 2 && p.tricks == 5 && p.age_weeks == 8);
    CHECK(registry::get<Puppy>("tag").get<Puppy, int>(&p) == 77);
    CHECK(registry::get<Dog>("tag").get<Dog, std::string>(static_cast<Dog*>(&p)) == "77");

    // a base class's property taken from the base also accepts a derived object
    const property& legs = registry::get<Animal>("legs");
    CHECK(legs.set(&p, 4));
    CHECK(p.legs == 4);
    const Puppy& cp = p;
    CHECK(legs.get<Puppy, int>(&cp) == 4);

    // the most derived registration of a name wins
    CHECK(registry::get<Puppy>("name").set(&p, "rex"));
    CHECK(p.Dog::name == "rex");
    CHECK(p.Animal::name == "animal");
    CHECK(registry::get<Animal>("name").get<Animal, std::string>(&p) == "animal");

    // a derived class that never registered is not accepted
    Stray s;
    CHECK(!registry::get<Stray>("legs"));
    CHECK(!legs.set(&s, 1));
    CHECK(s.legs == 4);
    CHECK(legs.set(static_cast<Animal*>(&s), 1));
    CHECK(s.legs == 1);

    // a derived class's property does not accept a base object
    Animal a;
    CHECK(!registry::get<Dog>("tricks").set(&a, 1));
}

// A diamond without virtual bases: Top is reached through Left and through Right.
struct Top { int t = 1; };
struct Left : Top { int l = 2; };
struct Right : Top { int r = 3; };
struct Bottom : Left, Right { int b = 4; };

// A chain of classes deeper than for_each keeps without allocating.
template <int N>
struct Chain : Chain<N - 1> { int own = N; };
template <>
struct Chain<0> { int own = 0; int shared = -1; };

template <int N>
static void register_chain() {
    if constexpr (N == 0) {
        registry::class_<Chain<0>>().prop("level0", &Chain<0>::own).prop("shared", &Chain<0>::shared);
    } else {
        register_chain<N - 1>();
        static const std::string name = "level" + std::to_string(N);
        registry::class_<Chain<N>>().template base<Chain<N - 1>>()
            .prop(name.c_str(), &Chain<N>::own)
            .prop("shared", &Chain<N>::own);
    }
}

static void test_lookup_by_string_view() {
    registry::class_<Point>().prop("x", &Point::x);
    const std::string name = "x";
    CHECK(registry::get<Point>(name));
    CHECK(registry::get<Point>(std::string_view("x")));
    CHECK(&registry::get<Point>(name) == &registry::get<Point>("x"));
    // Only the first two characters name the property; the rest must be ignored or rejected as a whole.
    CHECK(!registry::get<Point>(std::string_view("xy")));
    CHECK(registry::get<Point>(std::string_view("xy", 1)));
    CHECK(!registry::get<Point>(std::string_view()));
    CHECK(!registry::get<const Stray>("legs"));
}

static void test_for_each_diamond() {
    registry::class_<Top>().prop("t", &Top::t);
    registry::class_<Left>().base<Top>().prop("l", &Left::l);
    registry::class_<Right>().base<Top>().prop("r", &Right::r);
    registry::class_<Bottom>().base<Left>().base<Right>().prop("b", &Bottom::b);

    std::vector<std::string> names;
    registry::for_each<Bottom>([&](const property& p) { names.push_back(p.name); });
    CHECK(names == std::vector<std::string>{"b", "l", "t", "r"});

    // "t" is found through Left, the first base registered.
    Bottom obj;
    obj.Left::t = 10;
    obj.Right::t = 20;
    CHECK(registry::get<Bottom>("t").get<Bottom, int>(&obj) == 10);
}

static void test_for_each_deep_chain() {
    register_chain<19>();
    int count = 0, shared = 0;
    const std::type_info* shared_owner = nullptr;
    registry::for_each<Chain<19>>([&](const property& p) {
        ++count;
        if (p.name == "shared") { ++shared; shared_owner = &p.owner_type; }
    });
    CHECK(count == 21); // level0..level19 and one "shared"
    CHECK(shared == 1);
    CHECK(shared_owner && *shared_owner == typeid(Chain<19>));

    Chain<19> obj;
    CHECK(registry::get<Chain<19>>("level0").get<Chain<19>, int>(&obj) == 0);
    CHECK(registry::get<Chain<19>>("level7").set(&obj, 77));
    CHECK(static_cast<Chain<7>&>(obj).own == 77);
}

static void test_for_each() {
    std::vector<std::string> names;
    const std::type_info* name_owner = nullptr;
    registry::for_each<Puppy>([&](const property& p) {
        names.push_back(p.name);
        if (p.name == "name") name_owner = &p.owner_type;
    });
    // own first, then each base in turn; "name" is reported once, from Dog
    const std::vector<std::string> expected = { "age_weeks", "name", "tricks", "legs", "sound", "tag" };
    CHECK(names == expected);
    CHECK(name_owner && *name_owner == typeid(Dog));

    // every property it reports is usable through the class it was asked about
    Puppy p;
    int usable = 0;
    registry::for_each<Puppy>([&](const property& prop) {
        if (!prop.get<Puppy, std::string>(&p).empty()) ++usable;
    });
    CHECK(usable == 6);

    int count = 0;
    registry::for_each<Stray>([&](const property&) { ++count; });
    CHECK(count == 0);
}

static void test_is_read_only() {
    props::registry::class_<Point>().prop("x", &Point::x).prop("y_ro", &Point::y, true);
    CHECK(!props::registry::get<Point>("x").is_read_only());
    CHECK(props::registry::get<Point>("y_ro").is_read_only());
    CHECK(props::registry::get<Point>("no_such").is_read_only());
}

void test_auto_register() {
    CHECK(Auto::reg_calls == 1); // ran before main, once
    Auto a;
    Auto b;
    CHECK(Auto::reg_calls == 1);
    CHECK(registry::get<Auto>("n").set(&a, 3));
    CHECK(a.n == 3 && b.n == 0);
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
    test_base_class_properties();
    test_for_each();
    test_is_read_only();
    test_auto_register();
    test_wrong_owner_is_rejected();
    test_cross_type_numeric();
    test_bool_and_char();
    test_read_only();
    test_reference_getter();
    test_non_streamable_value();
    CHECK(other_tu_lookup() == 7);

    test_lookup_by_string_view();
    test_for_each_diamond();
    test_for_each_deep_chain();

    registry::Clear();
    CHECK(!registry::get<S>("i"));

    // After Clear nothing is left, base classes included, and classes can be registered again.
    CHECK(!registry::get<Puppy>("legs"));
    int left = 0;
    registry::for_each<Puppy>([&](const property&) { ++left; });
    CHECK(left == 0);
    registry::class_<Point>().prop("x", &Point::x);
    Point again;
    CHECK(registry::get<Point>("x").set(&again, 5) && again.x == 5);
    CHECK(!registry::get<Point>("y_ro"));

    if (failures) {
        std::cout << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "all checks passed\n";
    return 0;
}
