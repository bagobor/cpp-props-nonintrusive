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

Apple M5 (MacBook Air), Apple Clang 21, `-O3`, CPU time per operation. All figures except the six `ForEach` rows come from one run of eight passes, five repetitions each; a figure is the lowest of the eight medians. The laptop was busy with other programs during the run, which made everything about a third slower than on a quiet machine, so read these as proportions, not exact figures. Run the benchmarks on your own machine before drawing conclusions.

| Benchmark | CPU time |
| --- | ---: |
| `Get_Direct` | 0.3 ns |
| `Get_Table_Cached` | 1.0 ns |
| `Get_Props_Typed` | 1.4 ns |
| `Get_Props_Typed_Inherited` | 2.2 ns |
| `Get_Props_Cached` | 2.6 ns |
| `Get_Props_Ref_Cached` | 3.5 ns |
| `Get_Props_Any_Cached` | 5.1 ns |
| `Get_Props_ByHashedName` | 6.6 ns |
| `Get_Props_Cached_Inherited` | 6.7 ns |
| `Get_Props_ByName` | 8 ns |
| `Get_Props_Cached_AsString` | 8.3 ns |
| `Get_Props_Ref_ByName` | 8.5 ns |
| `Get_Table_ByName` | 10 ns |
| `Get_EnTT_Cached` | 40 ns |
| `Get_EnTT_Cached_Inherited` | 46 ns |
| `Get_EnTT_ByName` | 50 ns |
| `Set_Direct` | 0.3 ns |
| `Set_Table_Cached` | 1.0 ns |
| `Set_Props_Typed` | 1.8 ns |
| `Set_Props_Cached` | 2.9 ns |
| `Set_Props_Ref_Cached` | 3.7 ns |
| `Set_Props_Any_Cached` | 7.3 ns |
| `Set_Props_ByName` | 8 ns |
| `Set_Props_Cached_FromString` | 15 ns |
| `Set_EnTT_Cached` | 66 ns |
| `Set_EnTT_ByName` | 79 ns |
| `Lookup_Props_HashedName` | 4.7 ns |
| `Lookup_Props` | 5.9 ns |
| `Lookup_Props_RuntimeName` | 5.8 ns |
| `Lookup_Props_Missing` | 6.6 ns |
| `Lookup_EnTT` | 10 ns |
| `Lookup_EnTT_RuntimeName` | 12 ns |
| `Lookup_EnTT_Missing` | 18 ns |
| `Lookup_Props_Class` | 7.6 ns |
| `Lookup_EnTT_Class` | 20 ns |
| `ForEach_Props` (10 properties) | 7 ns |
| `ForEach_EnTT` (10 data members) | 9 ns |
| `ForEach_Props_100` | 78 ns |
| `ForEach_EnTT_100` | 82 ns |
| `ForEach_Props_100_Get` | 154 ns |
| `ForEach_EnTT_100_Get` | 2900 ns |

The six `ForEach` rows were measured in a later run of the same kind.

## What the numbers say

- A cached property costs two to three nanoseconds per access: two `type_info` comparisons and one virtual call. Keep the reference `registry::get` returns when the access is in a loop.
- A `typed_property` costs about half of the cached call and is close to the hand-written table: the two `type_info` comparisons are done once, when it is made, and only the virtual call is left.
- Going through an `object_ref` adds just under a nanosecond: the class is compared at run time, where the typed call knows it at compile time.
- A value passed as `std::any` costs 5 to 7 ns, about twice the cached call. An `int` fits inside the `std::any`, so nothing is allocated; a larger value type would allocate.
- Lookup of a property by name costs about 6 ns: the class record is found without a search, the name is hashed once, and each class in the hierarchy is tried through a small open-addressing table until the name is found. A get by name takes 8 ns, a little less than the hand-written `unordered_map` table.
- A `"x"_name` literal saves about one nanosecond of that, the time to hash a short name. The compiler does not do this on its own: `Lookup_Props`, with a plain literal, takes as long as `Lookup_Props_RuntimeName`, whose name it cannot see.
- Finding a class by name costs about 8 ns, a search in an ordered map of names.
- A property registered on a base class costs more than twice as much as one registered on the class itself, because each access walks the list of bases to adjust the pointer. A `typed_property` finds that way once and keeps it, so the same access costs about 2 ns.
- `for_each` does not allocate for a hierarchy of up to 16 classes.
- EnTT's lookups cost about twice as much as this library's: 10 ns against 5 ns for a name hashed at compile time, 18 ns against 7 ns for a name that is not there, 20 ns against 8 ns for a class.
- Visiting every property costs the same in both libraries, a little under a nanosecond each: 78 ns against 82 ns for a hundred. Each class keeps its properties in one block of memory beside the ordered map, and `for_each` walks that block. Before this, it walked the map and took 175 ns for a hundred.
- Visiting a hundred properties and reading each one takes 154 ns here and about 2900 ns in EnTT, the same ratio as a single get.
- EnTT's get and set are slower here, by 10 to 25 times. They go through `meta_any`, which does more than this library does: it can hold any type, convert between them, and call functions. The EnTT side uses the documented calls and has not been tuned.
