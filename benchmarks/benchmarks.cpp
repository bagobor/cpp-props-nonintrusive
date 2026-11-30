// Cost of reading and writing one int member in several ways:
//
//   Direct      plain member access, the lower bound
//   Table       a hand-written name -> std::function table
//   Props       this library
//   EnTT        entt::meta, when PROPS_BENCHMARK_ENTT is on
//
// "Cached" means the property was looked up once, outside the loop.
// "ByName" means every iteration looks it up by name first.
// "Ref" means the object is a props::object_ref: its class is known only at
// run time. "Any" means the value travels as a std::any.
#include <props/props.h>

#include <benchmark/benchmark.h>

#include <any>
#include <functional>
#include <string>
#include <unordered_map>

#ifdef PROPS_BENCHMARK_ENTT
#include <entt/entt.hpp>
#endif

namespace {

struct Base {
    int base_value = 3;
};

struct Padding {
    long long pad = 0;
};

struct Object : Padding, Base {
    int value = 1;
    double ratio = 0.5;
    std::string name = "object";
    int a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
};

// A class with a hundred members, for the cost of visiting many properties.
// BIG_ROW(X, r) applies X to the ten members of row r, BIG_ALL(X) to all hundred.
#define BIG_ROW(X, r) X(m##r##0) X(m##r##1) X(m##r##2) X(m##r##3) X(m##r##4) X(m##r##5) X(m##r##6) X(m##r##7) X(m##r##8) X(m##r##9)
#define BIG_ALL(X) BIG_ROW(X, 0) BIG_ROW(X, 1) BIG_ROW(X, 2) BIG_ROW(X, 3) BIG_ROW(X, 4) BIG_ROW(X, 5) BIG_ROW(X, 6) BIG_ROW(X, 7) BIG_ROW(X, 8) BIG_ROW(X, 9)

struct Big {
#define BIG_MEMBER(m) int m = 0;
    BIG_ALL(BIG_MEMBER)
#undef BIG_MEMBER
};

// The table a programmer would write by hand to get access by name.
struct Accessor {
    std::function<int(const Object&)> get;
    std::function<void(Object&, int)> set;
};

const std::unordered_map<std::string, Accessor>& table() {
    static const std::unordered_map<std::string, Accessor> t = {
        { "value", { [](const Object& o) { return o.value; }, [](Object& o, int v) { o.value = v; } } },
        { "a", { [](const Object& o) { return o.a; }, [](Object& o, int v) { o.a = v; } } },
        { "b", { [](const Object& o) { return o.b; }, [](Object& o, int v) { o.b = v; } } },
        { "c", { [](const Object& o) { return o.c; }, [](Object& o, int v) { o.c = v; } } },
        { "d", { [](const Object& o) { return o.d; }, [](Object& o, int v) { o.d = v; } } },
        { "e", { [](const Object& o) { return o.e; }, [](Object& o, int v) { o.e = v; } } },
        { "f", { [](const Object& o) { return o.f; }, [](Object& o, int v) { o.f = v; } } },
    };
    return t;
}

void register_props() {
    static const bool done = [] {
        props::registry::class_<Base>().prop("base_value", &Base::base_value);
        props::registry::class_<Object>("Object")
            .base<Base>()
            .prop("value", &Object::value)
            .prop("ratio", &Object::ratio)
            .prop("name", &Object::name)
            .prop("a", &Object::a).prop("b", &Object::b).prop("c", &Object::c)
            .prop("d", &Object::d).prop("e", &Object::e).prop("f", &Object::f);
        props::registry::class_<Big>("Big")
#define BIG_PROP(m) .prop(#m, &Big::m)
            BIG_ALL(BIG_PROP)
#undef BIG_PROP
            ;
        return true;
    }();
    (void)done;
}

#ifdef PROPS_BENCHMARK_ENTT
using namespace entt::literals;

void register_entt() {
    static const bool done = [] {
        entt::meta<Base>().type("Base"_hs).data<&Base::base_value>("base_value"_hs);
        entt::meta<Object>()
            .type("Object"_hs)
            .base<Base>()
            .data<&Object::value>("value"_hs)
            .data<&Object::ratio>("ratio"_hs)
            .data<&Object::name>("name"_hs)
            .data<&Object::a>("a"_hs).data<&Object::b>("b"_hs).data<&Object::c>("c"_hs)
            .data<&Object::d>("d"_hs).data<&Object::e>("e"_hs).data<&Object::f>("f"_hs);
        entt::meta<Big>().type("Big"_hs)
#define BIG_DATA(m) .data<&Big::m>(entt::hashed_string{#m})
            BIG_ALL(BIG_DATA)
#undef BIG_DATA
            ;
        return true;
    }();
    (void)done;
}
#endif

// ---------------------------------------------------------------- get int

void Get_Direct(benchmark::State& state) {
    Object o;
    benchmark::DoNotOptimize(&o);
    for (auto _ : state) {
        int v = o.value;
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Direct);

void Get_Table_Cached(benchmark::State& state) {
    Object o;
    const Accessor& acc = table().at("value");
    for (auto _ : state) {
        int v = acc.get(o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Table_Cached);

void Get_Table_ByName(benchmark::State& state) {
    Object o;
    const std::string name = "value";
    for (auto _ : state) {
        int v = table().find(name)->second.get(o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Table_ByName);

void Get_Props_Cached(benchmark::State& state) {
    register_props();
    Object o;
    const props::property& p = props::registry::get<Object>("value");
    for (auto _ : state) {
        int v = p.get<Object, int>(&o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Cached);

void Get_Props_ByName(benchmark::State& state) {
    register_props();
    Object o;
    for (auto _ : state) {
        int v = props::registry::get<Object>("value").get<Object, int>(&o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_ByName);

// A property registered on a base class: found through the base list and
// read through an adjusted pointer.
void Get_Props_Cached_Inherited(benchmark::State& state) {
    register_props();
    Object o;
    const props::property& p = props::registry::get<Object>("base_value");
    for (auto _ : state) {
        int v = p.get<Object, int>(&o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Cached_Inherited);

// Asking for a type other than the stored one converts through text.
void Get_Props_Cached_AsString(benchmark::State& state) {
    register_props();
    Object o;
    const props::property& p = props::registry::get<Object>("value");
    for (auto _ : state) {
        std::string v = p.get<Object, std::string>(&o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Cached_AsString);

// A typed_property: owner and value type were checked when it was made.
void Get_Props_Typed(benchmark::State& state) {
    register_props();
    Object o;
    const props::typed_property<Object, int> p = props::registry::get<Object, int>("value");
    for (auto _ : state) {
        int v = p.get(&o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Typed);

void Get_Props_Typed_Inherited(benchmark::State& state) {
    register_props();
    Object o;
    const props::typed_property<Object, int> p = props::registry::get<Object, int>("base_value");
    for (auto _ : state) {
        int v = p.get(&o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Typed_Inherited);

void Get_Props_ByHashedName(benchmark::State& state) {
    register_props();
    using namespace props::literals;
    Object o;
    for (auto _ : state) {
        int v = props::registry::get<Object>("value"_name).get<Object, int>(&o);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_ByHashedName);

void Get_Props_Ref_Cached(benchmark::State& state) {
    register_props();
    Object o;
    const props::object_ref ref = props::registry::find("Object").bind(static_cast<void*>(&o));
    const props::property& p = ref.type().get("value");
    for (auto _ : state) {
        int v = p.get<int>(ref);
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Ref_Cached);

void Get_Props_Ref_ByName(benchmark::State& state) {
    register_props();
    Object o;
    const props::object_ref ref = props::registry::find("Object").bind(static_cast<void*>(&o));
    for (auto _ : state) {
        int v = ref.get<int>("value");
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Ref_ByName);

// The value comes back in a std::any and is taken out of it again, which is
// what EnTT's get does with its meta_any.
void Get_Props_Any_Cached(benchmark::State& state) {
    register_props();
    Object o;
    const props::object_ref ref = props::registry::find("Object").bind(static_cast<void*>(&o));
    const props::property& p = ref.type().get("value");
    for (auto _ : state) {
        int v = std::any_cast<int>(p.get_any(ref));
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_Props_Any_Cached);

#ifdef PROPS_BENCHMARK_ENTT
void Get_EnTT_Cached(benchmark::State& state) {
    register_entt();
    Object o;
    const entt::meta_data data = entt::resolve<Object>().data("value"_hs);
    for (auto _ : state) {
        int v = data.get(o).cast<int>();
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_EnTT_Cached);

void Get_EnTT_ByName(benchmark::State& state) {
    register_entt();
    Object o;
    for (auto _ : state) {
        int v = entt::resolve<Object>().data("value"_hs).get(o).cast<int>();
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_EnTT_ByName);

// The data member belongs to Base and is found and read through Object.
void Get_EnTT_Cached_Inherited(benchmark::State& state) {
    register_entt();
    Object o;
    const entt::meta_data data = entt::resolve<Object>().data("base_value"_hs);
    for (auto _ : state) {
        int v = data.get(o).cast<int>();
        benchmark::DoNotOptimize(v);
    }
}
BENCHMARK(Get_EnTT_Cached_Inherited);
#endif

// ---------------------------------------------------------------- set int

void Set_Direct(benchmark::State& state) {
    Object o;
    int i = 0;
    for (auto _ : state) {
        o.value = ++i;
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Direct);

void Set_Table_Cached(benchmark::State& state) {
    Object o;
    const Accessor& acc = table().at("value");
    int i = 0;
    for (auto _ : state) {
        acc.set(o, ++i);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Table_Cached);

void Set_Props_Cached(benchmark::State& state) {
    register_props();
    Object o;
    const props::property& p = props::registry::get<Object>("value");
    int i = 0;
    for (auto _ : state) {
        bool ok = p.set(&o, ++i);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Props_Cached);

void Set_Props_ByName(benchmark::State& state) {
    register_props();
    Object o;
    int i = 0;
    for (auto _ : state) {
        bool ok = props::registry::get<Object>("value").set(&o, ++i);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Props_ByName);

// Setting from text parses it: the path a config file or an editor uses.
void Set_Props_Cached_FromString(benchmark::State& state) {
    register_props();
    Object o;
    const props::property& p = props::registry::get<Object>("value");
    const std::string text = "12345";
    for (auto _ : state) {
        bool ok = p.set(&o, text);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Props_Cached_FromString);

void Set_Props_Typed(benchmark::State& state) {
    register_props();
    Object o;
    const props::typed_property<Object, int> p = props::registry::get<Object, int>("value");
    int i = 0;
    for (auto _ : state) {
        bool ok = p.set(&o, ++i);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Props_Typed);

void Set_Props_Ref_Cached(benchmark::State& state) {
    register_props();
    Object o;
    const props::object_ref ref = props::registry::find("Object").bind(static_cast<void*>(&o));
    const props::property& p = ref.type().get("value");
    int i = 0;
    for (auto _ : state) {
        bool ok = p.set(ref, ++i);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Props_Ref_Cached);

void Set_Props_Any_Cached(benchmark::State& state) {
    register_props();
    Object o;
    const props::object_ref ref = props::registry::find("Object").bind(static_cast<void*>(&o));
    const props::property& p = ref.type().get("value");
    int i = 0;
    for (auto _ : state) {
        bool ok = p.set_any(ref, std::any(++i));
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_Props_Any_Cached);

#ifdef PROPS_BENCHMARK_ENTT
void Set_EnTT_Cached(benchmark::State& state) {
    register_entt();
    Object o;
    const entt::meta_data data = entt::resolve<Object>().data("value"_hs);
    int i = 0;
    for (auto _ : state) {
        bool ok = data.set(o, ++i);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_EnTT_Cached);

void Set_EnTT_ByName(benchmark::State& state) {
    register_entt();
    Object o;
    int i = 0;
    for (auto _ : state) {
        bool ok = entt::resolve<Object>().data("value"_hs).set(o, ++i);
        benchmark::DoNotOptimize(ok);
        benchmark::DoNotOptimize(o);
    }
}
BENCHMARK(Set_EnTT_ByName);
#endif

// ------------------------------------------------------- lookup and visit

void Lookup_Props(benchmark::State& state) {
    register_props();
    for (auto _ : state) {
        const props::property* p = &props::registry::get<Object>("value");
        benchmark::DoNotOptimize(p);
    }
}
BENCHMARK(Lookup_Props);

// The name is not known to the compiler, so nothing about it can be worked out in advance.
void Lookup_Props_RuntimeName(benchmark::State& state) {
    register_props();
    std::string name = "value";
    for (auto _ : state) {
        benchmark::DoNotOptimize(name);
        const props::property* p = &props::registry::get<Object>(name);
        benchmark::DoNotOptimize(p);
    }
}
BENCHMARK(Lookup_Props_RuntimeName);

// The hash of the name is computed by the compiler.
void Lookup_Props_HashedName(benchmark::State& state) {
    register_props();
    using namespace props::literals;
    for (auto _ : state) {
        const props::property* p = &props::registry::get<Object>("value"_name);
        benchmark::DoNotOptimize(p);
    }
}
BENCHMARK(Lookup_Props_HashedName);

void Lookup_Props_Missing(benchmark::State& state) {
    register_props();
    for (auto _ : state) {
        const props::property* p = &props::registry::get<Object>("no_such_property");
        benchmark::DoNotOptimize(p);
    }
}
BENCHMARK(Lookup_Props_Missing);

#ifdef PROPS_BENCHMARK_ENTT
void Lookup_EnTT(benchmark::State& state) {
    register_entt();
    for (auto _ : state) {
        entt::meta_data data = entt::resolve<Object>().data("value"_hs);
        benchmark::DoNotOptimize(data);
    }
}
BENCHMARK(Lookup_EnTT);

// The name is hashed when the program runs, as for a name read from a file.
void Lookup_EnTT_RuntimeName(benchmark::State& state) {
    register_entt();
    std::string name = "value";
    for (auto _ : state) {
        benchmark::DoNotOptimize(name);
        entt::meta_data data = entt::resolve<Object>().data(entt::hashed_string{name.c_str()});
        benchmark::DoNotOptimize(data);
    }
}
BENCHMARK(Lookup_EnTT_RuntimeName);

void Lookup_EnTT_Missing(benchmark::State& state) {
    register_entt();
    for (auto _ : state) {
        entt::meta_data data = entt::resolve<Object>().data("no_such_property"_hs);
        benchmark::DoNotOptimize(data);
    }
}
BENCHMARK(Lookup_EnTT_Missing);
#endif

// Finding a class by the name it was registered under.
void Lookup_Props_Class(benchmark::State& state) {
    register_props();
    for (auto _ : state) {
        props::class_info type = props::registry::find("Object");
        benchmark::DoNotOptimize(type);
    }
}
BENCHMARK(Lookup_Props_Class);

#ifdef PROPS_BENCHMARK_ENTT
void Lookup_EnTT_Class(benchmark::State& state) {
    register_entt();
    for (auto _ : state) {
        entt::meta_type type = entt::resolve("Object"_hs);
        benchmark::DoNotOptimize(type);
    }
}
BENCHMARK(Lookup_EnTT_Class);
#endif

// Visits all ten properties of Object, the nine it registered and one of Base.
void ForEach_Props(benchmark::State& state) {
    register_props();
    for (auto _ : state) {
        int count = 0;
        props::registry::for_each<Object>([&](const props::property&) { ++count; });
        benchmark::DoNotOptimize(count);
    }
}
BENCHMARK(ForEach_Props);

// Visits the hundred properties of Big, which has no base class. Each one is
// shown to the benchmark library, so the compiler cannot reduce the loop to a count.
void ForEach_Props_100(benchmark::State& state) {
    register_props();
    for (auto _ : state) {
        int count = 0;
        props::registry::for_each<Big>([&](const props::property& p) {
            const props::property* seen = &p;
            benchmark::DoNotOptimize(seen);
            ++count;
        });
        benchmark::DoNotOptimize(count);
    }
    if (props::registry::type_of<Big>().get("m99").is_read_only()) state.SkipWithError("Big is not registered");
}
BENCHMARK(ForEach_Props_100);

// Visits them and reads each one from an object, as an editor or a saver would.
void ForEach_Props_100_Get(benchmark::State& state) {
    register_props();
    Big big;
    for (auto _ : state) {
        int sum = 0;
        props::registry::for_each<Big>([&](const props::property& p) { sum += p.get<Big, int>(&big); });
        benchmark::DoNotOptimize(sum);
    }
}
BENCHMARK(ForEach_Props_100_Get);

#ifdef PROPS_BENCHMARK_ENTT
// The same ten: the data members of Object, then those of its base.
void ForEach_EnTT(benchmark::State& state) {
    register_entt();
    for (auto _ : state) {
        int count = 0;
        const entt::meta_type type = entt::resolve<Object>();
        for (auto&& item : type.data()) { (void)item; ++count; }
        for (auto&& base : type.base())
            for (auto&& item : base.second.data()) { (void)item; ++count; }
        benchmark::DoNotOptimize(count);
    }
}
BENCHMARK(ForEach_EnTT);

void ForEach_EnTT_100(benchmark::State& state) {
    register_entt();
    for (auto _ : state) {
        int count = 0;
        for (auto&& item : entt::resolve<Big>().data()) {
            entt::id_type seen = item.first;
            benchmark::DoNotOptimize(seen);
            ++count;
        }
        benchmark::DoNotOptimize(count);
    }
}
BENCHMARK(ForEach_EnTT_100);

void ForEach_EnTT_100_Get(benchmark::State& state) {
    register_entt();
    Big big;
    for (auto _ : state) {
        int sum = 0;
        for (auto&& item : entt::resolve<Big>().data()) sum += item.second.get(big).cast<int>();
        benchmark::DoNotOptimize(sum);
    }
}
BENCHMARK(ForEach_EnTT_100_Get);
#endif

} // namespace
