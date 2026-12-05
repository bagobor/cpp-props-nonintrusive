// Self-checking tests. No framework: each CHECK prints on failure and the
// process exits non-zero if any failed.
#include <props/props.h>

#include <algorithm>
#include <any>
#include <clocale>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <string>
#include <type_traits>
#include <string_view>
#include <vector>

using props::class_info;
using props::object_ref;
using props::property;
using props::typed_property;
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

// The value type of an accessor: typed_property, bound_property and
// property::holder_as refuse anything this trait refuses.
static_assert(props::aux::is_plain_value<int>::value && props::aux::is_plain_value<std::string>::value, "a plain value type");
static_assert(props::aux::is_plain_value<const char*>::value, "a pointer to const is a plain value");
static_assert(!props::aux::is_plain_value<const int>::value && !props::aux::is_plain_value<volatile int>::value, "no const, no volatile");
static_assert(!props::aux::is_plain_value<int&>::value && !props::aux::is_plain_value<const std::string&>::value, "no reference");
static_assert(!props::aux::is_plain_value<int&&>::value, "no reference");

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

struct Unregistered { int v = 0; };

struct Trio : Animal, Chain<19>, Tagged { int own = 7; };

struct Twice : Tagged { int a = 1; int b = 2; int c = 3; };

// for_each visits the properties in name order, and sees a property that was
// registered again under the same name, with or without a base class.
static void test_for_each_after_reregistration() {
    registry::class_<Twice>().prop("z", &Twice::a).prop("m", &Twice::b).prop("a", &Twice::c);
    registry::class_<Twice>().prop("m", &Twice::c, true);

    for (int with_base = 0; with_base < 2; ++with_base) {
        if (with_base) registry::class_<Twice>().base<Tagged>(); // only to take the other path
        std::string order;
        int seen = 0;
        registry::for_each<Twice>([&](const property& p) {
            ++seen;
            if (p.owner_type != typeid(Twice)) return;
            order += p.name;
            CHECK(&p == &registry::get<Twice>(p.name));
            if (p.name == "m") CHECK(p.is_read_only());
        });
        CHECK(order == "amz");
        CHECK(seen == 3 + with_base);
        int by_info = 0;
        registry::type_of<Twice>().for_each([&](const property&) { ++by_info; });
        CHECK(by_info == seen);
    }
}

static void test_hashed_name() {
    using namespace props::literals;

    // The hash of a literal is a constant expression and equals the run-time hash.
    static_assert("value"_name.hash == props::name_index::hash("value"), "same hash at compile time");
    static_assert(""_name.hash != "a"_name.hash && "a"_name.hash != "aa"_name.hash && "ab"_name.hash != "ba"_name.hash,
        "short names hash apart");
    const char* const texts[] = { "", "a", "ab", "abc", "abcd", "abcde", "abcdefgh", "abcdefghi", "a name of more than sixteen characters" };
    constexpr std::uint32_t at_compile_time[] = {
        ""_name.hash, "a"_name.hash, "ab"_name.hash, "abc"_name.hash, "abcd"_name.hash, "abcde"_name.hash,
        "abcdefgh"_name.hash, "abcdefghi"_name.hash, "a name of more than sixteen characters"_name.hash };
    for (std::size_t i = 0; i < sizeof texts / sizeof texts[0]; ++i) {
        const std::string runtime_text = texts[i]; // not a literal: hashed when the program runs
        CHECK(props::name_index::hash(runtime_text) == at_compile_time[i]);
    }

    S s;
    const property& i = registry::get<S>("i"_name);
    CHECK(i && &i == &registry::get<S>("i"));
    CHECK(i.set(&s, 21) && s.i == 21);
    CHECK(&registry::get<S>("name"_name) == &registry::get<S>("name"));
    CHECK(!registry::get<S>("nope"_name));
    CHECK(!registry::get<Unregistered>("i"_name));

    // Through base classes and through a class_info.
    CHECK(&registry::get<Puppy>("legs"_name) == &registry::get<Animal>("legs"));
    CHECK(&registry::type_of<Puppy>().get("tag"_name) == &registry::get<Tagged>("tag"));
    CHECK(!class_info().get("tag"_name));

    // A hashed_name made from text that is not a literal works the same.
    const std::string text = "flag";
    CHECK(&registry::get<S>(props::hashed_name(text)) == &registry::get<S>("flag"));
}

static void test_typed_property() {
    S s;
    const typed_property<S, int> i = registry::get<S, int>("i");
    CHECK(i && !i.is_read_only());
    CHECK(i.get(&s) == 1);
    CHECK(i.set(&s, 5) && s.i == 5 && i.get(&s) == 5);

    using namespace props::literals;
    CHECK(registry::get<S, int>("i"_name).get(&s) == 5);
    CHECK(registry::get<S, int>(std::string("i")).get(&s) == 5);

    const typed_property<S, std::string> text = registry::get<S, std::string>("s");
    CHECK(text.set(&s, "typed") && s.s == "typed" && text.get(&s) == "typed");

    // Getter and setter, getter only, const member, registered read-only.
    const typed_property<S, std::string> name = registry::get<S, std::string>("name");
    CHECK(name.set(&s, "carol") && s.name_ == "carol" && name.get(&s) == "carol");
    const typed_property<S, int> twice = registry::get<S, int>("twice");
    CHECK(twice && twice.is_read_only() && twice.get(&s) == 10 && !twice.set(&s, 1));
    const typed_property<S, float> k = registry::get<S, float>("k");
    CHECK(k && k.is_read_only() && k.get(&s) == 10.0f && !k.set(&s, 1.0f));
    const typed_property<S, int> ro = registry::get<S, int>("ro");
    CHECK(ro && ro.is_read_only() && ro.get(&s) == 3 && !ro.set(&s, 1) && s.ro == 3);

    // The value type must match exactly: nothing is converted.
    CHECK(!registry::get<S, long>("i"));
    CHECK(!registry::get<S, double>("i"));
    CHECK(!registry::get<S, std::string>("i"));
    CHECK(!registry::get<S, int>("nope"));
    CHECK(!registry::get<S, int>(static_cast<const char*>(nullptr)));
    CHECK(!registry::get<Unregistered, int>("i"));

    // An empty one, and a null owner, fail quietly.
    const typed_property<S, int> empty;
    CHECK(!empty && empty.is_read_only());
    CHECK(empty.get(&s) == 0 && !empty.set(&s, 1));
    S* none = nullptr;
    CHECK(i.get(none) == 0 && !i.set(none, 1));

    // A property of a base class, one and two levels up, and of a second base.
    Dog d;
    const typed_property<Dog, int> legs = registry::get<Dog, int>("legs");
    CHECK(legs && legs.get(&d) == 4 && legs.set(&d, 3) && d.legs == 3);
    const typed_property<Dog, int> tag = registry::get<Dog, int>("tag");
    CHECK(tag && tag.set(&d, 9) && d.tag == 9 && tag.get(&d) == 9);
    Puppy pup;
    const typed_property<Puppy, int> pup_tag = registry::get<Puppy, int>("tag");
    CHECK(pup_tag && pup_tag.set(&pup, 6) && pup.tag == 6 && pup_tag.get(&pup) == 6);
    CHECK(pup.legs == 4 && pup.tricks == 0 && pup.age_weeks == 8); // nothing else was written
    const typed_property<Puppy, std::string> pup_name = registry::get<Puppy, std::string>("name");
    CHECK(pup_name.get(&pup) == "dog"); // Dog's name hides Animal's

    // Made from a property of an unrelated class: empty.
    CHECK(!typed_property<Dog, int>(registry::get<S>("i")));
    CHECK(!typed_property<Animal, int>(registry::get<Dog>("tricks"))); // an Animal is not a Dog
    CHECK(typed_property<Dog, int>(registry::get<Animal>("legs")).get(&d) == 3);

    // A base further away than the handle records is still reached.
    Chain<19> deep;
    const typed_property<Chain<19>, int> far = registry::get<Chain<19>, int>("level0");
    CHECK(far);
    CHECK(far.set(&deep, 77) && far.get(&deep) == 77);
    CHECK(registry::get<Chain<19>>("level0").get<Chain<19>, int>(&deep) == 77);

    // Three bases: the search passes two bases that do not lead to the
    // property's class, and neither of the later ones starts where a Trio does.
    registry::class_<Trio>().base<Animal>().base<Chain<19>>().base<Tagged>().prop("own", &Trio::own);
    Trio trio;
    const typed_property<Trio, int> trio_tag = registry::get<Trio, int>("tag");
    CHECK(trio_tag && trio_tag.set(&trio, 31) && trio.tag == 31 && trio_tag.get(&trio) == 31);
    const typed_property<Trio, int> trio_far = registry::get<Trio, int>("level0"); // twenty levels away
    CHECK(trio_far && trio_far.set(&trio, 41) && trio_far.get(&trio) == 41);
    CHECK(static_cast<Chain<0>&>(trio).own == 41);
    const typed_property<Trio, int> trio_near = registry::get<Trio, int>("level19");
    CHECK(trio_near && trio_near.set(&trio, 51) && static_cast<Chain<19>&>(trio).own == 51);
    CHECK(trio.legs == 4 && trio.tag == 31 && trio.own == 7);
    Trio* no_trio = nullptr;
    CHECK(trio_tag.get(no_trio) == 0 && !trio_tag.set(no_trio, 1) && trio_far.get(no_trio) == 0);
}

// An enum with a text form of its own.
enum class Mood { calm, loud };
static std::ostream& operator<<(std::ostream& os, Mood m) { return os << (m == Mood::loud ? "loud" : "calm"); }
static std::istream& operator>>(std::istream& is, Mood& m) {
    std::string word;
    if (is >> word) {
        if (word == "calm") m = Mood::calm;
        else if (word == "loud") m = Mood::loud;
        else is.setstate(std::ios::failbit);
    }
    return is;
}
struct Moody { Mood mood = Mood::calm; };

struct Precise { long double v = 0; };

// A class that holds one base twice, not virtually: six levels away through
// its first base and two through its second.
struct Held { int v = 0; };
struct Far1 : Held {};
struct Far2 : Far1 {};
struct Far3 : Far2 {};
struct Far4 : Far3 {};
struct Far5 : Far4 {};
struct Near : Held {};
struct Both : Far5, Near {};

// Four levels above a class whose first base does not lead to Held and
// whose second holds it twice: the way branches after the steps an
// accessor records.
struct Fork : Tagged, Both {};
struct Fork1 : Fork {};
struct Fork2 : Fork1 {};
struct Fork3 : Fork2 {};
struct Fork4 : Fork3 {};

static void test_bound_property() {
    using props::bind_property;
    using props::bound_property;

    // Registered on a base, reached from a class three bases down.
    Chain<3> c;
    const class_info type = registry::type_of<Chain<3>>();
    const property& level0 = type.get("level0");
    const bound_property<int> own = bind_property<int>(type, level0);
    CHECK(own && !own.is_read_only());
    static_cast<Chain<0>&>(c).own = 12;
    CHECK(own.get(&c) == 12);
    CHECK(own.get(&c) == level0.get<int>(type.bind(static_cast<void*>(&c))));
    CHECK(own.set(&c, 34) && static_cast<Chain<0>&>(c).own == 34);
    CHECK(level0.get<int>(type.bind(static_cast<void*>(&c))) == 34);
    CHECK(static_cast<Chain<1>&>(c).own == 1 && static_cast<Chain<2>&>(c).own == 2 && c.own == 3); // nothing else was written
    const Chain<3>& cc = c;
    CHECK(own.get(&cc) == 34); // reading needs no pointer to non-const

    // The class's own property.
    const bound_property<int> level3 = bind_property<int>(type, type.get("level3"));
    CHECK(level3 && level3.get(&c) == 3 && level3.set(&c, 30) && c.own == 30);

    // A second base does not start where the object does.
    Dog d;
    const class_info dog = registry::type_of<Dog>();
    const bound_property<int> tag = bind_property<int>(dog, dog.get("tag"));
    CHECK(tag && tag.set(&d, 9) && d.tag == 9 && tag.get(&d) == 9);
    Puppy pup;
    const class_info puppy = registry::type_of<Puppy>();
    const bound_property<int> pup_tag = bind_property<int>(puppy, puppy.get("tag"));
    CHECK(pup_tag && pup_tag.set(&pup, 6) && pup.tag == 6 && pup_tag.get(&pup) == 6);
    CHECK(pup.legs == 4 && pup.tricks == 0 && pup.age_weeks == 8);
    const bound_property<std::string> pup_name = bind_property<std::string>(puppy, puppy.get("name"));
    CHECK(pup_name && pup_name.get(&pup) == "dog" && pup_name.set(&pup, "rex") && static_cast<Dog&>(pup).name == "rex");
    // A property of a base, bound through the derived class it was not looked up in.
    CHECK(bind_property<int>(dog, registry::get<Animal>("legs")).get(&d) == 4);

    // A base further away than the accessor records is still reached.
    Chain<19> deep;
    const class_info deep_type = registry::type_of<Chain<19>>();
    const bound_property<int> far = bind_property<int>(deep_type, deep_type.get("level0"));
    CHECK(far && far.set(&deep, 77) && far.get(&deep) == 77 && static_cast<Chain<0>&>(deep).own == 77);
    Trio trio; // three bases; registered by test_typed_property
    const class_info trio_type = registry::type_of<Trio>();
    const bound_property<int> trio_far = bind_property<int>(trio_type, trio_type.get("level0"));
    CHECK(trio_far && trio_far.set(&trio, 41) && static_cast<Chain<0>&>(trio).own == 41 && trio_far.get(&trio) == 41);
    const bound_property<int> trio_tag = bind_property<int>(trio_type, trio_type.get("tag"));
    CHECK(trio_tag && trio_tag.set(&trio, 31) && trio.tag == 31 && trio.legs == 4 && trio.own == 7);

    // A base held twice. The first base leads to it, too far away to record;
    // the second is near. Every access still goes through the first, as
    // property::get does, and not to the other one.
    registry::class_<Held>().prop("v", &Held::v);
    registry::class_<Far1>().base<Held>();
    registry::class_<Far2>().base<Far1>();
    registry::class_<Far3>().base<Far2>();
    registry::class_<Far4>().base<Far3>();
    registry::class_<Far5>().base<Far4>();
    registry::class_<Near>().base<Held>();
    registry::class_<Both>().base<Far5>().base<Near>();
    Both both;
    static_cast<Far5&>(both).v = 1;
    static_cast<Near&>(both).v = 2;
    const class_info both_type = registry::type_of<Both>();
    const property& held = both_type.get("v");
    CHECK(held.get<int>(both_type.bind(static_cast<void*>(&both))) == 1);
    const bound_property<int> held_bound = bind_property<int>(both_type, held);
    CHECK(held_bound && held_bound.get(&both) == 1);
    CHECK(held_bound.set(&both, 5) && static_cast<Far5&>(both).v == 5 && static_cast<Near&>(both).v == 2);
    const typed_property<Both, int> held_typed = registry::get<Both, int>("v");
    CHECK(held_typed && held_typed.get(&both) == 5);
    CHECK(held_typed.set(&both, 6) && static_cast<Far5&>(both).v == 6 && static_cast<Near&>(both).v == 2);
    // The way branches past the four recorded steps, and still ends where
    // property::get ends.
    registry::class_<Fork>().base<Tagged>().base<Both>();
    registry::class_<Fork1>().base<Fork>();
    registry::class_<Fork2>().base<Fork1>();
    registry::class_<Fork3>().base<Fork2>();
    registry::class_<Fork4>().base<Fork3>();
    Fork4 fork;
    static_cast<Far5&>(fork).v = 1;
    static_cast<Near&>(fork).v = 2;
    const class_info fork_type = registry::type_of<Fork4>();
    CHECK(held.get<int>(fork_type.bind(static_cast<void*>(&fork))) == 1);
    const bound_property<int> fork_bound = bind_property<int>(fork_type, fork_type.get("v"));
    CHECK(fork_bound && fork_bound.get(&fork) == 1);
    CHECK(fork_bound.set(&fork, 3) && static_cast<Far5&>(fork).v == 3 && static_cast<Near&>(fork).v == 2);
    const typed_property<Fork4, int> fork_typed = registry::get<Fork4, int>("v");
    CHECK(fork_typed && fork_typed.get(&fork) == 3);
    CHECK(fork_typed.set(&fork, 4) && static_cast<Far5&>(fork).v == 4 && static_cast<Near&>(fork).v == 2 && fork.tag == 0);
    // From the near side there is one way, and it is recorded.
    Near near;
    CHECK(bind_property<int>(registry::type_of<Near>(), held).set(&near, 8) && near.v == 8);

    // Getter and setter, getter only, const member, registered read-only.
    S s;
    const class_info s_type = registry::type_of<S>();
    const bound_property<std::string> name = bind_property<std::string>(s_type, s_type.get("name"));
    CHECK(name && name.set(&s, "carol") && s.name_ == "carol" && name.get(&s) == "carol");
    const bound_property<int> twice = bind_property<int>(s_type, s_type.get("twice"));
    CHECK(twice && twice.is_read_only() && twice.get(&s) == 2 && !twice.set(&s, 1));
    const bound_property<float> k = bind_property<float>(s_type, s_type.get("k"));
    CHECK(k && k.is_read_only() && k.get(&s) == 10.0f && !k.set(&s, 1.0f));
    const bound_property<int> ro = bind_property<int>(s_type, s_type.get("ro"));
    CHECK(ro && ro.is_read_only() && !ro.set(&s, 1) && s.ro == 3);

    // The value type must match exactly: nothing is converted.
    CHECK(!bind_property<long>(type, level0));
    CHECK(!bind_property<double>(type, level0));
    CHECK(!bind_property<std::string>(type, level0));
    // The class must have the property.
    CHECK(!bind_property<int>(registry::type_of<Animal>(), registry::get<Dog>("tricks"))); // an Animal is not a Dog
    CHECK(!bind_property<int>(s_type, level0));
    CHECK(!bind_property<int>(type, type.get("nope")));
    CHECK(!bind_property<int>(class_info(), level0));
    CHECK(!bind_property<int>(registry::type_of<Unregistered>(), level0));

    // An invalid one, and a null object, fail quietly.
    const bound_property<int> none;
    CHECK(!none && none.is_read_only() && none.get(&c) == 0 && !none.set(&c, 1));
    const bound_property<long> wrong = bind_property<long>(type, level0);
    CHECK(wrong.get(&c) == 0 && !wrong.set(&c, 1) && static_cast<Chain<0>&>(c).own == 34);
    CHECK(own.get(nullptr) == 0 && !own.set(nullptr, 1));
}

// A program that sets a C locale with a decimal comma still reads and writes
// numbers with a '.'. Skipped where no such locale is installed.
static void test_parse_in_comma_locale() {
    const char* const saved = std::setlocale(LC_NUMERIC, nullptr);
    const std::string before = saved ? saved : "C";
    const char* comma = nullptr;
    for (const char* name : {"de_DE.UTF-8", "de_DE.utf8", "fr_FR.UTF-8", "fr_FR.utf8", "de_DE", "German_Germany.1252"}) {
        if (std::setlocale(LC_NUMERIC, name) && std::string(std::localeconv()->decimal_point) == ",") { comma = name; break; }
    }
    if (!comma) {
        std::setlocale(LC_NUMERIC, before.c_str());
        std::cout << "test_parse_in_comma_locale: skipped, no locale with a decimal comma\n";
        return;
    }
    const property& d = registry::get<S>("d");
    const property& f = registry::get<S>("f");
    const std::any half = d.parse("1.5");
    CHECK(half.has_value() && std::any_cast<double>(half) == 1.5);
    CHECK(!d.parse("1,5").has_value());
    CHECK(std::any_cast<float>(f.parse("-2.25e1")) == -22.5f && std::any_cast<float>(f.parse("3")) == 3.0f);
    CHECK(props::aux::to_text(1.5) == "1.5");
    S s;
    CHECK(d.set(&s, "0.25") && s.d == 0.25);
    std::setlocale(LC_NUMERIC, before.c_str());
}

static void test_parse() {
    const std::any half = registry::get<S>("f").parse("0.5");
    CHECK(half.type() == typeid(float) && std::any_cast<float>(half) == 0.5f);
    CHECK(!registry::get<S>("f").parse("nope").has_value());
    CHECK(!registry::get<S>("f").parse("").has_value());
    CHECK(!registry::get<S>("f").parse("0.5 and more").has_value());

    // Whitespace around a value is refused, by parse and by set alike. A
    // string keeps it, and one character of it is the value of a char.
    CHECK(!registry::get<S>("f").parse(" 0.5").has_value());
    CHECK(!registry::get<S>("f").parse("\t0.5").has_value());
    CHECK(!registry::get<S>("f").parse("0.5 ").has_value());
    CHECK(!registry::get<S>("i").parse(" 5").has_value());
    CHECK(!registry::get<S>("i").parse("5 ").has_value());
    const std::any spaced = registry::get<S>("s").parse(" kept ");
    CHECK(spaced.type() == typeid(std::string) && std::any_cast<std::string>(spaced) == " kept ");
    const std::any space = registry::get<S>("c").parse(" ");
    CHECK(space.type() == typeid(char) && std::any_cast<char>(space) == ' ');
    CHECK(!registry::get<S>("c").parse(" x").has_value());
    S target;
    CHECK(!registry::get<S>("f").set(&target, " 0.5") && target.f == 0);
    CHECK(!registry::get<S>("d").set(&target, " 0.5") && target.d == 0);

    // A floating-point value is a decimal number and nothing strtod would
    // add to that.
    const property& f = registry::get<S>("f");
    const property& d = registry::get<S>("d");
    for (const char* good : {"0", "-0", "+1", ".5", "5.", "1e3", "1E3", "-1.5e-3", "+.5e+1"}) CHECK(f.parse(good).has_value() && d.parse(good).has_value());
    for (const char* bad : {"", "+", ".", "e3", "1e", "1e+", "1.2.3", "--1", "0x10", "1f", "1,5", "infinity", "INF", "NaN", "nan(1)", "-nan"})
        CHECK(!f.parse(bad).has_value() && !d.parse(bad).has_value());
    CHECK(std::any_cast<float>(f.parse("+.5e+1")) == 5.0f && std::any_cast<double>(d.parse("-1.5e-3")) == -1.5e-3);

    // Too large, and too small to be anything but zero. The smallest values
    // a type holds come back from their text.
    CHECK(!f.parse("1e39").has_value() && d.parse("1e39").has_value() && !d.parse("1e999").has_value());
    CHECK(!f.parse("1e-999").has_value() && !d.parse("1e-999").has_value());
    for (float tiny : {std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::min(), -std::numeric_limits<float>::denorm_min(),
                       std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()}) {
        const std::any back = f.parse(props::aux::to_text(tiny));
        CHECK(back.has_value() && std::any_cast<float>(back) == tiny);
    }
    for (double tiny : {std::numeric_limits<double>::denorm_min(), std::numeric_limits<double>::min(), std::numeric_limits<double>::max()}) {
        const std::any back = d.parse(props::aux::to_text(tiny));
        CHECK(back.has_value() && std::any_cast<double>(back) == tiny);
    }

    // What is not a finite number has one spelling, and reads back.
    const float inf = std::numeric_limits<float>::infinity();
    CHECK(props::aux::to_text(inf) == "inf" && props::aux::to_text(-inf) == "-inf");
    CHECK(props::aux::to_text(std::numeric_limits<double>::quiet_NaN()) == "nan" && props::aux::to_text(-std::numeric_limits<double>::quiet_NaN()) == "nan");
    CHECK(std::any_cast<float>(f.parse("inf")) == inf && std::any_cast<float>(f.parse("+inf")) == inf && std::any_cast<float>(f.parse("-inf")) == -inf);
    const std::any not_a_number = d.parse("nan");
    CHECK(not_a_number.type() == typeid(double) && std::any_cast<double>(not_a_number) != std::any_cast<double>(not_a_number));
    CHECK(f.set(&target, std::numeric_limits<double>::infinity()) && target.f == inf); // a double into a float, through text
    target.d = -std::numeric_limits<double>::infinity();
    float narrow = 0;
    CHECK(d.try_get(&target, narrow) && narrow == -inf);
    int whole = 7;
    CHECK(!d.try_get(&target, whole) && whole == 7); // an int holds no infinity

    const std::any number = registry::get<S>("i").parse("-42");
    CHECK(number.type() == typeid(int) && std::any_cast<int>(number) == -42);
    CHECK(!registry::get<S>("i").parse("4.5").has_value());
    CHECK(!registry::get<S>("sh").parse("70000").has_value()); // a short cannot hold it
    const std::any text = registry::get<S>("s").parse("two words");
    CHECK(text.type() == typeid(std::string) && std::any_cast<std::string>(text) == "two words");
    const std::any flag = registry::get<S>("flag").parse("true");
    CHECK(flag.type() == typeid(bool) && std::any_cast<bool>(flag));

    // The value's type is the property's, whatever the registration: an
    // accessor pair, and a property that cannot be written.
    const std::any name = registry::get<S>("name").parse("dave");
    CHECK(name.type() == typeid(std::string) && std::any_cast<std::string>(name) == "dave");
    const std::any k = registry::get<S>("k").parse("2.5");
    CHECK(k.type() == typeid(float) && std::any_cast<float>(k) == 2.5f);

    // An enum with stream operators.
    registry::class_<Moody>().prop("mood", &Moody::mood);
    const property& mood = registry::get<Moody>("mood");
    const std::any loud = mood.parse("loud");
    CHECK(loud.type() == typeid(Mood) && std::any_cast<Mood>(loud) == Mood::loud);
    CHECK(!mood.parse("angry").has_value());
    CHECK(!mood.parse(" loud").has_value());
    Moody m;
    CHECK(mood.set_any(&m, loud) && m.mood == Mood::loud); // what parse gives, set_any takes

    // A long double reads through strtold, so its own range applies.
    registry::class_<Precise>().prop("v", &Precise::v);
    const property& wide = registry::get<Precise>("v");
    const std::any one_and_half = wide.parse("1.5");
    CHECK(one_and_half.type() == typeid(long double) && std::any_cast<long double>(one_and_half) == 1.5L);
    CHECK(std::any_cast<long double>(wide.parse("-inf")) == -std::numeric_limits<long double>::infinity());
    CHECK(!wide.parse("0x10").has_value() && !wide.parse("1e99999").has_value() && !wide.parse("1e-99999").has_value());
    const long double widest = std::numeric_limits<long double>::max();
    const std::any back = wide.parse(props::aux::to_text(widest));
    CHECK(back.has_value() && std::any_cast<long double>(back) == widest);
    // Past the range of a double, but inside an 80-bit long double where there is one.
    CHECK(wide.parse("1e400").has_value() == (std::numeric_limits<long double>::max_exponent10 > 400));

    // No text form, and no property.
    CHECK(!registry::get<S>("pt").parse("1 2").has_value());
    CHECK(!registry::get<S>("nope").parse("1").has_value());
}

struct Wide { int v = 0; };

// Many names of every length, so the name table grows several times and
// names collide in it.
static void test_many_names() {
    auto wide = registry::class_<Wide>();
    std::vector<std::string> names = { "", "q", "ab", "abc", "abcd", "abcdefgh", "abcdefghi" };
    for (int i = 0; i < 300; ++i) names.push_back("p" + std::to_string(i) + std::string(static_cast<std::size_t>(i % 23), 'x'));
    for (const std::string& n : names) wide.prop(n.c_str(), &Wide::v);

    int not_found = 0, wrong = 0, false_hits = 0;
    for (const std::string& n : names) {
        const property& p = registry::get<Wide>(n);
        if (!p) ++not_found;
        else if (p.name != n) ++wrong;
        if (registry::get<Wide>(n + "!")) ++false_hits;
        if (registry::get<Wide>("!" + n)) ++false_hits;
    }
    CHECK(not_found == 0);
    CHECK(wrong == 0);
    CHECK(false_hits == 0);
    CHECK(!registry::get<Wide>("p300"));
    CHECK(!registry::get<Wide>("ba"));
    CHECK(!registry::get<Wide>("abcdefgi"));

    std::size_t visited = 0;
    registry::for_each<Wide>([&](const property&) { ++visited; });
    CHECK(visited == names.size());

    // Registering a name again replaces the property and adds nothing.
    CHECK(!registry::get<Wide>("p7xxxxxxx").is_read_only());
    wide.prop("p7xxxxxxx", &Wide::v, true);
    CHECK(registry::get<Wide>("p7xxxxxxx").is_read_only());
    visited = 0;
    registry::for_each<Wide>([&](const property&) { ++visited; });
    CHECK(visited == names.size());
    Wide w;
    CHECK(registry::get<Wide>("p299").set(&w, 4) && w.v == 4);
}

struct Impostor { int v = 0; };

static void test_named_classes() {
    registry::class_<Animal>("Animal");
    registry::class_<Dog>("Dog");

    const class_info dog = registry::find("Dog");
    CHECK(dog);
    CHECK(dog.is<Dog>() && !dog.is<Animal>());
    CHECK(dog.name() == "Dog");
    CHECK(dog.type() == typeid(Dog));
    CHECK(dog == registry::type_of<Dog>());
    CHECK(dog == registry::type_of(typeid(Dog)));
    CHECK(dog == registry::find(std::string("Dog")));
    CHECK(dog != registry::find("Animal"));

    CHECK(!registry::find("Cat"));
    CHECK(!registry::find(static_cast<const char*>(nullptr)));
    CHECK(!registry::find(""));
    CHECK(!registry::type_of<Unregistered>());
    CHECK(!registry::type_of(typeid(Unregistered)));
    const class_info none;
    CHECK(!none && none.name().empty() && !none.get("legs"));
    CHECK(none.type() == typeid(props::void_type));

    // Registered without a name: found by type, not by name.
    CHECK(registry::type_of<S>() && registry::type_of<S>().name().empty());

    // Naming a class again keeps its properties.
    CHECK(dog.get("tricks") && &dog.get("tricks") == &registry::get<Dog>("tricks"));
    CHECK(dog.get("legs") && &dog.get("legs") == &registry::get<Dog>("legs"));
    CHECK(!dog.get("nope"));
    CHECK(!dog.get(static_cast<const char*>(nullptr)));

    std::vector<std::string> by_info, by_type;
    dog.for_each([&](const property& p) { by_info.push_back(p.name); });
    registry::for_each<Dog>([&](const property& p) { by_type.push_back(p.name); });
    CHECK(!by_info.empty() && by_info == by_type);

    std::vector<std::string> bases;
    dog.for_each_base([&](class_info b) { bases.push_back(b.name()); });
    CHECK(bases == std::vector<std::string>{ "Animal", "" }); // Tagged has no name

    // A class has one name.
    registry::class_<Dog>("Hound");
    CHECK(!registry::find("Dog"));
    CHECK(registry::find("Hound").is<Dog>());
    registry::class_<Dog>("Dog");
    CHECK(!registry::find("Hound"));
    CHECK(registry::find("Dog").is<Dog>());

    // A name belongs to the class that took it last.
    registry::class_<Impostor>("Dog").prop("v", &Impostor::v);
    CHECK(registry::find("Dog").is<Impostor>());
    CHECK(registry::type_of<Dog>().name().empty());
    registry::class_<Impostor>("");
    CHECK(!registry::find("Dog"));
    registry::class_<Dog>("Dog");
    CHECK(registry::find("Dog").is<Dog>());
    CHECK(registry::type_of<Impostor>().name().empty());

    int classes = 0, dogs = 0, unnamed = 0;
    registry::for_each_class([&](class_info c) {
        ++classes;
        if (c.is<Dog>()) ++dogs;
        if (c.name().empty()) ++unnamed;
    });
    CHECK(dogs == 1);
    CHECK(unnamed > 0 && classes - unnamed == 2); // Animal and Dog
}

static void test_object_ref() {
    Dog d;
    const object_ref r = &d;
    CHECK(r);
    CHECK(r.type().is<Dog>());
    CHECK(!r.is_const());
    CHECK(r.data() == &d);

    CHECK(r.set("tricks", 3) && d.tricks == 3);
    CHECK(r.get<int>("tricks") == 3);
    CHECK(r.get<int>("legs") == 4);
    CHECK(r.set("tag", 9) && d.tag == 9); // Tagged is the second base: the pointer must be adjusted
    CHECK(r.get<int>("tag") == 9);
    CHECK(r.set("sound", "woof") && d.sound == "woof");
    CHECK(r.get<std::string>("name") == "dog"); // Dog's own name hides Animal's

    // Conversions behave as with a typed pointer.
    CHECK(r.set("tricks", "12") && d.tricks == 12);
    CHECK(r.get<std::string>("tricks") == "12");
    CHECK(!r.set("tricks", "many") && d.tricks == 12);
    CHECK(!r.set("tricks", 2.5) && d.tricks == 12);
    int out = -1;
    CHECK(!r.try_get("nope", out) && out == -1);
    CHECK(!r.set("nope", 1));

    // The property's own calls take an object_ref too.
    const property& tricks = registry::get<Dog>("tricks");
    CHECK(tricks.set(r, 7) && d.tricks == 7);
    CHECK(tricks.get<int>(r) == 7);
    CHECK(tricks.get<int>(&d) == 7);
    CHECK(tricks.try_get(r, out) && out == 7);

    // An object_ref to const reads and does not write.
    const Dog cd;
    const object_ref cr = &cd;
    CHECK(cr && cr.is_const());
    CHECK(cr.get<int>("legs") == 4);
    CHECK(!cr.set("tricks", 1) && cd.tricks == 0);
    CHECK(!tricks.set(cr, 1));

    // Bound from an untyped pointer through the class found by name.
    void* raw = &d;
    const object_ref bound = registry::find("Dog").bind(raw);
    CHECK(bound && bound.type().is<Dog>());
    CHECK(bound.set("tricks", 5) && d.tricks == 5);
    CHECK(bound.set("tag", 11) && d.tag == 11);
    const void* const_raw = &d;
    const object_ref const_bound = registry::find("Dog").bind(const_raw);
    CHECK(const_bound.get<int>("tricks") == 5);
    CHECK(!const_bound.set("tricks", 6) && d.tricks == 5);
    CHECK(!registry::find("Dog").bind(static_cast<void*>(nullptr)));
    CHECK(!class_info().bind(raw));

    // A derived object reaches properties of every level.
    Puppy pup;
    const object_ref pr = &pup;
    CHECK(pr.set("legs", 3) && pup.legs == 3);
    CHECK(pr.set("age_weeks", 10) && pup.age_weeks == 10);

    // Failures.
    const object_ref empty;
    CHECK(!empty && !empty.type());
    CHECK(!empty.set("tricks", 1));
    CHECK(empty.get<int>("tricks") == 0);
    Dog* null_dog = nullptr;
    CHECK(!object_ref(null_dog));
    Unregistered u;
    CHECK(!object_ref(&u));
    CHECK(!registry::get<S>("i").set(r, 1)); // a Dog is not an S
    CHECK(registry::get<S>("i").get<int>(r) == 0);
    Animal a;
    CHECK(!tricks.set(object_ref(&a), 1)); // an Animal is not a Dog
}

static void test_any() {
    S s;
    const object_ref r = &s;

    std::any v = r.get_any("i");
    CHECK(v.type() == typeid(int) && std::any_cast<int>(v) == 1);
    v = r.get_any("s");
    CHECK(v.type() == typeid(std::string) && std::any_cast<std::string>(v) == "init");
    v = r.get_any("k"); // a const member reads as its plain type
    CHECK(v.type() == typeid(float) && std::any_cast<float>(v) == 10.0f);
    v = r.get_any("name"); // a getter returning a const reference
    CHECK(v.type() == typeid(std::string) && std::any_cast<std::string>(v) == "bob");
    v = r.get_any("bx"); // registered on S, stored in its base
    CHECK(v.type() == typeid(int) && std::any_cast<int>(v) == 7);
    CHECK(!r.get_any("nope").has_value());
    CHECK(!object_ref().get_any("i").has_value());
    CHECK(registry::get<S>("i").get_any(&s).type() == typeid(int));
    CHECK(!registry::get<S>("i").get_any(object_ref()).has_value());

    // The exact type.
    CHECK(r.set_any("i", std::any(5)) && s.i == 5);
    CHECK(r.set_any("s", std::any(std::string("text"))) && s.s == "text");
    CHECK(r.set_any("name", std::any(std::string("alice"))) && s.name_ == "alice");
    Point p;
    p.x = 3;
    p.y = 4;
    CHECK(r.set_any("pt", std::any(p)) && s.pt.y == 4); // no text form needed

    // Another arithmetic or string type, when nothing is lost.
    CHECK(r.set_any("d", std::any(3)) && s.d == 3.0);
    CHECK(r.set_any("i", std::any(8.0)) && s.i == 8);
    CHECK(!r.set_any("i", std::any(2.5)) && s.i == 8);
    CHECK(!r.set_any("sh", std::any(100000)) && s.sh == 0);
    CHECK(!r.set_any("u", std::any(-1)) && s.u == 0);
    CHECK(r.set_any("i", std::any(std::string("7"))) && s.i == 7);
    CHECK(r.set_any("i", std::any(std::string_view("9"))) && s.i == 9);
    CHECK(r.set_any("s", std::any("literal")) && s.s == "literal");
    CHECK(r.set_any("s", std::any(42)) && s.s == "42");
    CHECK(r.set_any("flag", std::any(true)) && s.flag);
    CHECK(r.set_any("i", std::any(11LL)) && s.i == 11);
    CHECK(r.set_any("f", std::any(0.5)) && s.f == 0.5f);

    // Failures leave the value alone.
    CHECK(!r.set_any("i", std::any()) && s.i == 11);
    CHECK(!r.set_any("i", std::any(p)) && s.i == 11);
    CHECK(!r.set_any("i", std::any(std::string("x"))) && s.i == 11);
    CHECK(!r.set_any("i", std::any(static_cast<const char*>(nullptr))) && s.i == 11);
    CHECK(!r.set_any("pt", std::any(1)));
    CHECK(!r.set_any("k", std::any(1.0f)) && s.k == 10.0f);  // const member
    CHECK(!r.set_any("ro", std::any(1)) && s.ro == 3);       // registered read-only
    CHECK(!r.set_any("twice", std::any(1)));                 // getter only
    CHECK(!r.set_any("nope", std::any(1)));
    const S cs;
    CHECK(!object_ref(&cs).set_any("i", std::any(5)) && cs.i == 1);
    CHECK(std::any_cast<int>(object_ref(&cs).get_any("i")) == 1);
    Dog d;
    CHECK(!registry::get<S>("i").set_any(&d, std::any(5)));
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
    test_many_names();
    test_for_each_after_reregistration();
    test_hashed_name();
    test_typed_property();
    test_named_classes();
    test_object_ref();
    test_any();
    test_bound_property();
    test_parse();
    test_parse_in_comma_locale();

    registry::Clear();
    CHECK(!registry::get<S>("i"));

    // Names and classes go too.
    CHECK(!registry::find("Dog"));
    CHECK(!registry::type_of<Dog>());
    int classes_left = 0;
    registry::for_each_class([&](class_info) { ++classes_left; });
    CHECK(classes_left == 0);
    Dog after_clear;
    CHECK(!object_ref(&after_clear));
    CHECK(!object_ref(&after_clear).set("tricks", 1));

    // After Clear nothing is left, base classes included, and classes can be registered again.
    CHECK(!registry::get<Puppy>("legs"));
    int left = 0;
    registry::for_each<Puppy>([&](const property&) { ++left; });
    CHECK(left == 0);
    registry::class_<Point>().prop("x", &Point::x);
    Point again;
    CHECK(registry::get<Point>("x").set(&again, 5) && again.x == 5);
    CHECK(!registry::get<Point>("y_ro"));
    CHECK(registry::type_of<Point>() && registry::type_of<Point>().name().empty());
    registry::for_each_class([&](class_info) { ++classes_left; });
    CHECK(classes_left == 1);
    registry::class_<Dog>(); // registered again without a name: the old name must not come back
    CHECK(registry::type_of<Dog>() && !registry::find("Dog"));
    registry::class_<Dog>("Dog");
    CHECK(registry::find("Dog").is<Dog>() && !registry::find("Dog").get("tricks"));

    if (failures) {
        std::cout << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "all checks passed\n";
    return 0;
}
