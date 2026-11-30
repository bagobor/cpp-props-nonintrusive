# Benchmarks

Reading and writing one `int` member, done four ways:

- **Direct**: plain member access, the lower bound.
- **Table**: a hand-written `unordered_map<string, std::function>` table.
- **Props**: this library.
- **EnTT**: `entt::meta` from [EnTT](https://github.com/skypjack/entt) 3.14.

"Cached" means the property was looked up once, outside the loop. "ByName" means every iteration looks it up by name first.

## Run

```sh
cmake --preset bench
cmake --build --preset bench
./build/bench/benchmarks/props-benchmarks
```

Configuring downloads Google Benchmark 1.9.1 and EnTT 3.14.0. Pass `-DPROPS_BENCHMARK_ENTT=OFF` to leave EnTT out. Use `--benchmark_filter=<regex>` to run a subset.

## Sample results

Apple M5 (MacBook Air), Apple Clang 21, `-O3`, CPU time per operation, median of seven runs. Other programs were running during the measurement and repeated runs differ by up to a quarter, so read these as rough proportions, not exact figures. Run the benchmarks on your own machine before drawing conclusions.

| Benchmark | CPU time |
| --- | ---: |
| `Get_Direct` | 0.4 ns |
| `Get_Table_Cached` | 1.0 ns |
| `Get_Props_Cached` | 2.3 ns |
| `Get_Props_Cached_Inherited` | 4.8 ns |
| `Get_Props_Cached_AsString` | 5.7 ns |
| `Get_Table_ByName` | 9 ns |
| `Get_Props_ByName` | 12 ns |
| `Get_EnTT_Cached` | 32 ns |
| `Get_EnTT_ByName` | 39 ns |
| `Set_Direct` | 0.3 ns |
| `Set_Table_Cached` | 0.9 ns |
| `Set_Props_Cached` | 2.6 ns |
| `Set_Props_Cached_FromString` | 10 ns |
| `Set_Props_ByName` | 12 ns |
| `Set_EnTT_Cached` | 52 ns |
| `Lookup_Props` | 8 ns |
| `Lookup_Props_Missing` | 9 ns |
| `Lookup_EnTT` | 8 ns |
| `ForEach_Props` (10 properties) | 14 ns |

## What the numbers say

- A cached property costs two to three nanoseconds per access: two `type_info` comparisons and one virtual call. Keep the reference `registry::get` returns when the access is in a loop.
- Lookup by name costs about 8 ns: the class record is found without a search, and the name is hashed once per class in the hierarchy until it is found.
- A property registered on a base class costs about twice as much as one registered on the class itself, because each access walks the list of bases to adjust the pointer.
- `for_each` does not allocate for a hierarchy of up to 16 classes.
- EnTT's get and set are slower here. They go through `meta_any`, which does more than this library does: it can hold any type, convert between them, and call functions. The EnTT side uses the documented calls and has not been tuned.
