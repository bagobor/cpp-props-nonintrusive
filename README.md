_Intro:_

I once worked on an MMORPG for PC, built on a modified version of Reality Engine (more info: http://www.artificialstudios.com/features.php).
The engine architecture was centred on the Actor class and its derivatives.
Serialization was done through a list of properties stored in every object, something like
```c++
class Actor {
   ...
   std::list<Property> m_props;
   ...
};
```
and
```c++
struct Property {
    std::string name;
    union {...};
};
```

So imagine more than 10 properties in the base Actor class alone, some more in each of its derivatives, and over 10k actors loaded...
And it targeted 32-bit :D
A huge mess!
Not just memory allocation and fragmentation, but loading and unloading times as well.

So I came up with the idea of a lightweight way to declare properties, one that keeps this information in the class itself.
And here we are...

_Example:_
```c++
#include <props/props.h>

class A : public base_a, public props::auto_register<A>{
public:
	static void reg(){
		props::registry::class_<A>()
			.base<base_a>()
			.prop("uval", &A::uval)
			.prop("value", &A::value, false, "min=0;max=10;default=5;step=1;editor=1")
			.reg("bvalue", &A::get, &A::set)
			.reg("cvalue", &A::cget)
			.prop("dvalue", &A::dvalue, true)
			.prop("const_value", &A::const_value);
	}
	A() :value(-1), const_value(10.0f){
	}
	
private:
	void set(int i) {
		pl("set value");
		bvalue = i;
	}
	int get() const {
		return bvalue;
	}
	int cget() const { return cvalue; }

	unsigned int uval;
	int value, bvalue, cvalue, dvalue;
	const float const_value;
};
```

```c++
A a;
const props::property& p = props::registry::get<A>("value");
p.set(&a, 2);
p.set(&a, "5");

std::string svalue = p.get<A, std::string>(&a);
int ivalue = p.get<A, int>(&a);

const props::property& pc = props::registry::get<A>("const_value");
if (!pc) return;
float const_value = pc.get<A, float>(&a);

const props::property& pb = props::registry::get<A>("bvalue");
pb.set(&a, 5);
int bv = pb.get<A, int>(&a);
```

_Behaviour:_

- Everything lives in namespace `props`.
- `props::registry::get` returns an empty property when the class or the name is not registered. It tests false: `if (!p) return;`.
- `set` returns `true` only when the value was written. It returns `false`, and changes nothing, for an empty or read-only property, a wrong owner type, or a value that does not convert without loss (`2.9` or `"abc"` into an `int`, `-1` into an `unsigned`). A number set on a `float` or `double` property is the exception: it rounds to the nearest value of that type, so `0.1` into a `float` and `16777217` into a `float` both succeed. Only a number too large for the type, or too small to be other than zero, is refused.
- `get<T, V>` returns a value-initialised `V` on failure. `try_get(owner, out)` reports the failure instead.
- A value of a different type is converted through text. Numbers round-trip exactly, `bool` reads `1`/`0`/`true`/`false`, and `char` properties are one character of text, so `set(&a, 65)` on a `char` fails. A `float`, `double` or `long double` property reads a decimal number, `inf`, `+inf`, `-inf` or `nan`. A `nan` passes any `<` or `>` test, so a range check of your own must test for it with `std::isnan`. The text must hold the value and nothing else: `" 5"` and `"5 "` are refused, so trim a value cut out of a `name = value` line before you pass it. A `std::string` property keeps the text as it is, and a `char` property takes a single space as its value.
- Members and accessors inherited from a base class can be registered on the derived class.
- Properties registered on a base class are found through a derived class that names it with `.base<Base>()`. A property of the same name on the derived class wins.
- The owner type is the static type of the pointer you pass, not the dynamic type of the object.
- `props::registry::for_each<A>(fn)` calls `fn(const props::property&)` for every property of `A`, its own first and then those of its bases. A name that a derived class redefines is visited once.
- Deriving from `props::auto_register<A>` calls `A::reg()` once before `main`, in any program that constructs an `A`.
- `is_read_only()` is true for a property that `set` always refuses: a `const` member, a getter with no setter, or one registered read-only.
- `props::registry::get` takes the name as a string literal, a `std::string` or a `std::string_view`.
- `property` cannot be copied. Keep the reference: `const props::property& p = props::registry::get<A>("value");`.

_Faster access:_

`registry::get<A>("value")` hashes the name on every call, and `p.get<A, int>(&a)` checks both types on every call. Two additions move that work out of the loop.

```c++
using namespace props::literals;

// The name is hashed when the program is compiled.
const props::property& p = props::registry::get<A>("value"_name);

// The class and the value type are checked once, here.
props::typed_property<A, int> value = props::registry::get<A, int>("value");
if (!value) return;

int v = value.get(&a);
value.set(&a, v + 1);
```

- `"value"_name` is a `props::hashed_name`. `registry::get` and `class_info::get` accept one in place of the name. `props::hashed_name(text)` makes one from text known only at run time, to hash a name once and look it up many times.
- `registry::get<A, V>(name)` returns a `props::typed_property<A, V>`. It tests false when the name is not registered or `V` is not exactly the property's value type; nothing is converted. A `V` with `const`, `volatile` or a reference does not compile, here and in `bind_property`.
- `get` returns a value-initialised `V` and `set` returns `false` for an empty one, a null owner or a read-only property.
- It works for a property of a base class, and remembers the way from `A` to that base.
- It holds a few pointers, is cheap to copy, and is valid for as long as the `property` it was made from.

_Without the class at compile time:_

A class can be registered under a name and found by it later. An object and its class travel together as a `props::object_ref`, and a value as a `std::any`, so an editor, a console or a loader needs no code written for a particular class.

```c++
props::registry::class_<Light>("Light")
	.prop("intensity", &Light::intensity)
	.prop("enabled", &Light::enabled);

props::class_info type = props::registry::find("Light");	// tests false when nothing has that name
void* raw = make_object_somehow();							// known to point to a Light
props::object_ref light = type.bind(raw);

light.set("intensity", 0.5);
float intensity = light.get<float>("intensity");

type.for_each([&](const props::property& p) {
	std::any value = p.get_any(light);		// holds the property's own type
	p.set_any(light, value);
});

props::registry::for_each_class([](props::class_info c) { std::cout << c.name() << '\n'; });
```

- `props::registry::class_<T>("name")` names the class. A class has one name, and a name belongs to the class that took it last. `class_<T>()` leaves the name as it is.
- `props::registry::find(name)`, `type_of<T>()` and `type_of(typeid(x))` return a `props::class_info`. It offers `name()`, `type()`, `is<T>()`, `get(name)`, `for_each(fn)`, `for_each_base(fn)` and `bind(pointer)`.
- `props::object_ref` does not own the object. It converts from a pointer to a registered class, so `props::object_ref r = &a;` works, and every `property` call accepts one in place of the typed pointer: `p.set(r, 2)`, `p.get<int>(r)`, `p.try_get(r, out)`.
- An `object_ref` made from a pointer to `const`, or bound to a `const void*`, reads and does not write.
- `bind` trusts you: the pointer must point to an object of that class.
- `get_any` returns the value in a `std::any` that holds the property's value type, or an empty one on failure.
- `set_any` accepts that exact type, or an arithmetic or string type that converts without loss. Any other type is refused.

Two more calls serve code that touches the same property of many objects, or reads values from text before any object exists:

```c++
const props::property& p = type.get("intensity");

// The value type is checked once, here; the class comes from `type`.
props::bound_property<float> bound = props::bind_property<float>(type, p);
if (bound) {
	float v = bound.get(raw);		// raw: a void* to an object of that class
	bound.set(raw, v * 0.5f);
}

std::any half = p.parse("0.5");		// holds a float; empty when the text does not read as one
p.set_any(light, half);
```

- `props::bind_property<V>(type, p)` returns a `props::bound_property<V>`: a `typed_property` for a class known only at run time. It tests false when `V` is not exactly the property's value type, or the class does not have the property. For a property that a base class registered, it remembers the way from the class to that base, and `get` and `set` cost one virtual call and one pointer conversion per level. For a base more than four levels up, it searches the levels past the fourth on each access.
- `get` and `set` take an untyped pointer and trust it, as `bind` does. For an empty accessor or a null pointer, `get` returns a value-initialised `V` and `set` returns `false`. `set` also returns `false` for a read-only property; `get` reads one as it reads any other.
- `p.parse(text)` reads text the way `set` reads it and returns the value in a `std::any` that holds the property's value type. It needs no object and works for a read-only property. The `std::any` is empty when the text is not one value of that type, or the type has no text form.

_Use it in your project:_

The library is one header, `include/props/props.h`, and needs C++17. Copy the header, or use CMake (3.14 or newer):

```cmake
include(FetchContent)
FetchContent_Declare(props
  GIT_REPOSITORY https://github.com/bagobor/cpp-props-nonintrusive.git
  GIT_TAG master)
FetchContent_MakeAvailable(props)

target_link_libraries(your_target PRIVATE props::props)
```

An installed copy (`cmake --install build/dev --prefix <prefix>`) is found with `find_package(props 0.1 REQUIRED)` and gives the same `props::props` target.

_Build and test:_

With CMake 3.21 or newer, use the presets:

```sh
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

`asan` builds with AddressSanitizer and UBSan (GCC or Clang), and `cxx20` builds as C++20. Each example is built as `props-example-<name>` and also runs as a test. The `extras` preset adds the two optional examples; on Linux, GLFW needs the X11 and OpenGL development packages (`xorg-dev libgl1-mesa-dev` on Debian and Ubuntu). With an older CMake, run `cmake -S . -B build`, `cmake --build build` and `ctest --test-dir build --output-on-failure`.

On Windows, CMake generates the Visual Studio solution; open the folder in Visual Studio or run the same commands.

| Option | Default | Meaning |
| --- | --- | --- |
| `PROPS_BUILD_TESTS` | on when props is the top-level project | build `tests/` |
| `PROPS_BUILD_EXAMPLES` | on when props is the top-level project | build `examples/` |
| `PROPS_EXAMPLE_ENTT` | off | also build `examples/entt`; downloads EnTT |
| `PROPS_EXAMPLE_IMGUI` | off | also build `examples/imgui_editor`; downloads Dear ImGui and GLFW, needs OpenGL |
| `PROPS_BUILD_BENCHMARKS` | off | build `benchmarks/`; downloads Google Benchmark and EnTT |
| `PROPS_INSTALL` | on when props is the top-level project | generate install rules |

_ImGui property editor:_

`examples/imgui_editor` edits any registered class in a Dear ImGui window. The widgets, their limits, the greyed-out read-only fields and the tooltip all come from the registration.

<img src="examples/imgui_editor/screenshot.png" alt="The property editor example: a Light and a Player edited with sliders, text fields and checkboxes" width="480">

_Benchmarks:_

Reading and writing one `int` member, compared with plain member access, a hand-written `unordered_map` + `std::function` table, and `entt::meta` from EnTT 3.14.

Sample results (Apple M5, Apple Clang 21, `-O3`, CPU time per operation):

| Operation | Direct | Table | Props | EnTT |
| --- | ---: | ---: | ---: | ---: |
| Get, property looked up once | 0.3 ns | 1.0 ns | 2.6 ns | 40 ns |
| Get through a `typed_property` | | | 1.4 ns | |
| Get, looked up by name each time | | 10 ns | 8 ns | |
| Get, looked up by a compile-time hashed name each time | | | 6.6 ns | 50 ns |
| Set, property looked up once | 0.3 ns | 1.0 ns | 2.9 ns | 66 ns |
| Set through a `typed_property` | | | 1.8 ns | |
| Set, looked up by name each time | | | 8 ns | 79 ns |
| Lookup of a property by name | | | 5.8 ns | 12 ns |
| Lookup of a property by a compile-time hashed name | | | 4.7 ns | 10 ns |
| Lookup of a name that is not registered | | | 6.6 ns | 18 ns |
| Lookup of a class by name | | | 7.6 ns | 20 ns |
| Get through an `object_ref`, looked up once | | | 3.5 ns | |
| Set through an `object_ref`, looked up once | | | 3.7 ns | |
| Get as `std::any`, looked up once | | | 5.1 ns | |
| Set from `std::any`, looked up once | | | 7.3 ns | |
| Get a base-class property, looked up once | | | 6.7 ns | 46 ns |
| Get a base-class property through a `typed_property` | | | 2.2 ns | |
| Get an `int` as `std::string` | | | 8.3 ns | |
| Set an `int` from `std::string` | | | 15 ns | |
| `for_each` over 10 properties | | | 7 ns | 9 ns |
| `for_each` over 100 properties | | | 78 ns | 82 ns |
| `for_each` over 100 properties, reading each | | | 154 ns | 2900 ns |

An empty cell was not measured. All rows except the three `for_each` ones come from one run, so they compare with each other. The laptop was busy with other programs during that run, which made everything about a third slower than on a quiet machine; each figure is the lowest median of eight passes. EnTT identifies a name by its hash. In the row "Lookup of a property by name" both libraries hash the name at run time; in every other row EnTT's name is a `"value"_hs` literal hashed at compile time, even where the props name is hashed at run time. EnTT's get and set always pass the value in its type-erased `meta_any`, so the `std::any` rows are the closest comparison to the EnTT column. The three `for_each` rows come from a later run of the same kind. The EnTT side uses the documented calls and has not been tuned. [benchmarks/README.md](benchmarks/README.md) has every benchmark, what the numbers mean, and how to run them yourself.

_Layout:_

- `include/props/props.h`: the library
- `examples/basic`: the example above as a program
- `examples/serialize`: save any registered class to `name=value` text and load it back
- `examples/inheritance`: properties of base classes found through derived ones
- `examples/config`: settings changed by `name=value` arguments, with ranges and help text taken from the attribute string
- `examples/entt` (optional): print and change the components of an EnTT entity by name
- `examples/imgui_editor` (optional): a Dear ImGui editor window for any registered class; `property_editor.h` is the reusable part
- `benchmarks`: timings against direct access, a hand-written table and `entt::meta`; see [benchmarks/README.md](benchmarks/README.md)
- `tests`: the tests; `tests/package` checks an installed copy with `find_package`

_Roadmap:_

- Read and write properties from XML or a stream
- Nested properties
- `std::ref` support and `property::get_dataptr()`
- Simpler registration of overloaded functions
- Example: reactive properties

_License:_

MIT. See [LICENSE](LICENSE).
