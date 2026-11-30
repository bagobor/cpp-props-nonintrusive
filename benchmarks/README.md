# Benchmarks

Reading and writing one `int` member, done four ways:

- **Direct**: plain member access, the lower bound.
- **Table**: a hand-written `unordered_map<string, std::function>` table.
- **Props**: this library.
- **EnTT**: `entt::meta` from [EnTT](https://github.com/skypjack/entt) 3.14.

"Cached" means the property was looked up once, outside the loop. "ByName" means every iteration looks it up by name first. "Ref" means the object is a `props::object_ref`, so its class is known only at run time. "Any" means the value travels as a `std::any`. "Typed" means the access goes through a `props::typed_property`. "HashedName" means the name is a `"x"_name` literal, hashed at compile time.

## Run

```sh
cmake --preset bench
cmake --build --preset bench
./build/bench/benchmarks/props-benchmarks
```

Configuring downloads Google Benchmark 1.9.1 and EnTT 3.14.0. Pass `-DPROPS_BENCHMARK_ENTT=OFF` to leave EnTT out. Use `--benchmark_filter=<regex>` to run a subset.

## Sample results

Apple M5 (MacBook Air), Apple Clang 21, `-O3`, CPU time per operation. Each figure is the median of seven repetitions, and the middle one of three such passes. Other programs were running during the measurement and passes differ by up to a quarter, so read these as rough proportions, not exact figures. Run the benchmarks on your own machine before drawing conclusions.

| Benchmark | CPU time |
| --- | ---: |
| `Get_Direct` | 0.3 ns |
| `Get_Table_Cached` | 0.8 ns |
| `Get_Props_Typed` | 1.1 ns |
| `Get_Props_Typed_Inherited` | 1.8 ns |
| `Get_Props_Cached` | 2.1 ns |
| `Get_Props_Ref_Cached` | 2.6 ns |
| `Get_Props_Any_Cached` | 4.1 ns |
| `Get_Props_Cached_Inherited` | 5.4 ns |
| `Get_Props_Cached_AsString` | 6.5 ns |
| `Get_Props_ByHashedName` | 6 ns |
| `Get_Table_ByName` | 7 ns |
| `Get_Props_Ref_ByName` | 7 ns |
| `Get_Props_ByName` | 7 ns |
| `Get_EnTT_Cached` | 30 ns |
| `Get_EnTT_ByName` | 37 ns |
| `Set_Direct` | 0.2 ns |
| `Set_Table_Cached` | 0.7 ns |
| `Set_Props_Typed` | 1.4 ns |
| `Set_Props_Cached` | 2.1 ns |
| `Set_Props_Ref_Cached` | 2.8 ns |
| `Set_Props_Any_Cached` | 5.2 ns |
| `Set_Props_ByName` | 7 ns |
| `Set_Props_Cached_FromString` | 11 ns |
| `Set_EnTT_Cached` | 49 ns |
| `Lookup_Props_HashedName` | 4 ns |
| `Lookup_Props` | 5 ns |
| `Lookup_Props_RuntimeName` | 5 ns |
| `Lookup_Props_Missing` | 5 ns |
| `Lookup_EnTT` | 7 ns |
| `Lookup_Props_Class` | 5.6 ns |
| `Lookup_EnTT_Class` | 13 ns |
| `ForEach_Props` (10 properties) | 12 ns |

## What the numbers say

- A cached property costs about two nanoseconds per access: two `type_info` comparisons and one virtual call. Keep the reference `registry::get` returns when the access is in a loop.
- A `typed_property` costs about one nanosecond per access, half of the cached call and close to the hand-written table: the two `type_info` comparisons are done once, when it is made, and only the virtual call is left.
- Going through an `object_ref` adds about half a nanosecond: the class is compared at run time, where the typed call knows it at compile time.
- A value passed as `std::any` costs 4 to 5 ns, about twice the typed call. An `int` fits inside the `std::any`, so nothing is allocated; a larger value type would allocate.
- Lookup of a property by name costs about 5 ns: the class record is found without a search, the name is hashed once, and each class in the hierarchy is tried through a small open-addressing table until the name is found. A get by name now takes the same 7 ns as the hand-written `unordered_map` table.
- A `"x"_name` literal saves about one nanosecond of that, the time to hash a short name. The compiler does not do this on its own: `Lookup_Props`, with a plain literal, takes as long as `Lookup_Props_RuntimeName`, whose name it cannot see.
- Finding a class by name costs about 6 ns, a search in an ordered map of names.
- A property registered on a base class costs more than twice as much as one registered on the class itself, because each access walks the list of bases to adjust the pointer. A `typed_property` finds that way once and keeps it, so the same access costs under 2 ns.
- `for_each` does not allocate for a hierarchy of up to 16 classes.
- EnTT's get and set are slower here. They go through `meta_any`, which does more than this library does: it can hold any type, convert between them, and call functions. The EnTT side uses the documented calls and has not been tuned.
